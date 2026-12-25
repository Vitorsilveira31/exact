//! What an app has to declare and approve before a module reaches a device's data.

use super::*;

const RECORDING: &str = "geolocation.background-updates";
const PURPOSE: &str = "NSLocationWhenInUseUsageDescription";
const BOTH: &str = "geolocation\n  requires geolocation.background-updates";

fn provider_release(app: &App, requires: &str, doc: &Value) -> Result<Release, String> {
    app.file(
        "modules/scanner/module.contract",
        &format!("module:\n  requires {requires}\n  present start() -> bool\n"),
    );
    app.file("app.json", &doc.to_string());
    release_for(&app.0, Target::Ios, "map", &["local/scanner"])
}

fn location_manifest() -> Value {
    serde_json::json!({
        "packages":["local/scanner"], "grants":["geolocation", RECORDING],
        "apple":{"permissions":{(PURPOSE):"Record the route while locked."}}
    })
}

#[test]
fn seeded_ios_location_rejects_unpaired_or_unused_grants() {
    let app = App::new();
    let mut doc = location_manifest();
    for (requires, missing) in [
        (RECORDING, "requires geolocation"),
        ("geolocation", RECORDING),
    ] {
        let error = provider_release(&app, requires, &doc).unwrap_err();
        assert!(error.contains(missing), "{error}");
    }
    for (only, missing) in [(RECORDING, "geolocation"), ("geolocation", RECORDING)] {
        doc["grants"] = serde_json::json!([only]);
        assert!(provider_release(&app, BOTH, &doc)
            .unwrap_err()
            .contains(&format!("Add {missing} ")));
    }
}

#[test]
fn seeded_ios_location_recording_is_ios_only() {
    let app = App::new();
    provider_release(&app, BOTH, &location_manifest()).unwrap();
    for path in ["macos/Scanner.swift", "android/Scanner.kt", "web/index.js"] {
        app.file(&format!("modules/scanner/{path}"), "");
    }
    for target in [Target::Macos, Target::Android, Target::Web] {
        let error = load(&app.0, "local/scanner", target).unwrap_err();
        assert!(
            error.contains(RECORDING) && error.contains("iOS"),
            "{error}"
        );
    }
}

#[test]
fn seeded_ios_location_refusals_explain_both_safe_configurations() {
    let app = App::new();
    for requires in ["geolocation", BOTH] {
        let mut doc = location_manifest();
        if requires == "geolocation" {
            doc["grants"] = serde_json::json!(["geolocation"]);
        }
        for field in [
            "NSLocationAlwaysUsageDescription",
            "NSLocationAlwaysAndWhenInUseUsageDescription",
            "host.ios.backgroundModes",
        ] {
            let mut other = doc.clone();
            if field == "host.ios.backgroundModes" {
                other["host"]["ios"]["backgroundModes"] = serde_json::json!(["location"]);
            } else {
                other["apple"]["permissions"][field] = "Track visits.".into();
            }
            let error = provider_release(&app, requires, &other).unwrap_err();
            for hint in [
                field,
                "When In Use",
                RECORDING,
                "allowsBackgroundLocationUpdates",
                "terminates",
                PURPOSE,
            ] {
                assert!(error.contains(hint), "{error}");
            }
        }
        for blank in [Value::Null, "   ".into()] {
            doc["apple"]["permissions"][PURPOSE] = blank;
            assert!(provider_release(&app, requires, &doc)
                .unwrap_err()
                .contains(PURPOSE));
        }
    }
    for grant in ["geolocation-background", "geolocation.always"] {
        let mut doc = location_manifest();
        doc["grants"] = serde_json::json!([grant]);
        assert!(provider_release(&app, grant, &doc)
            .unwrap_err()
            .contains("When In Use"));
    }
}

#[test]
fn seeded_ios_location_pins_recording_and_purpose_to_the_binary() {
    let mut doc = location_manifest();
    let app = App::new();
    let reject = |binary: &Release, update: &Release| {
        assert!(binary.check(update).is_err());
        assert!(!update
            .delivery_capabilities()
            .is_subset(&binary.delivery_capabilities()));
    };
    let linked = provider_release(&app, BOTH, &doc).unwrap();
    let mut missing = linked.clone();
    assert!(missing.grants.remove(&GrantSpec::Capability {
        name: RECORDING.into()
    }));
    reject(&missing, &linked);
    doc["apple"]["permissions"][PURPOSE] = "Another purpose.".into();
    let changed = provider_release(&app, BOTH, &doc).unwrap();
    reject(&linked, &changed);
    doc["grants"] = serde_json::json!(["geolocation"]);
    let foreground = provider_release(&app, "geolocation", &doc).unwrap();
    reject(&foreground, &changed);
    doc["apple"]["permissions"][PURPOSE] = "Center the map.".into();
    reject(
        &foreground,
        &provider_release(&app, "geolocation", &doc).unwrap(),
    );
}

