//! Compile an app's Rust providers with the source of its host (LLP 1231.000 D29, 1271.008).
use exact_module_schema::{
    local::{self, rust::desktop::Library},
    ModuleSchema, Target,
};
use sha2::{Digest, Sha256};
use std::{
    collections::{BTreeMap, BTreeSet},
    fs,
    path::{Path, PathBuf},
    process::Command,
};

/// The files of a generated program. It reads no others.
#[derive(Clone, Default)]
pub(super) struct Stage {
    pub files: BTreeMap<String, Vec<u8>>,
    pub packages: Vec<String>,
    originals: BTreeMap<String, PathBuf>,
    /// The providers that the program loads.
    pub libraries: Vec<Library>,
}

impl Stage {
    /// Put the app's `lib.rs` for `schema` beside its generated interface.
    pub fn add(
        &mut self,
        root: &Path,
        schema: &ModuleSchema,
        target: Target,
        (package, api): (&str, String),
    ) -> Result<(), String> {
        let id = &schema.package_id;
        syn::parse_file(&api).map_err(|e| format!("{id} cannot generate its bindings: {e}"))?;
        let path = Path::new("modules")
            .join(local::slug(id)?)
            .join(target.as_str())
            .join("lib.rs");
        let source = fs::read(root.join(&path)).map_err(|e| format!("{id}: {e}"))?;
        let files = [
            ("implementation.rs", source),
            ("api.rs", api.into_bytes()),
            ("mod.rs", package.as_bytes().to_vec()),
        ];
        let name = self.place(schema, files.into())?;
        self.originals
            .insert(format!("src/{name}/implementation.rs"), path);
        Ok(())
    }

    /// Have the program load the provider in `rust/`, where `host` is the path of `Package`. False
    /// if the module has a provider for `target` alone.
    pub fn load(
        &mut self,
        schema: &ModuleSchema,
        target: Target,
        digest: &str,
        host: &str,
    ) -> Result<bool, String> {
        let Some(library) = Library::select(schema, target, digest)? else {
            return Ok(false);
        };
        let window = match target {
            Target::Windows => format!("Some({host}::window)"),
            _ => "None".into(),
        };
        let package = format!(
            r#"use {host}::Package;
pub fn package() -> Result<Package, String> {{
    Package::library(include_bytes!("schema.json"), {:?}, {}, {window})
}}
"#,
            library.file(),
            library.build
        );
        self.place(schema, vec![("mod.rs", package.into_bytes())])?;
        self.libraries.push(library);
        Ok(true)
    }

    fn place(
        &mut self,
        schema: &ModuleSchema,
        mut files: Vec<(&str, Vec<u8>)>,
    ) -> Result<String, String> {
        let schema = serde_json::to_vec(schema).map_err(|e| e.to_string())?;
        files.push(("schema.json", schema));
        let name = format!("provider{}", self.packages.len());
        for (file, bytes) in files {
            self.files.insert(format!("src/{name}/{file}"), bytes);
        }
        self.packages.push(name.clone());
        Ok(name)
    }

    pub fn identity(&self, protocol: &str) -> [u8; 32] {
        let mut digest = Sha256::new();
        digest.update(protocol);
        for (path, data) in &self.files {
            digest.update(Sha256::digest(path.as_bytes()));
            digest.update(Sha256::digest(data));
        }
        digest.finalize().into()
    }

    fn failure(&self, stdout: &str, stderr: &str) -> String {
        local::rust::build::compiler_errors(stdout, |name| {
            self.originals.get(&name.replace('\\', "/")).cloned()
        })
        .unwrap_or_else(|| stderr.to_owned())
    }

    fn verify_inputs(&self, file: &Path) -> Result<(), String> {
        let deps = fs::read_to_string(file).map_err(|e| format!("read compiler inputs: {e}"))?;
        let paths = deps
            .lines()
            .next()
            .and_then(|line| line.split_once(": "))
            .ok_or("missing compiler inputs")?
            .1
            .replace('\\', "/");
        let actual: BTreeSet<_> = paths.split_whitespace().collect();
        let expected: BTreeSet<_> = self.files.keys().map(String::as_str).collect();
        if let Some(path) = actual.difference(&expected).next() {
            return Err(format!(
                "Unexpected input {path:?}. A provider must be self-contained in lib.rs"
            ));
        }
        if let Some(path) = expected.difference(&actual).next() {
            return Err(format!("The compiler omitted the staged input {path:?}"));
        }
        Ok(())
    }
}

