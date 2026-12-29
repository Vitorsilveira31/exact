//! Trusted browser sources use the same staged inputs for TypeScript and esbuild.
use crate::{
    bundle_error, check, snapshot, BuildError, BuildMode, BuildRequest, Tools,
    TARGET_ECMASCRIPT_EDITION,
};
use sha2::{Digest, Sha256};
use std::collections::{BTreeMap, BTreeSet};
use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

pub(super) fn check_snapshot(
    tools: &Tools,
    req: &BuildRequest<'_>,
    snapshot: &snapshot::Snapshot,
    roots: Option<&snapshot::PackageRoots>,
) -> Result<PathBuf, BuildError> {
    let stage = snapshot.path().canonicalize()?;
    let source = fs::read_to_string(snapshot::input(&stage, req.entry_file)?)?;
    fs::write(stage.join("app.contract.d.ts"), req.contract_dts)?;
    check::types(
        tools.checker(),
        &stage,
        req,
        &source,
        &|c| c.output(),
        roots,
        &snapshot.work,
    )?;
    Ok(stage)
}

type Files = BTreeMap<String, Vec<u8>>;

/// One checked bundle per development session. One-off builds pass no cache.
#[derive(Default)]
pub struct AppBundleCache {
    last: Option<Box<(BundleKey, Files)>>,
    builds: usize,
}

impl AppBundleCache {
    pub fn builds(&self) -> usize {
        self.builds
    }
}

#[derive(PartialEq)]
struct BundleKey {
    app: PathBuf,
    app_id: String,
    tools: Tools,
    sources: BTreeMap<PathBuf, [u8; 32]>,
    settings: BTreeMap<String, Option<String>>,
    contract_reads: BTreeMap<String, String>,
    types: String,
    exports: Vec<String>,
    account: bool,
    rust: Option<(RustModule, Vec<String>)>,
}

/// The app's Rust sources, compiled to WebAssembly (LLP 1185.002 D4).
#[derive(Clone, PartialEq)]
pub struct RustModule {
    /// The argument types and the answer type of each source, as `web-rust.mjs` reads them.
    pub types: serde_json::Value,
    pub wasm: Vec<u8>,
    /// The base64 SHA-256 of `wasm`.
    pub digest: String,
}

/// Builds the module that answers the named sources.
pub type RustBuild<'a> = &'a mut dyn FnMut(&[String]) -> Result<RustModule, BuildError>;

// A save can race staging. Hash the private copies that both tools will read.
fn staged_sources(root: &Path) -> std::io::Result<BTreeMap<PathBuf, [u8; 32]>> {
    let mut sources = BTreeMap::new();
    let mut pending = vec![PathBuf::new()];
    while let Some(dir) = pending.pop() {
        for entry in fs::read_dir(root.join(&dir))? {
            let entry = entry?;
            let path = dir.join(entry.file_name());
            if entry.file_type()?.is_dir() {
                pending.push(path);
            } else {
                let mut digest = Sha256::new();
                std::io::copy(&mut fs::File::open(entry.path())?, &mut digest)?;
                sources.insert(path, digest.finalize().into());
            }
        }
    }
    Ok(sources)
}

/// Wrap a checked graph in the same per-login factory as named app.ts sources.
pub fn account_esm<'a>(
    tools: &Tools,
    entry: &str,
    files: impl IntoIterator<Item = (&'a str, &'a [u8])>,
    maps: Option<&mut Vec<crate::SourceMap>>,
) -> Result<Vec<u8>, BuildError> {
    let stage = tempfile::tempdir()?;
    for (i, (name, bytes)) in files.into_iter().enumerate() {
        if !Path::new(name)
            .components()
            .all(|part| matches!(part, std::path::Component::Normal(_)))
        {
            return Err(bundle_error("Invalid browser module path"));
        }
        let path = stage.path().join(name);
        fs::create_dir_all(path.parent().unwrap())?;
        if let Some(inputs) = &maps {
            let map = inputs
                .get(i)
                .ok_or_else(|| bundle_error("missing browser input map"))?;
            let js = std::str::from_utf8(bytes).map_err(|e| bundle_error(e.to_string()))?;
            crate::maps::stage(&path, js, map)?;
        } else {
            fs::write(path, bytes)?;
        }
    }
    let mut files = emit(
        Command::new(tools.bundler()),
        stage.path(),
        entry,
        true,
        maps.is_some(),
    )?;
    if let Some(inputs) = maps {
        crate::maps::compose(
            &stage.path().join("__exact_web/index.mjs.map"),
            inputs,
            true,
        )?;
    }
    files
        .remove("index.mjs")
        .ok_or_else(|| bundle_error("Missing account module"))
}

