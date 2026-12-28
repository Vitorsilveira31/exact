//! The same data source answers resource calls on the Apple session worker and in a carrier.
use super::*;
use exact_engine_carrier::{live, Generated, Inputs};
use std::process::Command;

pub use live::Selection;

pub const MAC_STANDALONE: &str = "Live queries from rust.module.package need a standalone macOS build. Run `exact build macos` from source without a host pack.";

pub const IOS_STANDALONE: &str = "Live queries from rust.module.package need a standalone iOS build with the direct profile. Run `exact build ios --sdk simulator` or `exact build ios --sdk device --unsigned` from source without a host pack, and add `--release` for a release. Sign device bundles separately.";

/// The crate that answers live queries. One in `rust/` has fixed answers instead.
pub fn package<'a>(app: &Path, manifest: &'a contract::Manifest) -> Option<&'a str> {
    let package = manifest.json.pointer("/rust/module/package")?.as_str()?;
    unanswered(app).then_some(package)
}

pub use live::unanswered;

pub fn ios(
    app: &Path,
    manifest: &contract::Manifest,
    plan: &exact_plan::Plan,
    origin: bool,
) -> std::result::Result<Option<Box<Selection>>, String> {
    let Some(name) = package(app, manifest).filter(|_| exact_core_plan::has_app_sources(plan))
    else {
        return Ok(None);
    };
    if !manifest.data_actor().is_empty() {
        return Err(
            "Remove dataActor for rust.module.package queries, or implement the actor in app.ts."
                .into(),
        );
    }
    select(app, name, plan, origin).map(Box::new).map(Some)
}

pub fn select(
    app: &Path,
    package: &str,
    plan: &exact_plan::Plan,
    origin: bool,
) -> std::result::Result<Selection, String> {
    if native_views::local::has_calls(plan) {
        return Err(format!("rust.module.package `{package}` cannot also dispatch local module calls. Export the sources from app.ts instead."));
    }
    live::resource_queries(app, package, plan, origin)
}

/// A live export names the source even when its implementation is in another module.
pub(crate) fn drawing_module(
    app: &Path,
    queries: Option<&Selection>,
) -> Result<(PathBuf, String, String)> {
    match queries {
        Some(q) => Ok((q.data.clone(), q.package.clone(), q.constructor.clone())),
        None => Ok(exact_engine_carrier::drawing_module(app)?),
    }
}

pub(super) const LIBRARY: &str = "exact_query_product";

/// The entry of a generated crate that opens the data source on a session's worker.
pub(super) fn open(selected: &Selection) -> String {
    let make = exact_engine_carrier::construct(&selected.constructor);
    format!(
        r#"#[no_mangle]
pub fn exact_open_queries() -> exact_apple_session::mac_calls::Queries {{
    let mut adapter = exact_engine_carrier::Adapter({make});
    Box::new(move |name, args| adapter.answer(name, args))
}}
"#
    )
}

pub(super) fn archive_args(target: &str, directory: &str) -> Vec<String> {
    let mut args = strings(&["rustc", "--message-format=json-render-diagnostics"]);
    args.extend(staticlib_args(target, directory, "exact-query-product"));
    for arg in args
        .iter_mut()
        .filter(|arg| **arg == catalogue::RELEASE_CONFIG)
    {
        *arg = canvas::release_config();
    }
    args
}

pub(super) fn command(
    out: &Path,
    target: &Path,
    package: &str,
    piece: &str,
    selected: &Selection,
    args: &mut Vec<String>,
) -> Result<Command> {
    let dir = out.join("query-link");
    fs::create_dir_all(&dir)?;
    let folder = format!("apple/{piece}");
    let mut crates: Vec<(&str, &str, &[&str])> = vec![
        ("exact-apple-session", "apple", &[]),
        ("exact-engine-carrier", "engine/carrier", &[]),
    ];
    if piece != "session" {
        crates.push((package, &folder, &[]));
    }
    let generated = Generated {
        head: "[package]\nname = \"exact-query-product\"\nversion = \"0.0.0\"\nedition = \"2021\"\n[lib]\npath = \"link.rs\"\n",
        crates: &crates,
    };
    let inputs = Inputs::checkout(&selected.data, &selected.package, &root(), &generated)?;
    let manifest = dir.join("Cargo.toml");
    fs::write(&manifest, inputs.manifest())?;
    let host = package.replace('-', "_");
    let source = format!("extern crate {host};\n{}", open(selected));
    let link = dir.join("link.rs");
    if fs::read(&link).ok().as_deref() != Some(source.as_bytes()) {
        fs::write(link, source)?;
    }
    args.extend([
        "--manifest-path".into(),
        manifest.to_str().ok_or("query path is not UTF-8")?.into(),
    ]);
    let shim = canvas::Shim {
        manifest,
        features: &[],
        data: selected.data.clone(),
        inputs,
    };
    shim.cargo(target, args)
}
