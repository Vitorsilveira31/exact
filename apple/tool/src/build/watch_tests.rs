use super::*;

#[test]
fn the_watch_app_names_its_iphone_app() {
    let mut phone = PlistOptions::minimal("dev.exact.workout", "Workout");
    phone.short_version = "2.1".into();
    phone.build_version = "7".into();
    phone.languages = vec!["ja".into(), "en".into()];
    for (simulator, supported) in [(true, "WatchSimulator"), (false, "WatchOS")] {
        let info = info(&phone, &platform(simulator), true);
        for (key, value) in [
            ("CFBundleIdentifier", "dev.exact.workout.watchkitapp"),
            ("WKCompanionAppBundleIdentifier", "dev.exact.workout"),
            ("CFBundleShortVersionString", "2.1"),
            ("CFBundleVersion", "7"),
            ("CFBundleDevelopmentRegion", "ja"),
        ] {
            assert_eq!(info[key], value, "{key}");
        }
        assert_eq!(info["CFBundleSupportedPlatforms"], json!([supported]));
        assert_eq!(info["CFBundleLocalizations"], json!(phone.languages));
    }
    let bundle = Path::new("out/Workout.app");
    assert_eq!(path(bundle), Path::new("Watch/Workout.app"));
}

#[test]
#[ignore = "links the watch simulator product with Xcode"]
fn caltrain_watch_product() {
    let app = root().join("apps/caltrain");
    let entry = contract::Manifest::read(&app)
        .unwrap()
        .watch()
        .unwrap()
        .unwrap();
    let phone = PlistOptions::minimal("com.exact.caltrain", "Caltrain");
    let product = plan(&app, &entry).unwrap();
    let plain = tempfile::tempdir().unwrap();
    fs::copy(app.join("app.json"), plain.path().join("app.json")).unwrap();
    fs::write(plain.path().join(&entry.source), STATIONS_TITLE).unwrap();
    let control = plan(plain.path(), &entry).unwrap();
    for (dir, selected, linked) in [
        ("target/caltrain-watch", control, false),
        ("target/caltrain-query-watch", product, true),
    ] {
        let out = &Path::new("../..").join(dir);
        let archive = selected.query_archive(true, &out.join("work")).unwrap();
        let bundle = for_host(&entry, &selected, &phone, out, archive).unwrap();
        let bytes = fs::read(bundle.join(&phone.executable_name)).unwrap();
        let stop = b"Mountain View";
        assert_eq!(bytes.windows(stop.len()).any(|s| s == stop), linked);
    }
}

const STATIONS_TITLE: &str =
    "component CaltrainWatch:\n  view:\n    column gap=8:\n      text \"Stations\"\n";

#[test]
fn only_an_app_query_selects_the_data_crate() {
    let app = root().join("apps/caltrain");
    let entry = contract::Manifest::read(&app)
        .unwrap()
        .watch()
        .unwrap()
        .unwrap();
    let product = plan(&app, &entry).unwrap();
    let mut args = Vec::new();
    product.features(&mut args);
    assert!(args.iter().any(|arg| arg.contains("exact_live_queries")));
    assert_eq!(product.queries.unwrap().package, "caltrain-data");

    let scratch = tempfile::tempdir().unwrap();
    let dir = scratch.path();
    fs::copy(app.join("app.json"), dir.join("app.json")).unwrap();
    let source = dir.join(&entry.source);
    fs::copy(app.join(&entry.source), &source).unwrap();
    let errors = compile(dir, &entry).err().unwrap();
    assert!(errors.iter().any(|e| e.id == "watch-unanswered"
        && e.message.contains("`station`")
        && e.message.contains("watch.sync")));

    fs::write(source, STATIONS_TITLE).unwrap();
    assert!(plan(dir, &entry).unwrap().queries.is_none());
}

