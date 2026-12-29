use super::*;

fn check_canvas_colours(dir: &Path) {
    let source = |colour: &str| {
        contract::compile(&format!(
            "component App\n  state shade = \"display-p3\"\n  view\n    canvas surface=rectangle(2, \"red\") color-space={colour}\n"
        ))
        .unwrap()
    };
    for (colour, refused) in [("\"display-p3\"", "display-p3"), ("shade", "computed")] {
        let plan = source(colour);
        let result = crate::selection::canvas(&plan, dir, None)
            .unwrap_err()
            .to_string();
        assert!(
            result.contains("Canvas plan node 0")
                && result.contains("color-space")
                && result.contains(refused),
            "{result}"
        );
    }
    crate::selection::canvas(&source(r#""srgb""#), dir, None).unwrap();
}

#[test]
fn resident_preflight_admits_canvas_with_explicit_no_material_and_refuses_active_or_dynamic() {
    let fixture = crate::root().join("apple/tool/tests/canvas/resident");
    let dir = crate::root().join(format!(
        "target/lane/resident-canvas-material-{}",
        std::process::id()
    ));
    let _ = fs::remove_dir_all(&dir);
    fs::create_dir_all(&dir).unwrap();
    let cleanup = || {
        let _ = fs::remove_dir_all(&dir);
    };
    let result = (|| -> Result<()> {
        fs::copy(fixture.join("app.json"), dir.join("app.json")).map_err(|e| e.to_string())?;
        crate::tests::link_directory(fixture.join("data"), dir.join("data"))
            .map_err(|e| e.to_string())?;
        let contract_path = dir.join("app.contract");

        // 1. Baseline Canvas app is admitted.
        fs::write(
            &contract_path,
            r##"component App
  view
    column
      canvas surface=rectangle(36, "#d02020") width=100 height=32
"##,
        )
        .map_err(|e| e.to_string())?;
        Resident::preflight("canvas-base", &dir)?;

        let snapshot = dir.join(".exact/capture");
        copy(&dir, &snapshot)?;
        assert!(!snapshot.join("data").exists());
        let stamp = prebuilt::stamp_with(
            "canvas-base",
            || Err("captured Canvas reached publication".into()),
            &snapshot.join("app.contract"),
            &dir,
            false,
            |_| Ok(()),
            None,
        );
        let message = stamp.err().unwrap().to_string();
        assert!(
            message.contains("captured Canvas reached publication"),
            "{message}"
        );
        assert!(!dir.join("canvas-workers").exists());
        assert!(!snapshot.join(".exact").exists());

        // A build shows the children of a GPU surface only beside a registered drawer.
        let source = include_str!("../../tests/canvas/undrawn.contract");
        let wide = source.replace("shader()", r#"shader() color-space="display-p3""#);
        let shown = crate::selection::canvas(&contract::compile(&wide).unwrap(), &dir, None)?;
        assert_eq!(shown.drawers, ["rectangle"]);
        assert!(shown.has_undrawn);
        check_canvas_colours(&dir);
        let alone = source.replace("rectangle(36, \"#d02020\")", "shader()");
        let refusal = crate::selection::canvas(&contract::compile(&alone).unwrap(), &dir, None);
        let refusal = refusal.unwrap_err().to_string();
        assert!(
            refusal.contains("Canvas surfaces [\"shader\"]"),
            "{refusal}"
        );

        // 2. Explicit `backgroundMaterial="none"` on parent preserves admission.
        fs::write(
            &contract_path,
            r##"component App
  view
    column backgroundMaterial="none"
      canvas surface=rectangle(36, "#d02020") width=100 height=32
"##,
        )
        .map_err(|e| e.to_string())?;
        Resident::preflight("canvas-none", &dir)?;

        // 3. Active `backgroundMaterial="glass"` is still refused.
        fs::write(
            &contract_path,
            r##"component App
  view
    column backgroundMaterial="glass"
      canvas surface=rectangle(36, "#d02020") width=100 height=32
"##,
        )
        .map_err(|e| e.to_string())?;
        let glass_err = Resident::preflight("canvas-glass", &dir)
            .expect_err("Canvas + glass material must be refused")
            .to_string();
        assert!(
            glass_err.contains(
                "plans combining Canvas and native glass/materials are not yet supported on Apple"
            ),
            "{glass_err}"
        );

        // 4. Dynamic state-bound `backgroundMaterial` is still conservatively refused.
        fs::write(
            &contract_path,
            r##"component App
  state on = false
  view
    column backgroundMaterial=(on ? "glass" : "none")
      canvas surface=rectangle(36, "#d02020") width=100 height=32
"##,
        )
        .map_err(|e| e.to_string())?;
        let dynamic_err = Resident::preflight("canvas-dyn", &dir)
            .expect_err("Canvas + dynamic material must be refused")
            .to_string();
        assert!(
            dynamic_err.contains(
                "plans combining Canvas and native glass/materials are not yet supported on Apple"
            ),
            "{dynamic_err}"
        );

        // 5. Standalone build preflight also refuses Canvas + active/dynamic material
        //    and passes Canvas + explicit `backgroundMaterial="none"` past material checks.
        let standalone = |src: &str| -> Result<Product> {
            fs::write(&contract_path, src).map_err(|e| e.to_string())?;
            build_app_from(
                Options {
                    simulator: true,
                    development: false,
                    reference: false,
                },
                "canvas-material-standalone",
                &contract_path,
            )
        };
        let standalone_glass = standalone(
            r##"component App
  view
    column backgroundMaterial="glass"
      canvas surface=rectangle(36, "#d02020") width=100 height=32
"##,
        )
        .expect_err("standalone Canvas + glass material must be refused")
        .to_string();
        assert!(
            standalone_glass.contains(
                "plans combining Canvas and native glass/materials are not yet supported on Apple"
            ),
            "{standalone_glass}"
        );
        let standalone_dyn = standalone(
            r##"component App
  state on = false
  view
    column backgroundMaterial=(on ? "glass" : "none")
      canvas surface=rectangle(36, "#d02020") width=100 height=32
"##,
        )
        .expect_err("standalone Canvas + dynamic material must be refused")
        .to_string();
        assert!(
            standalone_dyn.contains(
                "plans combining Canvas and native glass/materials are not yet supported on Apple"
            ),
            "{standalone_dyn}"
        );
        // Guard against building a real macOS app bundle if this test runs on macOS:
        // adding an unsupported style triggers the style refusal only *after* the Canvas+material
        // refusal check would have pushed its own message.
        let standalone_none = standalone(
            r##"component App
  view
    column backgroundMaterial="none"
      text "Probe" corner-shape="bevel"
      canvas surface=rectangle(36, "#d02020") width=100 height=32
"##,
        )
        .expect_err("probe style refusal stops before linking")
        .to_string();
        assert!(
            standalone_none.contains("corner_shape")
                && !standalone_none.contains("plans combining Canvas and native glass/materials"),
            "standalone Canvas with backgroundMaterial=\"none\" must not trip material refusal: {standalone_none}"
        );
        Ok(())
    })();
    cleanup();
    result.unwrap();
}

#[test]
fn interactive_canvas_apps_name_the_source_no_host_answers() {
    let admit = |declaration: &str, call: &str| {
        let plan = contract::compile(&format!(
            "{declaration}component App:\n  resource word = {call} as shape string\n  view:\n    text word\n"
        ))
        .unwrap();
        check_canvas(&plan).map_err(|error| error.to_string())
    };
    let shelf = "source shelf() -> string:\n  url \"https://example.org/word\"\n";
    let request = admit(shelf, "shelf()").unwrap_err();
    assert!(request.contains("HTTP source `shelf`"), "{request}");
    assert!(!request.contains("example.org"), "{request}");
    assert!(!request.contains("standalone"), "{request}");
    let call = admit("", "shout(\"tea\")").unwrap_err();
    assert!(call.contains("app.ts") && call.contains("Exact checkout"));
    let plain = contract::compile("component App:\n  view:\n    text \"Tea\"\n").unwrap();
    check_canvas(&plain).unwrap();
}

#[test]
fn only_a_live_resident_with_a_grant_can_copy_text() {
    let app = tempfile::tempdir().unwrap();
    let source = "component App:\n  action copy:\n    copyText(\"Diary\")\n  view:\n    button \"Copy\" press=copy\n";
    let entry = app.path().join("app.contract");
    for (grants, granted) in [("[]", false), ("[\"clipboard.write\"]", true)] {
        fs::write(&entry, source).unwrap();
        let manifest = format!(
            "{{\"app\":{{\"id\":\"org.example.copy\",\"name\":\"Copy\"}},\"grants\":{grants}}}"
        );
        fs::write(app.path().join("app.json"), manifest).unwrap();
        let refusal = Resident::preflight("copy", app.path())
            .unwrap_err()
            .to_string();
        let cause = if granted {
            "exact dev ios"
        } else {
            "clipboard.write"
        };
        assert!(
            refusal.contains("copyText") && refusal.contains(cause),
            "{refusal}"
        );
        // Linking the whole app would not repair a missing grant, so the launch stops too.
        let launch = Resident::preflight_interactive("copy", app.path()).map(drop);
        for result in [Resident::check("copy", app.path()), launch] {
            match result {
                Ok(()) => assert!(granted),
                Err(error) => assert!(!granted && error.to_string().contains("clipboard.write")),
            }
        }
        if granted {
            let data = crate::root().join("apple/tool/tests/canvas/resident/data");
            crate::tests::link_directory(data, app.path().join("data")).unwrap();
            let canvas = source.replace(
                "    button",
                "    column:\n      canvas surface=rectangle(2, \"red\")\n      button",
            );
            fs::write(&entry, canvas).unwrap();
            let refusal = Resident::preflight_interactive("copy", app.path())
                .unwrap_err()
                .to_string();
            assert!(
                refusal.contains("Canvas host") && refusal.contains("Remove the Canvas drawer"),
                "{refusal}"
            );
        }
    }
    fs::write(entry, "component App:\n  view:\n    text \"Diary\"\n").unwrap();
    Resident::preflight("copy", app.path()).unwrap();
}

/// The prebuilt hosts keep no secrets, with or without the app's Swift, so a checkout links the
/// whole app.
#[test]
fn a_development_host_cannot_keep_secrets() {
    let app = tempfile::tempdir().unwrap();
    let dir = app.path();
    let write = |name: &str, text: &str| {
        let path = dir.join(name);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    };
    write("app.contract", "component App:\n  resource kept = load() as shape string else empty()\n  view:\n    text kept\n");
    for (file, text) in exact_module_schema::local::install::files("storage").unwrap() {
        write(&format!("modules/storage/{file}"), &text);
    }
    let plain = r#"{"app":{"id":"com.exact.vault","name":"Vault"}}"#;
    let swift = r#"{"app":{"id":"com.exact.vault","name":"Vault"},"packages":["local/storage"],"grants":["storage.files"]}"#;
    let keep = r#"import { read } from "exact:secrets";
export const grants = "secret.keep totp.entries";
"#;
    let load = r#"export async function load(): Promise<string> { return "" }"#;
    let files = r#"import { listFiles } from "local/storage";
export async function load(): Promise<string> { return (await listFiles({cache: false})).join() }"#;
    for (manifest, load) in [(plain, load), (swift, files)] {
        write("app.json", manifest);
        write("app.ts", load);
        // Why the prebuilt hosts do not run the app.
        let reason = || match Resident::preflight_interactive("vault", dir) {
            Ok(preview) => match preview.host {
                InteractiveHost::Standalone(why) => why,
                _ => String::new(),
            },
            Err(why) => why.to_string(),
        };
        assert!(!reason().contains("exact:secrets"), "{manifest}");
        write("app.ts", &format!("{keep}{load}\nvoid read;"));
        let why = reason();
        assert!(
            why.contains("cannot keep secrets for `exact:secrets`"),
            "{manifest}: {why}"
        );
    }
    write("app.ts", &format!("{keep}{load}\nvoid read;"));
    fs::remove_file(dir.join("app.json")).unwrap();
    let nameless = Resident::preflight_interactive("vault", dir).unwrap_err();
    assert!(
        nameless.to_string().contains("\"app\": { \"id\""),
        "{nameless}"
    );
}

/// Both keys declare an app's own drawer. Each needs its own refusal, before the canvas check
/// reports a missing `data/Cargo.toml`.
#[test]
fn a_resident_session_refuses_worlds_and_surfaces_by_name() {
    let source = "component App:\n  view:\n    canvas surface=terminal() width=9 height=9\n";
    for (key, drawer) in [
        ("worlds", "exact-game-greybox"),
        ("surfaces", "meter_view::Meter"),
    ] {
        let app = tempfile::tempdir().unwrap();
        let dir = app.path();
        let json = serde_json::json!({
            "app": {"id": "org.example.drawn", "name": "Drawn"},
            key: {"terminal": drawer},
        });
        fs::write(dir.join("app.contract"), source).unwrap();
        fs::write(dir.join("app.json"), json.to_string()).unwrap();
        let manifest = contract::Manifest::read(dir).unwrap();

        let action = BuildAction::LinkOwn(core_product::Own::Core);
        let recipe = prebuilt::Recipe::new(prebuilt::ResidentKind::Core);
        let admitted = admission::admit(
            &mut core_product::Selected::of(&action),
            &action,
            admission::Request {
                source: &dir.join("app.contract"),
                app_dir: dir,
                manifest: &manifest,
                options: Options::development(true),
                platform: catalogue::names(true).0,
                compile_only: false,
                qualify_origin: false,
                shared_host: false,
                resident: Some(("drawn", dir, &recipe)),
                selected_canvas: None,
                app_worlds: &publication::worlds(&manifest.json).unwrap(),
            },
        );
        let refusals = [
            ("preflight", Resident::preflight("drawn", dir).err()),
            ("build", admitted.err()),
        ];
        for (step, refusal) in refusals {
            let refusal = refusal.unwrap().to_string();
            for part in [
                "`worlds`",
                "`surfaces`",
                "standalone app",
                "build simulator",
            ] {
                assert!(refusal.contains(part), "{step} {key}: {refusal}");
            }
        }
    }
}

#[test]
fn ios_packs_and_resident_admission_use_the_running_hosts_column() {
    use exact_apple_stamp::{host_manifest::HostPackManifest, SdkTarget};
    let running = exact_core_link::apple_window(false, true).style_column;
    assert_eq!(running, Some(exact_core_plan::StyleColumn::Ios));
    assert_eq!(resident_links().style_column, running);
    for sdk in [SdkTarget::Device, SdkTarget::Simulator] {
        let pack = HostPackManifest::default_for(sdk);
        assert_eq!(Some(pack.hosts[0].parse_style_column().unwrap()), running);
    }
}

#[test]
fn only_the_uikit_resident_admits_reorder_lists() {
    let app = crate::root().join("apple/tool/tests/canvas/resident");
    let check = |view, draws| {
        let source = format!(
            r#"component App:
  state last = ""
  action moved(item: string, before: string?):
    last = item
  view:
    {view}
"#
        );
        let (plan, map) =
            contract::compile_path_source_mapped(&app.join("app.contract"), &source).unwrap();
        let mut canvas = crate::selection::CanvasSelection::default();
        if draws {
            canvas.drawers.push("rectangle".into());
        }
        let mut admission = Admission::default();
        inspect(&plan, &map, &app, canvas, &mut admission, false);
        admission.finish()
    };
    let list = r#"list id="items" virtualized=true height=80 reorderdrop=moved:
      for item in ["a", "b"] key=item:
        text item"#;
    check(list, false).unwrap();
    for (view, draws, reason) in [
        (
            list,
            true,
            "Gesture programs, drag handles and reorder lists",
        ),
        (
            r#"view gesture="long-press""#,
            false,
            "Gesture programs and drag handles",
        ),
    ] {
        let error = check(view, draws).unwrap_err().to_string();
        assert!(
            error.contains(&format!("{reason} require a per-app iOS gesture bridge")),
            "{error}"
        );
    }
}

#[test]
fn only_synced_watch_previews_need_the_phone_link() {
    let app = tempfile::tempdir().unwrap();
    let dir = app.path();
    fs::write(
        dir.join("app.contract"),
        "component App:\n  state reps = 8 persist\n  view:\n    text `${reps}`\n",
    )
    .unwrap();
    fs::copy(dir.join("app.contract"), dir.join("watch.contract")).unwrap();
    let mut manifest = serde_json::json!({
        "app":{"id":"dev.exact.workout","name":"Workout"},
        "watch":{"source":"watch.contract","component":"App"}
    });
    let host = |json: &serde_json::Value| {
        fs::write(dir.join("app.json"), json.to_string()).unwrap();
        Resident::preflight_interactive("workout", dir)
            .unwrap()
            .host
    };
    assert!(matches!(host(&manifest), InteractiveHost::Resident));
    manifest["watch"]["sync"] = serde_json::json!({"state":["reps"]});
    if links_whole_apps() {
        assert!(
            matches!(host(&manifest), InteractiveHost::Standalone(reason) if reason.contains("watch.sync"))
        );
    } else {
        assert!(matches!(host(&manifest), InteractiveHost::Resident));
    }
}

#[test]
fn restart_session_selects_a_direct_window_for_virtual_lists() {
    let app = tempfile::tempdir().unwrap();
    let source = r#"routes nav:
  home "/"
  login "/login"
component App:
  action leave:
    restartSession(path("login"))
  view:
    list virtualized=true height=144 estimated-item-height=48:
      for i in range(20) key=i:
        row height=48:
          button "Leave" press=leave
"#;
    for restart in [false, true] {
        let source = if restart {
            source.to_string()
        } else {
            source.replace(
                "restartSession(path(\"login\"))",
                "nav = push(nav, \"/login\")",
            )
        };
        let plan = contract::compile(&source).unwrap();
        let commands = sharing::select(&plan, false, false, false).unwrap();
        let hooks = swift_hooks::SwiftHooks {
            row_recycle: crate::selection::reports(&plan),
            text_styles: true,
            ..Default::default()
        };
        let worker = hooks.worker_engine_enabled(app.path(), true, false, false)
            && !commands.requires_direct_session();
        assert_eq!(worker, !restart, "{source}");
        let mut links = String::new();
        sharing::emit(None, commands, &mut vec![], &mut String::new(), &mut links);
        assert_eq!(links.contains("sessions[index] = session"), restart);
    }
}

#[test]
fn restart_session_stays_out_of_the_resident_host() {
    let app = tempfile::tempdir().unwrap();
    fs::write(
        app.path().join("app.json"),
        r#"{"app":{"id":"org.example.restart","name":"Restart"}}"#,
    )
    .unwrap();
    fs::write(
        app.path().join("app.contract"),
        r#"routes nav:
  login "/"
component App:
  action leave:
    restartSession(path("login"))
  view:
    button "Leave" press=leave
"#,
    )
    .unwrap();
    let refusal = Resident::preflight("restart", app.path())
        .unwrap_err()
        .to_string();
    assert!(
        refusal.contains("restartSession")
            && refusal.contains("iOS")
            && refusal.contains("listener"),
        "{refusal}"
    );
    let flags = prebuilt::Recipe::new(ResidentKind::Core).rust_flags(true, None);
    assert!(!flags.contains("exact_restart_session"), "{refusal}");
}
