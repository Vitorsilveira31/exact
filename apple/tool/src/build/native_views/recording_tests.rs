use super::*;
use local::media::{LEVEL, PACKAGE_ID, PHOTO, PLAYBACK_LEVEL, START, START_VIDEO};

#[test]
fn recording_alone_selects_only_foreground_calls() {
    let app = tempfile::tempdir().unwrap();
    let entry = app.path().join("app.contract");
    fs::write(
        &entry,
        format!(
            r#"use {START} from "{PACKAGE_ID}"
component App:
  action record:
    {START}()
  view:
    button "Record" press=record
"#
        ),
    )
    .unwrap();
    let manifest = app.path().join("app.json");
    let mut app_json = serde_json::json!({
        "app":{"name":"Voice","id":"dev.exact.voice"},"packages":[PACKAGE_ID],
        "grants":["media.microphone"],
        "apple":{"permissions":{"NSMicrophoneUsageDescription":"Record a voice note."}}
    });
    fs::write(&manifest, app_json.to_string()).unwrap();
    let contract::PortCompiled::Ordinary(plan, _) =
        contract::compile_path_ported_for_target(&entry, "ios").unwrap()
    else {
        panic!("expected an ordinary app")
    };
    let pkg = ios(&plan, app.path()).unwrap();
    assert!(pkg.calls && pkg.temporary_files && !pkg.picked_files);
    assert!(!pkg.providers[0].bindings.contains(LEVEL));
    assert!(!pkg.background_calls);

    // Selecting the permission stub must not depend on importing local/voice.
    let fixture = root().join("modules/packages/media/tests/ios");
    let media = ios(&plan, &fixture).unwrap();
    assert_eq!(
        media.capture_access,
        Some(fixture.join("CaptureAccess.swift"))
    );
    assert!(pkg.capture_access.is_none());

    app_json["apple"]["permissions"] = serde_json::json!({});
    fs::write(manifest, app_json.to_string()).unwrap();
    let issues = crate::admit_ios_plan(&plan, app.path(), false).unwrap_err();
    assert_eq!(issues.len(), 1);
    assert_eq!(
        issues[0].key.as_deref(),
        Some("apple.permissions.NSMicrophoneUsageDescription")
    );
}