/// The host source that a program links, and where Cargo keeps its work.
pub(super) struct Sdk<'a> {
    /// The host's name in messages and folders.
    pub host: &'static str,
    pub root: &'a Path,
    pub lock: &'a [u8],
    pub manifest: &'a str,
    /// The folder for up to four builds, and the key of this one.
    pub builds: &'a Path,
    pub key: [u8; 32],
}

impl Sdk<'_> {
    /// Compile the stage alone and copy the program to `output`.
    pub fn build(
        &self,
        stage: &Stage,
        cargo: &Path,
        release: bool,
        (program, output): (&str, &Path),
        configure: impl FnOnce(&mut Command),
    ) -> Result<(), String> {
        let host = self.host;
        let io = |e: std::io::Error| format!("{host} module SDK {}: {e}", self.root.display());
        let toolchain = fs::read(self.root.join("rust-toolchain.toml")).map_err(io)?;
        if toolchain != include_bytes!("../../../rust-toolchain.toml") {
            return Err(format!("{host} SDK requires a different Rust toolchain"));
        }
        let tmp = tempfile::tempdir().map_err(io)?;
        let cwd = tmp.path();
        for (file, content) in &stage.files {
            let path = cwd.join(file);
            fs::create_dir_all(path.parent().unwrap()).map_err(io)?;
            fs::write(path, content).map_err(io)?;
        }
        fs::write(cwd.join("Cargo.toml"), self.manifest).map_err(io)?;
        fs::write(cwd.join("Cargo.lock"), self.lock).map_err(io)?;
        fs::write(cwd.join("rust-toolchain.toml"), toolchain).map_err(io)?;
        let (target, _lease) =
            exact_native_cache::workspace(self.builds, self.key, 4).map_err(io)?;
        // The linker on Windows cannot read a canonical path.
        let target = std::path::absolute(target).map_err(io)?;
        let mut cargo = Command::new(cargo);
        cargo
            .current_dir(cwd)
            .env_remove("RUSTFLAGS")
            .env_remove("CARGO_ENCODED_RUSTFLAGS")
            .env_remove("RUSTC_WRAPPER")
            .env_remove("RUSTC_WORKSPACE_WRAPPER")
            .env_remove("CARGO_BUILD_TARGET")
            .env_remove("RUSTUP_TOOLCHAIN");
        let vendor = self
            .root
            .with_file_name(format!("{}-vendor", host.to_ascii_lowercase()));
        if vendor.is_dir() {
            let path = quoted(&vendor)?;
            cargo
                .arg("--config")
                .arg(r#"source.crates-io.replace-with="vendored""#)
                .arg("--config")
                .arg(format!("source.vendored.directory={path}"));
        }
        cargo
            .args(["rustc", "--offline", "--message-format=json"])
            .arg("--target-dir")
            .arg(&target);
        if release {
            cargo.arg("--release");
        }
        configure(&mut cargo);
        let result = cargo
            .args(["--", "--emit=dep-info=inputs.d"])
            .output()
            .map_err(io)?;
        if !result.status.success() {
            return Err(format!(
                "{host} module compilation failed: {}",
                stage.failure(
                    &String::from_utf8_lossy(&result.stdout),
                    &String::from_utf8_lossy(&result.stderr)
                )
            ));
        }
        stage.verify_inputs(&cwd.join("inputs.d"))?;
        let program = format!("{program}{}", std::env::consts::EXE_SUFFIX);
        let built = target.join(if release { "release" } else { "debug" });
        fs::copy(built.join(program), output).map_err(io)?;
        Ok(())
    }
}

/// A path as a TOML string.
pub(super) fn quoted(path: &Path) -> Result<String, String> {
    let path = path.to_str().ok_or("the SDK path needs UTF-8")?;
    Ok(toml::Value::String(path.into()).to_string())
}

/// Cargo checks vendored sources against the lock file. The SDK owns the
/// remaining sources, including the shared engine and kernel tables.
pub(super) fn sdk_identity(root: &Path) -> std::io::Result<[u8; 32]> {
    let mut entries = fs::read_dir(root)?.collect::<Result<Vec<_>, _>>()?;
    entries.sort_by_key(|e| e.file_name());
    let mut digest = Sha256::new();
    for entry in entries {
        let name = entry.file_name();
        let kind = entry.file_type()?;
        let path = entry.path();
        digest.update(Sha256::digest(name.as_encoded_bytes()));
        if kind.is_dir() {
            digest.update([0]);
            digest.update(sdk_identity(&path)?);
        } else if kind.is_file() {
            digest.update([1]);
            digest.update(Sha256::digest(fs::read(path)?));
        } else {
            return Err(std::io::Error::other(format!(
                "unexpected SDK entry {}",
                path.display()
            )));
        }
    }
    Ok(digest.finalize().into())
}

#[cfg(test)]
mod tests;