#[test]
fn reading_desk_requires_its_declared_access() {
    check_browser_grants("reading-room", "local/reading-desk", 4);
}

#[test]
fn form_check_requires_automation() {
    check_browser_grants("form-check", "local/webview-automation", 1);
}

fn check_browser_grants(folder: &str, id: &str, count: usize) {
    let source = Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../apps")
        .join(folder);
    let schema = load(&source, id, Target::Macos).unwrap();
    let required = &schema.slices[0].grants;
    apple_access(&source, id, Target::Macos, required).unwrap();

    let mut manifest: Value =
        serde_json::from_slice(&fs::read(source.join("app.json")).unwrap()).unwrap();
    let approved = manifest["grants"].as_array().unwrap().clone();
    assert_eq!(approved.len(), count);
    if id == "local/webview-automation" {
        assert_eq!(approved[0], "browser.automation");
    }
    let app = App::new();
    for index in 0..approved.len() {
        let mut grants = approved.clone();
        let denied = grants.remove(index);
        manifest["grants"] = Value::Array(grants);
        app.file("app.json", &manifest.to_string());
        let error = apple_access(&app.0, id, Target::Macos, required)
            .err()
            .expect("missing approval must block access");
        assert!(
            error.message.contains(denied.as_str().unwrap()),
            "{error:?}"
        );
    }
}

#[test]
fn ios_device_grants_select_only_the_approved_purpose() {
    let app = App::new();
    for (name, key) in [
        ("device.health-read", "NSHealthShareUsageDescription"),
        ("device.health-write", "NSHealthUpdateUsageDescription"),
        ("device.photos-add", "NSPhotoLibraryAddUsageDescription"),
        ("local-auth", "NSFaceIDUsageDescription"),
    ] {
        let required = [GrantSpec::Capability { name: name.into() }];
        let access = |target| apple_access(&app.0, "local/scanner", target, &required);
        let mut doc = serde_json::json!({
            "grants": [name],
            "apple": {"permissions": {
                (key): "  ",
                "NSPhotoLibraryUsageDescription": "Browse albums."
            }}
        });
        app.file("app.json", &doc.to_string());
        let Err(error) = access(Target::Ios) else {
            panic!("accepted a blank purpose for {name}");
        };
        assert_eq!(error.missing_purpose, Some(key));
        assert!(error.message.contains(name));
        assert!(access(Target::Macos).unwrap().purposes.is_empty());

        doc["apple"]["permissions"][key] = "  Track a workout.  ".into();
        app.file("app.json", &doc.to_string());
        assert_eq!(
            access(Target::Ios).unwrap().purposes,
            BTreeMap::from([(key.into(), "Track a workout.".into())])
        );
    }
}

#[test]
fn apple_photo_reader_needs_a_declared_purpose_and_tracks_changes() {
    let app = App::new();
    app.file(
        "modules/scanner/module.contract",
        "module:\n  requires photos.library\n  present scan() -> string\n",
    );
    let record = |purpose: &str| {
        let doc = serde_json::json!({
            "packages":["local/scanner"],"grants":["photos.library"],
            "apple":{"permissions":{"NSPhotoLibraryUsageDescription":purpose}}
        });
        app.file("app.json", &doc.to_string());
        release_for(&app.0, Target::Ios, "shop", &["local/scanner"])
    };
    let reader = record("Read test album").unwrap();
    assert!(reader
        .check(&record("Read a different album").unwrap())
        .is_err());
    assert!(record("  ")
        .unwrap_err()
        .contains("NSPhotoLibraryUsageDescription"));
}

#[test]
fn seeded_ios_call_transport_needs_its_own_microphone_and_both_approvals() {
    let app = App::new();
    let mic = "media.microphone";
    let calls = "device.calls";
    let purpose = "NSMicrophoneUsageDescription";
    let mut doc = serde_json::json!({
        "packages":["local/scanner"], "grants":[mic, calls],
        "apple":{"permissions":{(purpose):"  Talk during calls.  "}}
    });
    let both = "media.microphone\n  requires device.calls";
    let linked = provider_release(&app, both, &doc).unwrap();
    for target in [Target::Web, Target::Macos, Target::Android, Target::Linux] {
        let error = load(&app.0, "local/scanner", target).unwrap_err();
        assert!(
            error.contains(calls) && error.contains("iOS only"),
            "{error}"
        );
    }
    let module = load(&app.0, "local/scanner", Target::Ios).unwrap();
    let access = apple_access(
        &app.0,
        "local/scanner",
        Target::Ios,
        &module.slices[0].grants,
    )
    .unwrap();
    assert_eq!(
        access.background_modes,
        BTreeSet::from(["audio".into(), "voip".into()])
    );
    assert_eq!(access.purposes[purpose], "Talk during calls.");
    let partial = provider_release(&app, calls, &doc).unwrap_err();
    assert!(partial.contains(mic), "{partial}");
    for (only, missing) in [(calls, mic), (mic, calls)] {
        doc["grants"] = serde_json::json!([only]);
        let error = provider_release(&app, both, &doc).unwrap_err();
        assert!(error.contains(missing), "{error}");
    }
    let plain = provider_release(&app, mic, &doc).unwrap();
    assert!(plain.check(&linked).is_err());
    assert!(!linked
        .delivery_capabilities()
        .is_subset(&plain.delivery_capabilities()));
    doc["grants"] = serde_json::json!([mic, calls]);
    doc["apple"]["permissions"][purpose] = "   ".into();
    assert!(provider_release(&app, both, &doc)
        .unwrap_err()
        .contains(purpose));
}