#[test]
fn a_grant_that_a_watch_cannot_serve_is_refused_by_name() {
    let scratch = tempfile::tempdir().unwrap();
    let app = scratch.path().join("app");
    let write = |path: &str, text: &str| {
        let path = app.join(path);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    };
    write(
        "app.json",
        r#"{"app":{"id":"org.example.pulse","name":"Pulse"},"watch":{"component":"Pulse","source":"watch.contract"},"rust":{"module":{"package":"pulse-logic"}}}"#,
    );
    write(
        "watch.contract",
        "component Pulse:\n  resource rate = rate() as shape string\n  view:\n    text rate\n",
    );
    write("logic/Cargo.toml", "[package]\nname = \"pulse-logic\"\n[lib]\ncrate-type = [\"cdylib\"]\n[dependencies]\npulse-data = { path = \"../data\" }\nexact-logic-abi = { path = \"../../sdk/logic/abi\" }\n");
    write(
        "logic/src/lib.rs",
        "exact_logic_abi::export!(pulse_data::Heart, pulse_data::Heart);",
    );
    write("data/Cargo.toml", "[package]\nname = \"pulse-data\"\n[dependencies]\nexact-data-seam = { path = \"../../sdk/data/seam\" }\n");
    let entry = contract::Manifest::read(&app).unwrap().watch().unwrap();
    let entry = entry.unwrap();
    for line in ["secret.keep token", "fs.read app:/data"] {
        write(
            "data/src/lib.rs",
            &format!("fn grants(&self) -> &str {{\n    \"{line}\"\n}}\n"),
        );
        let errors = compile(&app, &entry).err().unwrap();
        let refusal = format!("A watch app cannot serve `{line}`");
        assert!(
            errors.iter().any(|e| e.message.contains(&refusal)),
            "{errors:?}"
        );
    }
}

#[test]
fn a_companion_can_require_the_iphone_app() {
    let scratch = tempfile::tempdir().unwrap();
    let app = scratch.path();
    let phone = PlistOptions::minimal("org.example.pulse", "Pulse");
    let mut manifest: Value =
        serde_json::from_str(include_str!("../../tests/fixtures/watch-pulse/app.json")).unwrap();
    fs::write(
        app.join(manifest["watch"]["source"].as_str().unwrap()),
        "component Workout:\n  view:\n    text \"Connect on iPhone\"\n",
    )
    .unwrap();
    let watch = |manifest: &Value| {
        fs::write(app.join("app.json"), manifest.to_string()).unwrap();
        let entry = contract::Manifest::read(app)
            .unwrap()
            .watch()
            .unwrap()
            .unwrap();
        let product = plan(app, &entry).unwrap();
        let simulator = product.simulator_info(&phone);
        let device = product.properties(&phone, &platform(false));
        let key = "WKRunsIndependentlyOfCompanionApp";
        assert_eq!(simulator[key], device[key]);
        simulator
    };
    let key = "WKRunsIndependentlyOfCompanionApp";
    assert_eq!(watch(&manifest)[key], true);
    for independent in [false, true] {
        manifest["watch"]["independent"] = json!(independent);
        let info = watch(&manifest);
        assert_eq!(info[key], independent);
        assert_eq!(info["WKCompanionAppBundleIdentifier"], phone.bundle_id);
    }
}

