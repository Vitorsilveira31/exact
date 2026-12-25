//! The watch app inside the iPhone app (LLP 1126.002 D7, D10).
use super::*;
use exact_apple_stamp::plist::PlistOptions;
use serde_json::{json, Value};

/// The first watchOS on arm64.
const MINIMUM_OS: &str = "26.0";

/// `Watch/<Name>.app`, from the name of the phone's bundle.
pub(super) fn path(phone: &Path) -> PathBuf {
    Path::new("Watch").join(phone.file_name().unwrap_or_default())
}

struct Platform {
    sdk: &'static str,
    name: &'static str,
    target: &'static str,
    suffix: &'static str,
}

fn platform(simulator: bool) -> Platform {
    if simulator {
        Platform {
            sdk: "watchsimulator",
            name: "WatchSimulator",
            target: "aarch64-apple-watchos-sim",
            suffix: "-simulator",
        }
    } else {
        Platform {
            sdk: "watchos",
            name: "WatchOS",
            target: "aarch64-apple-watchos",
            suffix: "",
        }
    }
}

fn info(phone: &PlistOptions, platform: &Platform) -> Value {
    json!({
        "CFBundleIdentifier": format!("{}.watchkitapp", phone.bundle_id),
        "CFBundleName": phone.bundle_name,
        "CFBundleDisplayName": phone.display_name.as_ref().unwrap_or(&phone.bundle_name),
        "CFBundleExecutable": phone.executable_name,
        "CFBundlePackageType": "APPL",
        "CFBundleShortVersionString": phone.short_version,
        "CFBundleVersion": phone.build_version,
        "CFBundleSupportedPlatforms": [platform.name],
        "DTPlatformName": platform.sdk,
        "MinimumOSVersion": MINIMUM_OS,
        "UIDeviceFamily": [4],
        "WKApplication": true,
        "WKCompanionAppBundleIdentifier": phone.bundle_id,
        "WKRunsIndependentlyOfCompanionApp": true,
    })
}

/// Refuse before the phone's link, which takes minutes.
pub(super) fn require_target(simulator: bool) -> Result<()> {
    let target = platform(simulator).target;
    let library = run(
        "rustc",
        &strings(&["--print", "target-libdir", "--target", target]),
    )?;
    reject_if!(!Path::new(library.trim()).is_dir() =>
        Failure::environment(format!("The watch app needs a Rust target. Run `rustup target add {target}`.")));
    Ok(())
}

fn session(platform: &Platform, settings: bool) -> Result<PathBuf> {
    let target = platform.target;
    let base = Path::new("target/skelios");
    let mut args = rust_archive_in(target, "target/skelios/rust-watch", "exact-apple-session");
    if settings {
        push_rustflags(&mut args, &["--cfg", "exact_root_settings"]);
    }
    args.push("--message-format=json-render-diagnostics".into());
    let mut cargo = catalogue::device_cargo(&root(), base, &mut args)?;
    cargo.env("WATCHOS_DEPLOYMENT_TARGET", MINIMUM_OS);
    core_product::run_archive(cargo, &args, "exact_apple_session")
}

/// Build the watch app into the phone's bundle, before the phone's signature seals it.
pub(super) fn package(ctx: &swift_link::SwiftLinkInputs<'_>, phone: &PlistOptions) -> Result<()> {
    let_or_return!(Some(entry) = &ctx.own.watch => Ok(()));
    let plan = contract::watch::compile_drawn(ctx.app_dir, entry)
        .map_err(|errors| Failure::check(contract::format_compile_errors(&errors)))?;
    let platform = platform(ctx.options.simulator);
    let archive = session(&platform, plan.root_settings_required())?;
    let bundle = ctx.bundle.join(path(ctx.bundle));
    publication::prepare_extension(&bundle, &info(phone, &platform))?;
    fs::write(bundle.join("watch.plan"), plan.encode())?;
    let work = ctx.out.join("watch");
    fs::create_dir_all(&work)?;
    fs::write(work.join("Scene.h"), exact_scene::C_HEADER)?;
    let scene = work.join("Scene.swift");
    fs::write(&scene, exact_scene::SWIFT)?;

    let sdk = sdk_tool(
        "xcrun",
        &strings(&["--sdk", platform.sdk, "--show-sdk-path"]),
    )?;
    let triple = format!("arm64-apple-watchos{MINIMUM_OS}{}", platform.suffix);
    let executable = bundle.join(&phone.executable_name);
    let mut args = strings(&["--sdk", platform.sdk]);
    args.extend(swift_link::optimized_module(
        "ExactWatch",
        "5",
        &sdk,
        &triple,
    ));
    let mut sources = vec!["WatchApp", "WatchDriver"];
    if !entry.sync.is_empty() {
        args.extend(strings(&["-D", "WATCH_SYNC"]));
        sources.push("PhoneLink");
    }
    args.extend([
        "-I".into(),
        work.display().to_string(),
        "-import-objc-header".into(),
        root().join("apple/include/Session.h").display().to_string(),
        scene.display().to_string(),
    ]);
    args.extend(sources.iter().map(|name| {
        let file = root().join(format!("apple/watch/{name}.swift"));
        file.display().to_string()
    }));
    args.extend([
        archive.display().to_string(),
        "-Xlinker".into(),
        "-dead_strip".into(),
        "-o".into(),
        executable.display().to_string(),
    ]);
    run_swift(&args, ctx.swift_cache_root)?;
    publication::finish_extension(&bundle, &executable, ctx.options.simulator)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_watch_app_names_its_iphone_app() {
        let mut phone = PlistOptions::minimal("dev.exact.workout", "Workout");
        phone.short_version = "2.1".into();
        phone.build_version = "7".into();
        for (simulator, supported) in [(true, "WatchSimulator"), (false, "WatchOS")] {
            let info = info(&phone, &platform(simulator));
            for (key, value) in [
                ("CFBundleIdentifier", "dev.exact.workout.watchkitapp"),
                ("WKCompanionAppBundleIdentifier", "dev.exact.workout"),
                ("CFBundleShortVersionString", "2.1"),
                ("CFBundleVersion", "7"),
            ] {
                assert_eq!(info[key], value, "{key}");
            }
            assert_eq!(info["CFBundleSupportedPlatforms"], json!([supported]));
        }
        let bundle = Path::new("out/Workout.app");
        assert_eq!(path(bundle), Path::new("Watch/Workout.app"));
    }
}