#[test]
fn seeded_ios_calls_reject_unowned_modes_and_push_wake() {
    let app = App::new();
    app.file(
        "modules/scanner/module.contract",
        "module:\n  requires device.calls-push\n  present start() -> bool\n",
    );
    for error in [
        load(&app.0, "local/scanner", Target::Ios).unwrap_err(),
        declaration(&app.0, "local/scanner").unwrap_err(),
    ] {
        assert!(error.contains("Remove device.calls-push"), "{error}");
    }
    for mode in ["audio", "voip"] {
        let doc = serde_json::json!({"host":{"ios":{"backgroundModes":[mode]}},"grants":["device.calls"]});
        let error = check_ios_background(&doc, &BTreeSet::new()).unwrap_err();
        assert!(
            error.contains(mode) && error.contains("host.ios.backgroundModes"),
            "{error}"
        );
    }
    for grant in [
        "device.calls",
        "device.calls purpose.calls",
        "device.calls-push",
    ] {
        let doc = serde_json::json!({"grants":[grant]});
        let error = check_ios_background(&doc, &BTreeSet::new()).unwrap_err();
        assert!(error.contains("device.calls"), "{error}");
    }
    let doc = serde_json::json!({
        "packages":["local/scanner","local/barcode"],
        "grants":["media.microphone","device.calls"],
        "apple":{"permissions":{"NSMicrophoneUsageDescription":"Talk during calls."}}
    });
    for provider in ["barcode", "scanner"] {
        app.file(&format!("modules/{provider}/ios/Transport.swift"), "");
        app.file(&format!("modules/{provider}/module.contract"),
            "module:\n  requires media.microphone\n  requires device.calls\n  present connect() -> bool\n");
    }
    app.file("app.json", &doc.to_string());
    let error = release_for(
        &app.0,
        Target::Ios,
        "calls",
        &["local/scanner", "local/barcode"],
    )
    .unwrap_err();
    for name in ["local/scanner", "local/barcode", "device.calls"] {
        assert!(error.contains(name), "{error}");
    }
}

#[test]
fn seeded_ios_speech_capture_cannot_take_over_call_audio() {
    let app = App::new();
    let mut doc = serde_json::json!({
        "packages":["local/scanner","local/speech"],
        "grants":["media.microphone","device.calls","speech.recognize"],
        "apple":{"permissions":{"NSMicrophoneUsageDescription":"Talk during calls.",
                               "NSSpeechRecognitionUsageDescription":"Dictate replies."}}
    });
    for (path, source) in install::files("speech").unwrap() {
        app.file(&format!("modules/speech/{path}"), &source);
    }
    provider_release(&app, "media.microphone\n  requires device.calls", &doc).unwrap();
    let error = release_for(
        &app.0,
        Target::Ios,
        "calls",
        &["local/speech", "local/scanner"],
    )
    .unwrap_err();
    assert!(
        error.contains("speech.recognize") && error.contains("device.calls"),
        "{error}"
    );
    doc["grants"] = serde_json::json!(["media.microphone", "speech.recognize"]);
    app.file("app.json", &doc.to_string());
    release_for(&app.0, Target::Ios, "calls", &["local/speech"]).unwrap();
}

#[test]
fn apple_picked_files_require_a_temporary_read_grant() {
    let app = App::new();
    for target in [Target::Ios, Target::Macos] {
        for (scope, allowed) in [("app:/tmp", true), ("doc:/", false), ("app:/data", false)] {
            let grant = format!("fs.read {scope}");
            app.file(
                "app.json",
                &serde_json::json!({"grants":[grant]}).to_string(),
            );
            let required = [GrantSpec::Capability {
                name: "fs.read".into(),
            }];
            let result = apple_access(&app.0, "local/scanner", target, &required);
            assert_eq!(result.is_ok(), allowed, "{} {grant}", target.as_str());
        }
    }
}