fn upload_grants(stage: &Path) -> Result<serde_json::Value, BuildError> {
    use exact_grants::{Grant, GrantSet};
    let source = fs::read_to_string(stage.join("app.ts"))?;
    let mut origins = Vec::new();
    let mut prefixes = Vec::new();
    if let Some(export) = crate::check_app_grants(&source).map_err(|e| bundle_error(e.message))? {
        let count = export.fetch.len();
        let lines = crate::filter_native_fetch_grants(export.fetch);
        if lines.len() != count {
            origins.push("self".to_owned());
        }
        let spec = lines
            .into_iter()
            .chain(export.files)
            .collect::<Vec<_>>()
            .join("\n");
        for grant in GrantSet::parse(&spec).map_err(bundle_error)?.iter() {
            match grant {
                Grant::Fetch(origin) => {
                    let port = match (origin.scheme.as_str(), origin.port) {
                        ("http", 80) | ("https", 443) => String::new(),
                        (_, port) => format!(":{port}"),
                    };
                    origins.push(format!("{}://{}{port}", origin.scheme, origin.host));
                }
                Grant::FsRead(path) => prefixes.push(path.components().join("/")),
                _ => {
                    return Err(bundle_error(
                        "For a web upload grant net.fetch self or one exact HTTP origin per line",
                    ))
                }
            }
        }
    }
    Ok(serde_json::json!({ "origins": origins, "prefixes": prefixes }))
}

