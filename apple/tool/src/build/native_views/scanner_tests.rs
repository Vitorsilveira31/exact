use super::*;
use exact_core_engine::{CoreEngine, HostInputs};
use exact_engine_api::{Acknowledgement, Engine, Event, Metrics, Verdict, Viewport};
use exact_scene::{Snapshot, Text};

fn show(plan: &exact_plan::Plan, width: f32) -> (CoreEngine, Snapshot) {
    struct Fixed;
    impl exact_scene::text::StyledPlatform for Fixed {
        fn measure(&self, _: &exact_scene::text::Measurement<'_>) -> Metrics {
            Metrics::new(8., 16., 12.)
        }
    }
    let host = HostInputs {
        viewport: Viewport {
            width,
            height: 640.,
            font: 16.,
        },
        column: exact_core_plan::StyleColumn::Ios,
        platform: Box::new(Fixed),
    };
    let mut engine = CoreEngine::new(plan, 1, host).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    (engine, scene)
}

fn present(engine: &mut CoreEngine, scene: &mut Snapshot) {
    let frame = engine.take_revision().unwrap().unwrap();
    scene.apply(&frame).unwrap();
    let h = frame.header;
    assert_eq!(
        engine.acknowledge(Acknowledgement::new(h.session, h.revision, h.generation)),
        Verdict::Accepted
    );
}

#[test]
fn scanner_lines_follow_the_upright_photo() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    for (file, content) in local::install::files("scanner").unwrap() {
        let path = app.join("modules/scanner").join(file);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, content).unwrap();
    }
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"dev.exact.reader","name":"Reader"},"packages":["local/scanner"],"link":["local/scanner"]}"#,
    ).unwrap();
    let guide = fs::read_to_string(root().join("modules/AUTHORING.md")).unwrap();
    let (_, page) = guide.split_once("**Choose a line in a photo.**").unwrap();
    let (_, page) = page.split_once("```contract\n").unwrap();
    let entry = app.join("app.contract");
    fs::write(&entry, page.split_once("```").unwrap().0).unwrap();
    let contract::PortCompiled::Ordinary(plan, _) =
        contract::compile_path_ported_for_target(&entry, "ios").unwrap()
    else {
        panic!()
    };
    for width in [320., 700.] {
        let (mut engine, mut scene) = show(&plan, width);
        let scale = width / 800.;
        let node = scene
            .hit(250. * scale, 375. * scale, &|_| (0., 0.))
            .unwrap();
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        present(&mut engine, &mut scene);
        let tables = scene.tables();
        let mark = tables
            .items
            .iter()
            .find(|item| {
                scene
                    .row::<Text>(item.node.node)
                    .is_some_and(|(_, s)| s == "•")
            })
            .unwrap();
        assert!(scene.window_frame(mark.node.node).unwrap().1 > 300. * scale);
    }
    #[cfg(target_os = "macos")]
    {
        compile("ios", &ios(&plan, app).unwrap());
        let provider = app.join("modules/scanner/apple/Provider.swift");
        let source = fs::read_to_string(&provider).unwrap();
        fs::write(
            &provider,
            source.clone() + include_str!("../../../tests/ScannerTest.swift"),
        )
        .unwrap();
        assert!(build_view(app, &packages_for(app, "macos"), None)
            .status()
            .unwrap()
            .success());

        let packages = fs::read_to_string(root().join("modules/PACKAGES.md")).unwrap();
        let (_, recipe) = packages
            .split_once("**Scan a photographed page on macOS or iOS.**")
            .unwrap();
        let block = |lang: &str, nth: usize| {
            let from = recipe.split(&format!("```{lang}\n")).nth(nth).unwrap();
            from.split_once("```").unwrap().0
        };
        let module = app.join("modules/scanner/module.contract");
        let operations = fs::read_to_string(&module).unwrap() + block("contract", 1);
        fs::write(module, operations).unwrap();
        fs::write(provider, source + block("swift", 1)).unwrap();
        fs::write(&entry, block("contract", 2)).unwrap();
        fs::write(app.join("app.json"), block("json", 1)).unwrap();
        for host in ["ios", "macos"] {
            compile(host, &packages_for(app, host));
        }
    }
}

#[cfg(target_os = "macos")]
#[test]
fn scanner_picks_only_the_first_live_line() {
    use exact_engine_api::{CallFailure, CallFailureKind, Reply};

    let app = tempfile::tempdir().unwrap();
    let guide = fs::read_to_string(root().join("modules/AUTHORING.md")).unwrap();
    let (_, example) = guide
        .split_once("**Pick a line from the live camera on iOS.**")
        .unwrap();
    for (lang, file) in [
        ("json", "app.json"),
        ("text", "modules/scanner/module.contract"),
        ("contract", "app.contract"),
        ("swift", "modules/scanner/ios/Provider.swift"),
    ] {
        let path = app.path().join(file);
        let (_, source) = example.split_once(&format!("```{lang}\n")).unwrap();
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, source.split_once("```").unwrap().0).unwrap();
    }
    let contract::PortCompiled::Ordinary(plan, _) =
        contract::compile_path_ported_for_target(&app.path().join("app.contract"), "ios").unwrap()
    else {
        panic!()
    };
    let (mut engine, mut scene) = show(&plan, 320.);
    let node = scene.hit(4., 4., &|_| (0., 0.)).unwrap();
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    present(&mut engine, &mut scene);
    let (call, ..) = engine.take_module_calls(true).pop().unwrap();
    let busy = CallFailure::new(CallFailureKind::Unavailable, "busy");
    assert_eq!(
        engine.deliver(&call.capability, Reply::Called(Err(busy))),
        Verdict::Accepted
    );
    present(&mut engine, &mut scene);
    assert!(scene.tables().items.iter().any(|item| {
        scene
            .row::<Text>(item.node.node)
            .is_some_and(|(_, label)| label == "Could not open the scanner. Try again.")
    }));
    compile("ios", &ios(&plan, app.path()).unwrap());
    let source = fs::read_to_string(app.path().join("modules/scanner/ios/Provider.swift")).unwrap();
    let (_, provider) = source.split_once("import VisionKit\n").unwrap();
    let (_dir, program) =
        build_provider(include_str!("../../../tests/ScanLineTest.swift"), provider);
    for mode in [
        "unsupported",
        "denied",
        "declined",
        "authorized",
        "unavailable",
        "picked",
        "refused",
        "early",
        "cancel",
        "startError",
        "lost",
        "gone",
    ] {
        let result = std::process::Command::new(program.get_program())
            .arg(mode)
            .output()
            .unwrap();
        assert!(result.status.success(), "{mode}: {result:?}");
    }
}
