use super::*;
use exact_module_schema::local::{media, scanner, MAPS, NOTIFICATIONS};

/// Compiles an app for iOS. `leaf` is one line of its view and may press `go`.
fn compiled(
    app: &Path,
    package: &str,
    canvas: bool,
    (names, state, go, leaf): (&str, &str, &str, &str),
) -> exact_plan::Plan {
    let uses = if names.is_empty() {
        String::new()
    } else {
        format!("use {names} from \"{package}\"")
    };
    let mut source = format!(
        "{uses}\ncomponent App:\n  state done = false\n{state}  action go:\n    {go}\n  view:\n    column:\n      {leaf}\n"
    );
    if canvas {
        source.push_str("      canvas surface=rectangle(2) width=9 height=9\n");
    }
    let entry = app.join("app.contract");
    fs::write(&entry, source).unwrap();
    match contract::compile_path_ported_for_target(&entry, "ios").unwrap() {
        contract::PortCompiled::Ordinary(plan, _) => plan,
        _ => panic!("expected an ordinary app"),
    }
}

#[test]
fn surfaces_and_worlds_link_the_same_providers_as_a_plain_app() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    fs::create_dir_all(app.join("modules/ping/ios")).unwrap();
    fs::write(app.join("modules/ping/ios/Ping.swift"), "").unwrap();
    let interface = "module:\n  async read() -> string\n";
    fs::write(app.join("modules/ping/module.contract"), interface).unwrap();
    let button = r#"button "Go" press=go"#;
    let send = "  mutation reply as shape string\n";
    let set = "done = true";
    let push = "  mutation reply as shape PushSubscription\n";
    let level = "  resource level = audioLevel() as shape number\n";
    let map = r#"map center=MapCenter(latitude=1, longitude=2) zoom=12 width=9 height=9"#;
    let scanner = r#"barcode-scanner active=done formats=["qr_code"] width=9 height=9"#;
    for (package, call, app_text) in [
        (
            "local/ping",
            "`read`",
            ("read", send, "send reply = read()", button),
        ),
        (
            media::PACKAGE_ID,
            "`startAudioRecording`",
            ("startAudioRecording", "", "startAudioRecording()", button),
        ),
        (
            media::PACKAGE_ID,
            "`audioLevel`",
            ("audioLevel", level, set, "text `${level}`"),
        ),
        (
            NOTIFICATIONS,
            "`scheduleLocal`",
            (
                "scheduleLocal",
                "",
                "scheduleLocal(id=\"a\", title=\"Read\")",
                button,
            ),
        ),
        (
            NOTIFICATIONS,
            "`subscribePush`",
            (
                "subscribePush, PushSubscription",
                push,
                "send reply = subscribePush()",
                button,
            ),
        ),
        (
            NOTIFICATIONS,
            "`setAppBadge`",
            ("setAppBadge", "", "setAppBadge(count=2)", button),
        ),
        (MAPS, "the `map` view", ("Map, MapCenter", "", set, map)),
        (
            scanner::PACKAGE_ID,
            "the `barcode-scanner` view",
            ("barcode-scanner", "", set, scanner),
        ),
        ("", "", ("", "", set, button)),
    ] {
        let mut manifest = serde_json::json!({
            "app": {"id": "org.example.beside", "name": "Beside"},
            "packages": [package],
            "grants": ["media.microphone", "media.camera", "notifications.deliver", "notifications.push"],
            "apple": {"permissions": {"NSMicrophoneUsageDescription": "Notes", "NSCameraUsageDescription": "Scan"}},
        });
        if package.is_empty() {
            manifest["packages"] = serde_json::json!([]);
        }
        fs::write(app.join("app.json"), manifest.to_string()).unwrap();
        let plain = compiled(app, package, false, app_text);
        let build = |plan: &exact_plan::Plan, manifest: &serde_json::Value, world, data| {
            let mut own = Selected::of(&BuildAction::LinkOwn(Own::Core));
            own.set_worlds(world);
            own.select_plan_providers(plan, manifest, app, (data, false, false))?;
            let archive = own.ios_plan(false, ("core", "aarch64-apple-ios", "session"), false);
            assert_eq!(archive.worlds, world);
            Ok::<_, Failure>((
                archive.app_modules,
                archive.app_module_views,
                own.packages.receipt,
            ))
        };
        crate::admit_ios_plan(&plain, app, false).unwrap();
        let providers = build(&plain, &manifest, false, false).unwrap();
        assert_eq!(providers.0 || providers.1, !package.is_empty());
        let plan = compiled(app, package, true, app_text);
        for (drawing, value) in [
            ("surfaces", "meter_view::Meter"),
            ("worlds", "exact-game-vector-swarm"),
            ("data", ""),
        ] {
            let mut drawn = manifest.clone();
            let crate_file = app.join("data/Cargo.toml");
            let data = drawing == "data";
            if data {
                fs::create_dir_all(app.join("data")).unwrap();
                fs::write(&crate_file, "").unwrap();
            } else {
                drawn[drawing] = serde_json::json!({"rectangle": value});
            }
            fs::write(app.join("app.json"), drawn.to_string()).unwrap();
            let check = crate::admit_ios_plan(&plan, app, false);
            let selected = build(&plan, &drawn, !data, data);
            let case = format!("{package} {call} {drawing}");
            assert_eq!(
                check.is_ok(),
                selected.is_ok(),
                "{case}: {check:?} {selected:?}"
            );
            if !data {
                assert!(check.is_ok(), "{case}: {check:?}");
                assert_eq!(selected.unwrap(), providers, "{case}");
                if package == "local/ping" || package.is_empty() {
                    check_swift_link(app, drawing, !package.is_empty());
                }
                continue;
            }
            assert_eq!(check.is_ok(), package.is_empty(), "{case}: {check:?}");
            if let Err(refusals) = check {
                let [refusal] = &refusals[..] else {
                    panic!("{case}: {refusals:?}");
                };
                let what = format!("{call} from `{package}`");
                assert!(refusal.message.contains(&what), "{case}: {refusal:?}");
                assert_eq!(
                    refusal.guidance,
                    Some(format!(
                        "Remove {call} or each `canvas` that `data/` draws."
                    ))
                );
                assert_eq!(refusal.sites().count(), 1, "{case}: {refusal:?}");
            }
            fs::remove_file(crate_file).unwrap();
        }
    }
}

fn check_swift_link(app: &Path, drawing: &str, provider: bool) {
    for options in [Options::development(true), Options::release(true)] {
        let build = super::super::prebuilt_reader_tests::Linked::of(
            BuildAction::LinkOwn(Own::Core),
            options,
            &app.join("app.contract"),
            &Default::default(),
        )
        .unwrap();
        let links = fs::read_to_string(build.out.path().join("Links.swift")).unwrap();
        assert!(links.contains("WorldView.self"));
        assert_eq!(links.contains("SurfaceView.self"), drawing == "surfaces");
        assert_eq!(links.contains("pumpAppModules()"), provider);
    }
}