fn recording_providers(check: impl Fn(&Packages)) {
    let app = tempfile::tempdir().unwrap();
    let entry = app.path().join("app.contract");
    let manifest = app.path().join("app.json");
    let mut doc = serde_json::json!({
        "app":{"name":"Movie","id":"dev.exact.movie"},"packages":[PACKAGE_ID],
        "grants":["media.microphone","media.camera"],
        "apple":{"permissions":{"NSMicrophoneUsageDescription":"Sound","NSCameraUsageDescription":"Video"}}
    });
    for calls in [
        &[START][..],
        &[START_VIDEO],
        &[START, START_VIDEO],
        &[START, START_VIDEO, LEVEL],
        &[START, START_VIDEO, LEVEL, PHOTO],
        &[PLAYBACK_LEVEL],
        &[PLAYBACK_LEVEL, START],
        &[PLAYBACK_LEVEL, START, LEVEL],
        &[PLAYBACK_LEVEL, START_VIDEO],
    ] {
        let photos = calls.contains(&PHOTO);
        let video = calls.contains(&START_VIDEO);
        let level = calls.contains(&LEVEL);
        let playback = calls.contains(&PLAYBACK_LEVEL);
        let records = calls != [PLAYBACK_LEVEL];
        let mut source = format!(
            "use {} from \"{PACKAGE_ID}\"\ncomponent App:\n",
            calls.join(", ")
        );
        if photos {
            source.insert_str(
                0,
                &format!("use Viewfinder as camera-preview from \"{PACKAGE_ID}\"\n"),
            );
            source.push_str(
                "  mutation shot as shape string\n  action shutter:\n    send shot = takePhoto()\n",
            );
        }
        if level {
            writeln!(source, "  resource level = {LEVEL}() as shape number").unwrap();
        }
        if playback {
            writeln!(
                source,
                "  resource heard = {PLAYBACK_LEVEL}(id=\"note\") as shape number"
            )
            .unwrap();
        }
        let actions = calls
            .iter()
            .filter(|name| ![LEVEL, PLAYBACK_LEVEL, PHOTO].contains(name));
        for name in actions.clone() {
            writeln!(source, "  action do{name}:\n    {name}()").unwrap();
        }
        source.push_str("  view:\n    column:\n");
        if photos {
            source.push_str("      camera-preview(width=200, height=200)\n      button \"Shutter\" press=shutter\n");
        }
        if level {
            source.push_str("      text `${level}`\n");
        }
        if playback {
            source.push_str("      audio \"assets/note.wav\" id=\"note\"\n      text `${heard}`\n");
        }
        for name in actions {
            writeln!(source, "      button \"{name}\" press=do{name}").unwrap();
        }
        fs::write(&entry, source).unwrap();
        doc["grants"] = if records {
            serde_json::json!(["media.microphone", "media.camera"])
        } else {
            serde_json::json!([])
        };
        fs::write(&manifest, doc.to_string()).unwrap();
        let contract::PortCompiled::Ordinary(plan, map) =
            contract::compile_path_ported_for_target(&entry, "ios").unwrap()
        else {
            panic!("expected a standalone recorder")
        };
        let errors = contract::check_plan_target(&plan, "windows", Some(&map), &entry).unwrap_err();
        assert_eq!(errors.len(), 1);
        for call in [START, START_VIDEO] {
            assert_eq!(
                errors[0].message.contains(call),
                calls.contains(&call),
                "{errors:?}"
            );
        }
        let pkg = ios(&plan, app.path()).unwrap();
        let provider = &pkg.providers[0];
        let links = |name| provider.sources.iter().any(|p| p.ends_with(name));
        assert_eq!(
            [links("PlaybackLevel.swift"), pkg.playback_level],
            [playback; 2]
        );
        assert_eq!(links("PlaybackProvider.swift"), !records);
        assert_eq!(links("Viewfinder.swift"), photos);
        assert_eq!(
            [links("ExactMedia.swift"), pkg.temporary_files],
            [records; 2]
        );
        assert_eq!(pkg.can_reuse_host(), !playback && !pkg.temporary_files);
        if !records {
            assert_eq!(provider.sources.len(), 2, "{:?}", provider.sources);
            assert!(pkg.purposes.is_empty() && !pkg.needs_capture_permission());
        }
        assert_eq!(pkg.purposes.contains_key("NSCameraUsageDescription"), video);
        assert_eq!(
            provider.sources.iter().any(|p| p.ends_with("Movie.swift")),
            video
        );
        assert_eq!(
            provider
                .sources
                .iter()
                .any(|p| p.ends_with("RecordingLevel.swift")),
            level
        );
        assert_eq!(
            provider.bindings.matches("struct RecordingOutput:").count(),
            usize::from(records)
        );
        assert_eq!(provider.bindings.contains(START), calls.contains(&START));
        assert_eq!(provider.bindings.contains(START_VIDEO), video);
        check(&pkg);
        if video {
            let issues = crate::admit_ios_plan(&plan, app.path(), true).unwrap_err();
            assert!(
                issues.iter().any(|issue| {
                    issue.message.contains(START_VIDEO)
                        && issue
                            .guidance
                            .as_deref()
                            .is_some_and(|hint| hint.contains("worlds"))
                }),
                "{issues:?}"
            );
            doc["grants"] = serde_json::json!(["media.microphone"]);
            fs::write(&manifest, doc.to_string()).unwrap();
            assert!(ios(&plan, app.path())
                .err()
                .unwrap()
                .contains("media.camera"));
        }
    }
}

#[test]
fn video_provider_selection() {
    recording_providers(|_| {});
}

fn check_silent_provider(ctx: &Build<'_>) {
    let path = |name: &str| ctx.out.join(name).display().to_string();
    let source = path("Provider.swift");
    let object = path("Provider.o");
    let client = path("Client");
    fs::write(
        &source,
        "import ExactModules\nprint(CallOrigin(rawValue: CommandLine.arguments[0]) as Any)\n",
    )
    .unwrap();
    let swift = |args: &[&str]| {
        let mut command = strings(&["--sdk", ctx.sdk_name, "swiftc", "-target", ctx.triple]);
        command.extend(strings(args));
        crate::run("xcrun", &command).unwrap();
    };
    swift(&[
        "-swift-version",
        "6",
        "-Osize",
        "-whole-module-optimization",
        "-I",
        ctx.out.to_str().unwrap(),
        "-emit-object",
        &source,
        "-o",
        &object,
    ]);
    swift(&[
        "-Xlinker",
        "-dead_strip",
        &object,
        &path("libExactModules.a"),
        "-o",
        &client,
    ]);
    // Some linkers discard unused auto-linked frameworks even without -dead_strip_dylibs.
    let loads = crate::run("otool", &strings(&["-L", &client])).unwrap();
    let options = crate::run("otool", &strings(&["-l", &object])).unwrap();
    assert!(!loads.contains("AVFAudio"), "{loads}");
    assert!(!options.contains("AVFAudio"), "provider requested AVFAudio");
}