#[test]
fn watch_provider_is_opt_in() {
    let scratch = tempfile::tempdir().unwrap();
    let app = scratch.path();
    let module = app.join("modules/pulse");
    fs::create_dir_all(module.join("ios")).unwrap();
    fs::write(module.join("ios/Pulse.swift"), "").unwrap();
    fs::write(
        module.join("module.contract"),
        "module:\n  requires device.health-read\n  read sampleBpm() -> number\n",
    )
    .unwrap();
    let mut manifest: Value =
        serde_json::from_str(include_str!("../../tests/fixtures/watch-pulse/app.json")).unwrap();
    fs::write(app.join("app.json"), manifest.to_string()).unwrap();
    let entry = contract::Manifest::read(app)
        .unwrap()
        .watch()
        .unwrap()
        .unwrap();
    let file = app.join(&entry.source);
    fs::write(&file, "component Workout:\n  view:\n    text \"Ready\"\n").unwrap();
    let phone = PlistOptions::minimal("org.example.pulse", "Pulse");
    let plain = plan(app, &entry).unwrap().simulator_info(&phone);
    assert!(plain.get("WKBackgroundModes").is_none());
    assert!(plain.get("NSHealthShareUsageDescription").is_none());
    fs::write(
        &file,
        r#"use sampleBpm from "local/pulse"
component Workout:
  resource bpm = sampleBpm() as shape number
  view:
    text(`${bpm}`)
"#,
    )
    .unwrap();
    let errors = compile(app, &entry).err().unwrap();
    assert!(
        errors
            .iter()
            .any(|e| e.id == "watch-unanswered" && e.message.contains("modules/pulse/watchos")),
        "{errors:?}"
    );
    fs::create_dir(module.join("watchos")).unwrap();
    fs::write(
        module.join("watchos/Pulse.swift"),
        "final class PulseModule: ExactModule {}",
    )
    .unwrap();
    let linked = plan(app, &entry).unwrap().simulator_info(&phone);
    assert!(linked.get("WKBackgroundModes").is_none(), "{linked}");
    assert_eq!(
        linked["NSHealthShareUsageDescription"],
        "Show your heart rate."
    );
    let set = |requirements: &str, settings: &Value| {
        fs::write(
            module.join("module.contract"),
            format!("module:\n{requirements}  read sampleBpm() -> number\n"),
        )
        .unwrap();
        fs::write(app.join("app.json"), settings.to_string()).unwrap();
        compile(app, &entry)
            .map(|product| product.simulator_info(&phone))
            .map_err(|errors| errors[0].message.clone())
    };
    let mut write = manifest.clone();
    write["grants"] = json!(["device.health-write"]);
    write["apple"]["permissions"] = json!({"NSHealthUpdateUsageDescription":"Save workouts."});
    let info = set("  requires device.health-write\n", &write).unwrap();
    assert_eq!(info["NSHealthUpdateUsageDescription"], "Save workouts.");
    assert!(info.get("NSHealthShareUsageDescription").is_none());
    assert!(info.get("WKBackgroundModes").is_none());

    let workout = "  requires device.workout-processing\n";
    assert!(set(workout, &manifest)
        .unwrap_err()
        .contains("device.workout-processing"));
    manifest["grants"] = json!(["device.health-read", "device.workout-processing"]);
    assert!(set(workout, &manifest)
        .unwrap_err()
        .contains("device.health-read"));
    let read = "  requires device.health-read\n";
    let info = set(&format!("{read}{workout}"), &manifest).unwrap();
    assert_eq!(info["WKBackgroundModes"], json!(["workout-processing"]));

    manifest["grants"] = json!([]);
    assert!(set(read, &manifest)
        .unwrap_err()
        .contains("device.health-read"));
    manifest["grants"] = json!(["device.health-read"]);
    manifest["apple"]["permissions"] = json!({});
    assert!(set(read, &manifest)
        .unwrap_err()
        .contains("NSHealthShareUsageDescription"));
}