/// Bundle the source methods and file `handlers` that the web host calls. Account pages instantiate the graph per login.
/// With `rust`, the sources that `app.ts` does not export are the Rust module's.
pub fn bundle_app_sources(
    tools: &Tools,
    app: &Path,
    app_id: &str,
    settings: &BTreeMap<String, Option<String>>,
    contract_reads: &BTreeMap<String, String>,
    contract_dts: &str,
    expected_sources: &[String],
    handlers: &[&str],
    account: bool,
    rust: Option<RustBuild<'_>>,
    cache: Option<&mut AppBundleCache>,
    mut observe: impl FnMut(&Path),
) -> Result<Files, BuildError> {
    let mut types = contract_dts.to_owned();
    crate::define::declare_settings(&mut types, settings);
    types.push_str(include_str!("web-storage.d.ts"));
    let mut probes = BTreeSet::new();
    let mut roots = snapshot::PackageRoots::default();
    let staged = snapshot::stage(app, "app.ts", None, Some(&mut roots), Some(&mut probes));
    for path in probes {
        observe(&path);
    }
    let mut snapshot = staged?;
    if snapshot.work.http {
        types.insert_str(0, "/// <reference path=\"./__exact_http.d.ts\" />\n");
        fs::write(
            snapshot.path().join("__exact_http.d.ts"),
            include_str!("web-http.d.ts"),
        )?;
    }
    let mut own = expected_sources.to_vec();
    let mut module = None;
    if let Some(build) = rust {
        let source = fs::read_to_string(snapshot.path().join("app.ts"))?;
        let names;
        (own, names) = own
            .into_iter()
            .partition(|name| check::export_offset(&source, name).is_some());
        if !names.is_empty() {
            if check::exports_all(&source) {
                return Err(bundle_error(format!(
                    "`export *` in app.ts hides whether {} is in TypeScript or in the Rust module. Export each source by name, as in export {{ {} }} from './sources'",
                    names.join(", "),
                    names[0]
                )));
            }
            module = Some((build(&names)?, names));
        }
    }
    let req = BuildRequest {
        app_dir: app,
        entry_file: "app.ts",
        contract_dts: &types,
        expected_sources: &own,
        dep_root: None,
        grants: Default::default(),
        mode: BuildMode::Release,
    };
    let sources = own.iter().map(String::as_str);
    let exports: Vec<_> = sources.chain(handlers.iter().copied()).collect();
    let pending = if let Some(cache) = cache {
        let key = BundleKey {
            app: app.to_owned(),
            app_id: app_id.to_owned(),
            tools: tools.clone(),
            sources: staged_sources(snapshot.path())?,
            settings: settings.clone(),
            contract_reads: contract_reads.clone(),
            types: types.clone(),
            exports: exports.iter().map(|name| name.to_string()).collect(),
            account,
            rust: module.clone(),
        };
        if let Some((previous, files)) = cache.last.as_deref() {
            if *previous == key {
                return Ok(files.clone());
            }
        }
        Some((cache, key))
    } else {
        None
    };
    crate::define::check_settings(settings, &snapshot.work.env_reads, |key| {
        contract_reads.contains_key(key)
    })?;
    let stage = check_snapshot(tools, &req, &mut snapshot, Some(&roots))?;
    if crate::local::enabled(&stage) {
        return Err(bundle_error(
            "Use the plain app.ts path for local package calls",
        ));
    }
    // An entry point retains all its exports. Re-export just the selected methods.
    let exports = exports
        .iter()
        .map(|key| serde_json::json!(key).to_string())
        .collect::<Vec<_>>()
        .join(",");
    let mut entry = format!("export {{ {exports} }} from './app.ts';\n");
    if let Some((_, names)) = &module {
        entry.push_str("import { run } from './__exact_rust.mjs';\n");
        for (i, name) in names.iter().enumerate() {
            let name = serde_json::json!(name);
            entry.push_str(&format!(
                "const rust{i} = (...args) => run({name}, args);\nexport {{ rust{i} as {name} }};\n"
            ));
        }
    }
    fs::write(stage.join("__exact_entry.mjs"), entry)?;
    let mut bundler = Command::new(tools.bundler());
    let http = snapshot.work.runtime_http || module.is_some();
    if snapshot.work.storage || http {
        if app_id.is_empty() {
            let feature = if snapshot.work.storage {
                "import.meta.storage"
            } else if snapshot.work.runtime_http {
                "exact:http"
            } else {
                "a Rust source"
            };
            return Err(bundle_error(format!("Set app.id before using {feature}")));
        }
        let database = serde_json::json!(format!("exact:app-files:{app_id}")).to_string();
        let select = |source: &str, mark: &str, keep: bool| {
            source
                .split(mark)
                .enumerate()
                .filter_map(|(i, part)| (keep || i % 2 == 0).then_some(part))
                .collect::<String>()
        };
        let for_login = |source: &str| select(source, "/*login*/", account);
        let source = for_login(include_str!("web-storage.mjs"))
            .replace("__EXACT_DATABASE_NAME__", &database);
        fs::write(stage.join("__exact_storage.mjs"), source)?;
        if snapshot.work.storage {
            bundler.arg("--inject:./__exact_storage.mjs");
        }
        if http {
            let source = for_login(include_str!("web-http.mjs"));
            let source = select(&source, "/*rust*/", module.is_some()).replace(
                "__EXACT_UPLOAD_GRANTS__",
                &upload_grants(&stage)?.to_string(),
            );
            fs::write(stage.join("__exact_http.mjs"), source)?;
            bundler.arg("--alias:exact:http=./__exact_http.mjs");
        }
        if let Some((module, _)) = &module {
            let source = for_login(include_str!("web-rust.mjs"))
                .replace("__EXACT_RUST_SOURCES__", &module.types.to_string())
                .replace(
                    "__EXACT_RUST_INTEGRITY__",
                    &serde_json::json!(format!("sha256-{}", module.digest)).to_string(),
                )
                .replace(
                    "__EXACT_RUST_WORKER__",
                    &serde_json::json!(include_str!("web-rust-worker.js")).to_string(),
                );
            fs::write(stage.join("__exact_rust.mjs"), source)?;
        }
    }
    bundler.args(crate::define::setting_args(settings));
    let mut files = emit(bundler, &stage, "__exact_entry.mjs", account, false)?;
    if let Some((module, _)) = module {
        files.insert("exact-rust.wasm".into(), module.wasm);
    }
    if let Some((cache, key)) = pending {
        cache.last = Some(Box::new((key, files.clone())));
        cache.builds += 1;
    }
    Ok(files)
}

