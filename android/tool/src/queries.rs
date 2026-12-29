//! Link the app's data crate into the Android session library.
use crate::Result;
use exact_engine_carrier::{live, Generated, Inputs};
use exact_plan::Plan;
use std::{collections::HashSet, fs, path::Path};

pub fn select(
    app: &Path,
    manifest: &contract::Manifest,
    plan: &Plan,
    standalone: bool,
    origin: bool,
) -> Result<Option<live::Selection>> {
    let Some(package) = manifest
        .json
        .pointer("/rust/module/package")
        .and_then(|v| v.as_str())
        .filter(|_| exact_core_plan::has_app_sources(plan) && live::unanswered(app))
    else {
        return Ok(None);
    };
    let sources = exact_core_plan::app_sources(plan).join(", ");
    if !standalone {
        return Err(format!(
            "rust.module.package `{package}` needs a standalone Android build for {sources}. Build from a checkout on macOS or Linux without a host pack or export the sources from app.ts."
        ));
    }
    if !manifest.data_actor().is_empty() {
        return Err(format!(
            "Remove dataActor for rust.module.package `{package}` or export {sources} from app.ts."
        ));
    }
    if let Some(line) = contract::data_grants(app)?.lines().next() {
        return Err(format!(
            "Android cannot serve `{line}` to a Rust data source. Answer {sources} from app.ts."
        ));
    }
    live::resource_queries(app, package, plan, origin)
        .map(Some)
        .map_err(|why| format!("Android cannot answer {sources}. {why}"))
}

pub(crate) fn needs_bytecode(
    plan: &Plan,
    dex_classes: &HashSet<String>,
    android_exports: &HashSet<&str>,
    bytecode: bool,
) -> Result<bool> {
    let queries = dex_classes.contains("exact.android.RustSources");
    let calls = exact_core_plan::has_app_sources(plan);
    for method in ["createStandalone", "wake"] {
        let export = format!("Java_exact_android_RustSources_{method}");
        reject_if!(android_exports.contains(export.as_str()) != queries =>
                "RustSources and {export} must ship together. Rebuild the Android host.");
    }
    reject_if!(queries && (!calls || bytecode) =>
            "RustSources requires app sources without app.ibc. Rebuild the Android host.");
    Ok(calls && !queries)
}

/// Write the outer cdylib in the APK stage. Cargo's JSON goes to the same
/// artifact reader that copies the ordinary host under the Android build lock.
pub(crate) fn build(
    app: &Path,
    stage: &Path,
    target: &Path,
    profile: &str,
    features: &[std::ffi::OsString],
) -> Result<()> {
    let root = crate::workspace()?;
    let plan = crate::read_plan(&stage.join("assets/app.plan"))?;
    let manifest = crate::hybrid_verify::app_manifest(app)?;
    let selected = select(app, &manifest, &plan, true, false)?
        .ok_or("Android needs a live rust.module.package or exports from app.ts.")?;
    reject_if!(selected.sdk.canonicalize().ok().as_ref() != Some(&root) => "Use exact-data-seam and exact-logic-abi from the same checkout as the Android builder.");
    let features = features
        .iter()
        .filter(|s| *s != "--features")
        .map(|s| s.to_str().ok_or("expected an Android host feature"))
        .collect::<std::result::Result<Vec<_>, _>>()?;
    let workspace = fs::read_to_string(root.join("Cargo.toml"))
        .map_err(|e| e.to_string())?
        .parse::<toml::Table>()
        .map_err(|e| e.to_string())?;
    let mut profiles = workspace
        .get("profile")
        .and_then(toml::Value::as_table)
        .ok_or("Restore the build profiles in the checkout's Cargo.toml.")?
        .clone();
    profiles.retain(|name, _| matches!(name, "host-dev" | "release" | "web"));
    let head = format!(
        r#"[package]
name = "exact-android-queries"
version = "0.0.0"
edition = "2021"
[lib]
path = "link.rs"
crate-type = ["cdylib"]
{}"#,
        toml::to_string(&toml::toml! { profile = profiles }).map_err(|e| e.to_string())?
    );
    let generated = Generated {
        head: &head,
        crates: &[
            ("exact-android", "android/hybrid", &features),
            ("exact-engine-carrier", "engine/carrier", &[]),
        ],
    };
    let inputs = Inputs::checkout(&selected.data, &selected.package, &root, &generated)?;
    let dir = query_stage(stage)?;
    fs::write(dir.join("Cargo.toml"), inputs.manifest()).map_err(|e| e.to_string())?;
    let names = exact_core_plan::app_sources(&plan);
    let make = exact_engine_carrier::construct(&selected.constructor);
    let link = format!(
        r#"#![allow(dead_code, non_upper_case_globals, unused_imports)]
exact_android::register_rust_sources!({names:?}, |wake| {{
    exact_android::query_worker(wake, |wake| {{
        let mut source = exact_engine_carrier::Waking::new({make}, move || wake());
        move |name, args| source.answer(name, args)
    }})
}});
"#
    );
    fs::write(dir.join("link.rs"), link).map_err(|e| e.to_string())?;
    inputs.lock(&dir, target)?;
    let status = inputs
        .cargo("build", &dir, target)?
        .args([
            "--profile",
            profile,
            "--config",
            &format!("profile.{profile}.strip=false"),
            "--target",
            &std::env::var("EXACT_ANDROID_QUERY_TARGET")
                .unwrap_or_else(|_| "aarch64-linux-android".into()),
            "--message-format=json-render-diagnostics",
            "--target-dir",
        ])
        .arg(target)
        .status()
        .map_err(|e| e.to_string())?;
    reject_if!(!status.success() => "Cannot link {} into the Android app.", selected.package);
    Ok(())
}

fn query_stage(stage: &Path) -> Result<std::path::PathBuf> {
    let dir = stage.join("queries");
    fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
    Ok(dir)
}

#[test]
fn both_arm_targets_can_stage_the_same_data_crate() {
    let stage = tempfile::tempdir().unwrap();
    for abi in ["arm64-v8a", "armeabi-v7a"] {
        let dir = query_stage(stage.path()).unwrap();
        fs::write(dir.join("link.rs"), abi).unwrap();
    }
}

#[test]
fn a_grant_that_android_cannot_serve_is_refused_by_name() {
    let app = tempfile::tempdir().unwrap();
    let file = |name: &str, text: &str| {
        let path = app.path().join(name);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    };
    file(
        "app.contract",
        "component App:\n  resource token = token() as shape string\n  view:\n    text token\n",
    );
    file(
        "app.json",
        r#"{"app":{"id":"com.example.keeps","name":"Keeps"},"rust":{"module":{"package":"keeps-logic"}}}"#,
    );
    file(
        "data/src/lib.rs",
        "fn grants(&self) -> &str {\n    \"secret.keep token\"\n}\n",
    );
    let plan = contract::compile_path(&app.path().join("app.contract")).unwrap();
    let manifest = contract::Manifest::read(app.path()).unwrap();
    let refusal = select(app.path(), &manifest, &plan, true, false).unwrap_err();
    assert!(refusal.contains("`secret.keep token`"), "{refusal}");
}
