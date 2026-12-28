//! The inputs to hybrid APK verification, resolved independently of the APK (LLP 1224.000 D3).

use super::{hybrid_package, normalize_package, validate_abis, BUILT_IN_WORLDS};
use crate::world_table::{
    parse_worlds_value, resolve_world, surfaces, world_stem, WorldPackage, WorldSpec,
};
use crate::Result;
use exact_toolchain_api::android_sdk;
use std::fs;
use std::path::{Path, PathBuf};

/// Options for [`verify_hybrid_apk`](super::verify_hybrid_apk).
#[derive(Clone, Debug, Default)]
pub struct HybridVerifyOptions {
    pub apk: PathBuf,
    pub abis: Option<String>,
    pub host_dev: bool,
    /// The host also has features that the plan does not use.
    pub all_features: bool,
    #[cfg(any(windows, test))]
    pub expected_plan: Option<Vec<u8>>,
    #[cfg(any(windows, test))]
    pub from_host_jars: bool,
    #[cfg(any(windows, test))]
    pub precompiled_host: bool,
    pub app_dir: Option<PathBuf>,
    pub package_override: Option<String>,
    pub version_override: Option<String>,
    pub build_number_override: Option<String>,
    pub world_override: Option<Option<String>>,
    pub unstripped_android: Option<PathBuf>,
    pub unstripped_surface: Option<PathBuf>,
    pub allow_cleartext: bool,
    pub expect_dynamic_colours: bool,
    pub expect_native_views: Option<bool>,
    pub expect_delivery: bool,
}

#[cfg(any(windows, test))]
impl HybridVerifyOptions {
    pub(crate) fn for_host_pack(plan: Option<&exact_plan::Plan>) -> Self {
        Self {
            precompiled_host: true,
            expected_plan: plan.map(exact_plan::Plan::encode),
            expect_dynamic_colours: plan.is_some_and(exact_core_link::plan_uses_android_palette),
            expect_native_views: Some(false),
            ..Self::default()
        }
    }
}

/// Parse `exact-android-tool verify-hybrid` CLI arguments, rejecting conflicting flags.
pub fn parse_verify_hybrid_args(
    rest: &[std::ffi::OsString],
    usage: &str,
) -> Result<HybridVerifyOptions> {
    let Some(apk) = rest.first() else {
        bail!("missing APK path for verify-hybrid; {usage}");
    };
    let mut opts = HybridVerifyOptions {
        apk: PathBuf::from(apk),
        ..Default::default()
    };
    let mut args = rest[1..].iter();
    while let Some(arg) = args.next() {
        let flag = arg.to_str().unwrap_or("");
        let path = |arg: Option<&std::ffi::OsString>| {
            arg.map(PathBuf::from)
                .ok_or_else(|| format!("missing path after {flag}"))
        };
        let mut text = |kind| {
            args.next()
                .and_then(|arg| arg.to_str())
                .map(str::to_owned)
                .ok_or_else(|| format!("missing {kind} after {flag}"))
        };
        match flag {
            "--abis" => {
                let value = text("ABI list")?;
                validate_abis(&value)?;
                opts.abis = Some(value);
            }
            "--app-dir" => opts.app_dir = Some(path(args.next())?),
            "--unstripped-android" => opts.unstripped_android = Some(path(args.next())?),
            "--unstripped-surface" => opts.unstripped_surface = Some(path(args.next())?),
            "--package" => opts.package_override = Some(text("package")?),
            "--expect-world" => opts.world_override = Some(Some(text("world name")?)),
            "--no-world" => opts.world_override = Some(None),
            "--expect-native-views" | "--no-native-views" => {
                let expected = flag == "--expect-native-views";
                let prior = opts.expect_native_views.replace(expected);
                reject_if!(prior.is_some_and(|prior| prior != expected) =>
                    "conflicting verify-hybrid flags: --expect-native-views and --no-native-views");
            }
            "--host-dev" => opts.host_dev = true,
            "--all-features" => opts.all_features = true,
            "--allow-cleartext" => opts.allow_cleartext = true,
            "--expect-dynamic-colours" => opts.expect_dynamic_colours = true,
            "--expect-delivery" => opts.expect_delivery = true,
            other => bail!("unknown verify-hybrid flag {other:?}; {usage}"),
        }
    }
    if opts.app_dir.is_some() {
        opts = opts.with_version_env()?;
    }
    Ok(opts)
}