#[test]
#[ignore = "links and signs the watch simulator product with Xcode"]
fn watch_swift_product() {
    let app = root().join("apple/tool/tests/fixtures/watch-pulse");
    let entry = contract::Manifest::read(&app)
        .unwrap()
        .watch()
        .unwrap()
        .unwrap();
    let product = plan(&app, &entry).unwrap();
    let phone = PlistOptions::minimal("org.example.pulse", "Pulse");
    let out = root().join("target/watch-pulse");
    let bundle = for_host(&entry, &product, &phone, &out, None).unwrap();
    for file in ["Keychain.entitlements", "Keychain.entitlements.der"] {
        assert!(!out.join("work").join(file).exists(), "{file}");
    }
    let props = bundle_info(&bundle).unwrap();
    assert_eq!(
        props["NSHealthShareUsageDescription"],
        "Show your heart rate."
    );
    assert_eq!(props["WKBackgroundModes"], json!(["workout-processing"]));
    let health = "com.apple.developer.healthkit";
    let binary = fs::read(bundle.join(&phone.executable_name)).unwrap();
    assert!(binary.windows(health.len()).any(|s| s == health.as_bytes()));
    let manifest = contract::Manifest::read(&app).unwrap();
    let mut device = exact_apple_stamp::plist::Entitlements::new(
        &manifest,
        &phone.bundle_id,
        exact_apple_stamp::SdkTarget::Device,
        false,
        false,
        false,
    )
    .watch_app(&manifest);
    assert!(!device.devices.contains_key(health));
    sign_health(&bundle, &mut device).unwrap();
    assert_eq!(device.devices[health], json!(true));
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "executes generated watch providers on the Mac"]
fn watch_replies_and_retirement() {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path();
    let dir = app.join("modules/probe");
    fs::create_dir_all(dir.join("watchos")).unwrap();
    fs::write(app.join("app.json"), r#"{"packages":["local/probe"]}"#).unwrap();
    fs::write(
        dir.join("module.contract"),
        "type Reading = { id: int }
module:
  read readID() -> int
  async save() -> Reading
  stream readings: Reading latest-value
  stream numbers: int lossless(2)
",
    )
    .unwrap();
    let tests = root().join("apple/tool/tests/watch");
    fs::copy(tests.join("Probe.swift"), dir.join("watchos/Probe.swift")).unwrap();
    let mut modules = modules::Modules::default();
    let plan = contract::compile("component Test:\n  view:\n    text \"Test\"\n").unwrap();
    modules.select(app, &plan, "local/probe").unwrap();
    let sdk = sdk_tool("xcrun", &strings(&["--sdk", "macosx", "--show-sdk-path"])).unwrap();
    let triple = "arm64-apple-macos26";
    let mut args = swift_link::optimized_module("Replies", "5", &sdk, triple);
    modules.link(app, app, &sdk, triple, &mut args).unwrap();
    args.extend(strings(&[
        "-I",
        app.to_str().unwrap(),
        "-o",
        app.join("exercise").to_str().unwrap(),
    ]));
    args.push(tests.join("Replies.swift").display().to_string());
    run_swift(&args, app).unwrap();
    assert_eq!(
        crate::run_in(app, "./exercise", &[]).unwrap(),
        "destroy\nclosed"
    );
}

#[test]
#[cfg(target_os = "macos")]
fn the_watch_catalog_and_bundle_name_the_same_primary_icon() {
    let dir = tempfile::tempdir().unwrap();
    let bundle = dir.path().join("Watch/Workout.app");
    let mut properties = info(
        &PlistOptions::minimal("dev.exact.workout", "Workout"),
        &platform(true),
        true,
    );
    let app = root().join("modules/packages/app-icon/tests/settings");
    let mut manifest = contract::Manifest::default();
    compile_icon(&app, &manifest, &platform(true), &bundle, &mut properties).unwrap();
    let car = bundle.join("Assets.car");
    assert!(!car.exists() && properties.get("CFBundleIcons").is_none());
    manifest.json = json!({"icons":[{"src":"assets/icon.png","sizes":"1024x1024"}]});
    compile_icon(&app, &manifest, &platform(true), &bundle, &mut properties).unwrap();
    publication::prepare_extension(&bundle, &properties).unwrap();
    let plist = bundle_info(&bundle).unwrap();
    let name = &plist["CFBundleIcons"]["CFBundlePrimaryIcon"]["CFBundleIconName"];
    assert_eq!(name, "AppIcon");
    let output = run(
        "xcrun",
        &strings(&["assetutil", "--info", &car.display().to_string()]),
    )
    .unwrap();
    let renditions: Vec<Value> = serde_json::from_str(&output).unwrap();
    assert!(renditions.iter().any(|r| r["Idiom"] == "watch"
        && r["AssetType"] == "Icon Image"
        && r["Name"] == *name
        && r["PixelWidth"] == 1024));
}

#[test]
fn watch_features_follow_the_plan() {
    let scratch = tempfile::tempdir().unwrap();
    let dir = scratch.path();
    fs::write(
        dir.join("app.json"),
        include_str!("../../tests/fixtures/watch-pulse/app.json"),
    )
    .unwrap();
    let entry = contract::Manifest::read(dir)
        .unwrap()
        .watch()
        .unwrap()
        .unwrap();
    for image in [false, true] {
        let symbol = if image {
            "      image \"symbol:heart.fill\" alt=\"Heart\" width=20 height=20\n"
        } else {
            ""
        };
        let source = format!(
            "component Workout:
  state done = 1 persist
  view:
    column:
      progress value=done max=4
{symbol}"
        );
        fs::write(dir.join(&entry.source), source).unwrap();
        let product = plan(dir, &entry).unwrap();
        let mut args = Vec::new();
        product.features(&mut args);
        let flags: Vec<_> = args
            .iter()
            .filter(|arg| arg.starts_with("build.rustflags="))
            .collect();
        assert_eq!(flags.len(), 1, "{args:?}");
        assert!(flags[0].contains("exact_root_settings"));
        assert_eq!(flags[0].contains("exact_canvas_images"), image);
        assert_eq!(flags[0].contains("exact_typography"), image);
    }
}