fn emit(
    mut bundler: Command,
    stage: &Path,
    entry: &str,
    account: bool,
    source_map: bool,
) -> Result<Files, BuildError> {
    if source_map {
        bundler.args(["--sourcemap=external", "--sources-content=false"]);
    }
    if account {
        // A fresh entry URL would still share its dependencies through the browser's
        // module map. Cache only the factory. Its body owns every module initializer.
        let path = serde_json::json!(format!("./{entry}"));
        let source = format!("import * as app from {path}; __exactLogin.sources = app;");
        fs::write(stage.join("__exact_login.mjs"), source)?;
        bundler.args([
            "./__exact_login.mjs",
            "--supported:top-level-await=true",
            "--banner:js=export async function create(__exactLogin){",
            "--footer:js=return __exactLogin.sources;}",
        ]);
    } else {
        bundler.arg(format!("./{entry}")).arg("--splitting");
    }
    let out = bundler
        .current_dir(stage)
        .args([
            "--bundle",
            "--format=esm",
            "--minify",
            "--platform=browser",
            "--tsconfig-raw={}",
            "--entry-names=index",
            "--chunk-names=chunk-[hash]",
            "--out-extension:.js=.mjs",
            "--log-level=error",
            "--metafile=meta.json",
            "--outdir=__exact_web",
        ])
        .arg(format!("--target={TARGET_ECMASCRIPT_EDITION}"))
        .env_remove("NODE_PATH")
        .output()
        .map_err(|error| crate::cannot_start(Path::new(bundler.get_program()), error))?;
    if !out.status.success() {
        return Err(bundle_error(String::from_utf8_lossy(&out.stderr).trim()));
    }
    let meta = crate::checked_metafile(stage)?;
    let mut files = BTreeMap::new();
    for path in meta.outputs.keys() {
        if source_map && path == "__exact_web/index.mjs.map" {
            continue;
        }
        let name = path
            .strip_prefix("__exact_web/")
            .filter(|s| s.ends_with(".mjs"))
            .ok_or_else(|| bundle_error(format!("Unexpected web output {path}")))?;
        let bytes = fs::read(snapshot::input(stage, path)?)?;
        if account {
            let source = std::str::from_utf8(&bytes).map_err(|e| bundle_error(e.to_string()))?;
            let alloc = oxc_allocator::Allocator::default();
            let parsed =
                oxc_parser::Parser::new(&alloc, source, oxc_span::SourceType::mjs()).parse();
            if !parsed.diagnostics.is_empty()
                || !parsed.module_record.requested_modules.is_empty()
                || !parsed.module_record.dynamic_imports.is_empty()
            {
                return Err(bundle_error(
                    "Use static import paths so every account module is instantiated per login",
                ));
            }
        }
        files.insert(name.to_owned(), bytes);
    }
    Ok(files)
}

#[test]
fn web_upload_grants_preserve_non_default_ports() {
    let stage = tempfile::tempdir().unwrap();
    let source = "export const grants = `net.fetch self
net.fetch http://example.org:80
net.fetch https://api.example.org
net.fetch https://api.example.org:8443`";
    fs::write(stage.path().join("app.ts"), source).unwrap();
    let grants = upload_grants(stage.path()).unwrap();
    assert_eq!(
        grants["origins"],
        serde_json::json!([
            "self",
            "http://example.org",
            "https://api.example.org",
            "https://api.example.org:8443"
        ])
    );
}

#[test]
fn web_uploads_exclude_the_native_reader() {
    let app = tempfile::tempdir().unwrap();
    fs::write(
        app.path().join("app.ts"),
        "import { fetch } from 'exact:fetch'",
    )
    .unwrap();
    let snapshot = snapshot::stage(app.path(), "app.ts", None, None, None).unwrap();
    assert!(snapshot.work.reader);
    assert!(!snapshot.work.runtime_http);
}