#[test]
#[ignore = "requires the iOS Simulator SDK"]
fn compile_video_provider() {
    let sdk = std::process::Command::new("xcrun")
        .args(["--sdk", "iphonesimulator", "--show-sdk-path"])
        .output()
        .unwrap();
    let sdk = String::from_utf8(sdk.stdout).unwrap();
    let cache = tempfile::tempdir().unwrap();
    let linked = std::sync::Once::new();
    let compile = |pkg: &Packages| {
        let out = tempfile::tempdir().unwrap();
        let ctx = Build {
            out: out.path(),
            cache: cache.path(),
            resources: out.path(),
            sdk: sdk.trim(),
            sdk_name: "iphonesimulator",
            triple: "arm64-apple-ios16.0-simulator",
            has_exact_modules: false,
        };
        pkg.attach(&ctx, &mut Vec::new()).unwrap();
        linked.call_once(|| check_silent_provider(&ctx));
        let archive = std::process::Command::new("ar")
            .arg("-t")
            .arg(out.path().join("libExactModules.a"))
            .output()
            .unwrap();
        assert!(archive.status.success());
        let members = String::from_utf8(archive.stdout).unwrap();
        assert!(
            members.lines().any(|m| m.starts_with("ExactAudioHold")),
            "{members}"
        );
        let nm = std::process::Command::new("nm")
            .arg(out.path().join("libExactMedia.a"))
            .output()
            .unwrap();
        assert!(nm.status.success());
        let symbols = String::from_utf8(nm.stdout).unwrap();
        let camera = pkg.purposes.contains_key("NSCameraUsageDescription");
        assert_eq!(symbols.contains("AVCaptureSession"), camera);
        assert_eq!(
            symbols.contains("MovieWriter"),
            camera && pkg.temporary_files
        );
        assert_eq!(symbols.contains("PhotoProvider"), pkg.views);
        let shares_preview = symbols
            .lines()
            .any(|s| s.contains("PhotoProvider") && s.contains("MoviePreview"));
        assert_eq!(shares_preview, pkg.views && symbols.contains("MovieWriter"));
        let records = pkg.temporary_files;
        assert_eq!(symbols.contains("AVAudioRecorder"), records);
        assert_eq!(symbols.contains("playbackLevel"), pkg.playback_level);
    };
    recording_providers(compile);
    let app = root().join("modules/packages/media/tests/still");
    let contract::PortCompiled::Ordinary(plan, _) =
        contract::compile_path_ported_for_target(&app.join("app.contract"), "ios").unwrap()
    else {
        panic!("expected a standalone camera")
    };
    compile(&ios(&plan, &app).unwrap());
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "encodes a voice note and retries it in an installed iOS simulator app"]
fn local_provider_retries_a_recording() -> crate::Result<()> {
    use crate::{
        build,
        simulator::{simctl, Simulator},
    };
    let fixture = root().join("modules/packages/media/tests/ios");
    let product = build::build_simulator_app("recording", &fixture.join("app.contract"))?;
    let mut device = Simulator::fresh_named("w-recording-ios")?;
    let result = (|| -> crate::Result<_> {
        device.install(&product)?;
        simctl(&[
            "privacy",
            &device.id,
            "grant",
            "microphone",
            &product.identifier,
        ])?;
        let pid = device.start(&product, &[])?;
        device.tree(&product, "recording.json", pid)
    })();
    device.delete()?;
    let report = result?;
    assert_eq!(report["status"], "Recognized", "{report}");
    assert_eq!(
        report["codes"],
        serde_json::json!([
            "PermissionDenied",
            "PermissionDenied",
            "PermissionDenied",
            "error"
        ])
    );
    eprintln!(
        "Both reads matched all {} bytes of the finalized recording.",
        report["bytes"]
    );
    Ok(())
}

#[test]
fn still_camera_links_only_the_view_and_shutter() {
    let app = root().join("modules/packages/media/tests/still");
    let entry = app.join("app.contract");
    let contract::PortCompiled::Ordinary(plan, map) =
        contract::compile_path_ported_for_target(&entry, "ios").unwrap()
    else {
        panic!("expected a standalone camera")
    };
    let pkg = ios(&plan, &app).unwrap();
    assert!(pkg.calls && pkg.views && !pkg.temporary_files);
    let bindings = &pkg.providers[0].bindings;
    assert!(bindings.contains("let facingMode:"));
    assert!(!bindings.contains("object-fit") && !bindings.contains("let zoom:"));
    assert_eq!(pkg.providers.len(), 1);
    assert_eq!(pkg.providers[0].sources.len(), 1);
    assert!(pkg.purposes.contains_key("NSCameraUsageDescription"));
    assert!(!pkg.purposes.contains_key("NSMicrophoneUsageDescription"));
    contract::check_plan_target(&plan, "web", Some(&map), &entry).unwrap();
    for target in ["macos", "windows", "linux"] {
        let errors = contract::check_plan_target(&plan, target, Some(&map), &entry).unwrap_err();
        assert!(
            errors.iter().any(|e| e.message.contains("Viewfinder")),
            "{errors:?}"
        );
    }
    let mut stale = plan.clone();
    stale.views[0].extension = stale.views[0].tag;
    assert!(ios(&stale, &app).is_err());
    let mut missing = plan.clone();
    missing.views.clear();
    let errors = contract::check_plan_target(&missing, "ios", Some(&map), &entry).unwrap_err();
    assert!(errors.iter().any(|e| e.message.contains("Viewfinder")));
    assert!(ios(&missing, &app).is_err());
}