/// Resolved package and world expectations derived independently from `app.json` and overrides.
#[derive(Clone, Debug)]
pub(crate) struct HybridExpectation {
    pub manifest: Option<contract::Manifest>,
    pub package: String,
    pub world: Option<WorldPackage>,
    /// Whether the app draws canvases with its own Rust types.
    pub surfaces: bool,
    pub min_sdk: u32,
    pub allow_cleartext: bool,
}

fn app_json(app: &Path) -> Result<Option<PathBuf>> {
    reject_if!(!app.is_dir() => "--app-dir {} does not exist or is not a directory", app.display());
    let path = app.join("app.json");
    if matches!(path.symlink_metadata(), Err(e) if e.kind() == std::io::ErrorKind::NotFound) {
        return Ok(None);
    }
    reject_if!(!path.is_file() => "read {}: expected a regular file", path.display());
    Ok(Some(path))
}

pub(crate) fn app_config(app: &Path) -> Result<serde_json::Value> {
    match app_json(app)? {
        Some(path) => crate::world_table::read_app_json(&path),
        None => Ok(serde_json::Value::Null),
    }
}

pub(crate) fn app_manifest(app: &Path) -> Result<contract::Manifest> {
    app_json(app)?;
    contract::Manifest::read(app)
}

pub fn minimum_sdk(config: &serde_json::Value, world: bool) -> Result<u32> {
    let maximum = || {
        let ndk = android_sdk::hybrid_ndk(&android_sdk::root()?);
        let bytes = fs::read(ndk.join("meta/platforms.json")).ok()?;
        let levels: serde_json::Value = serde_json::from_slice(&bytes).ok()?;
        u32::try_from(levels["max"].as_u64()?).ok()
    };
    let limit = maximum();
    contract::Manifest::android_minimum(config, world, limit)
}

/// A package override changes only the package, leaving the declared world intact.
pub(crate) fn resolve_expectations(options: &HybridVerifyOptions) -> Result<HybridExpectation> {
    let manifest = options.app_dir.as_deref().map(app_manifest).transpose()?;
    let value = manifest
        .as_ref()
        .map_or(&serde_json::Value::Null, |m| &m.json);
    let mut package = hybrid_package(value)?;
    let app_world = parse_worlds_value(value)?;
    if let Some(raw) = &options.package_override {
        package = normalize_package(raw)?;
    }
    let world = match &options.world_override {
        Some(None) => None,
        Some(Some(stem)) if app_world.as_ref().map(|w| &w.stem) != Some(stem) => {
            let package = BUILT_IN_WORLDS
                .into_iter()
                .find(|name| world_stem(name).is_ok_and(|s| s == *stem))
                .ok_or_else(|| format!("declare world {stem:?} in app.json and pass --app-dir"))?;
            Some(WorldSpec {
                package: package.to_owned(),
                stem: stem.clone(),
                multi_touch: false,
            })
        }
        _ => app_world,
    }
    .map(|spec| resolve_world(&crate::workspace()?, options.app_dir.as_deref(), spec))
    .transpose()?;
    let surfaces = !surfaces::declared(value)?.is_empty();
    Ok(HybridExpectation {
        package,
        min_sdk: minimum_sdk(value, world.is_some() || surfaces)?,
        manifest,
        world,
        surfaces,
        allow_cleartext: options.allow_cleartext,
    })
}
