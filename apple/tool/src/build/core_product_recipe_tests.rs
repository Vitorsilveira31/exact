use super::*;

#[path = "list_recipe_tests.rs"]
mod lists;

#[test]
fn open_find_admission_matches_the_archive() {
    let dir = tempfile::tempdir().unwrap();
    for frame in [
        "",
        r#"      iframe "data:text/html,Hello" id="chapter" sandbox="" height=300"#,
    ] {
        let source = format!(
            r#"component App:
  state target = "chapter"
  action search:
    openFind(target)
  view:
    column:
      button "Find" press=search
{frame}
"#
        );
        let plan = contract::compile(&source).unwrap();
        let mut selected = Selected::of(&BuildAction::Link);
        selected
            .configure_plan_providers(&plan, &serde_json::Value::Null, (false, false, false))
            .unwrap();
        let admitted = crate::admit_ios_plan(&plan, dir.path(), false).is_ok();
        let archive =
            selected.ios_plan(false, ("rust-native", "aarch64-apple-ios", "shown"), false);
        let args = core_archive_recipe("out", &archive, Some("links.rs")).unwrap();
        let linked = args
            .iter()
            .any(|arg| arg.contains("exact_document_commands"));
        assert_eq!(linked, !frame.is_empty());
        assert_eq!(admitted, linked);
    }
}

#[test]
fn stock_materials_link_for_loaded_plans_not_per_app_hello() {
    let app = root().join("apps/hello");
    let plan = contract::compile_path(&app.join("app.contract")).unwrap();
    for (action, resident, linked) in [
        (BuildAction::LinkOwn(Own::Core), false, false),
        (BuildAction::LinkOwn(Own::DynamicCore), false, true),
        (BuildAction::ModuleHost(&app, false), false, true),
        (BuildAction::LinkOwn(Own::Core), true, true),
    ] {
        let own = Selected::of(&action);
        let mut sources = vec![];
        let hooks = swift_link::select_opt_in_hosts(
            &plan,
            &app,
            false,
            resident,
            own.is_dynamic_core(),
            &mut sources,
            &own,
        )
        .unwrap();
        assert_eq!(hooks.file_drops, linked);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("motion/FileDrop.swift")),
            linked
        );
        assert_eq!(hooks.material, linked);
        assert_eq!(hooks.progressive_blur, linked);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("glass/GlassHost.swift")),
            linked
        );
    }
}

#[allow(clippy::too_many_arguments)]
pub(super) fn recipe(
    directory: &str,
    target: &str,
    development: bool,
    catalogue: &str,
    piece: &str,
    images: bool,
    tier2: bool,
    links: Option<&str>,
) -> Vec<String> {
    recipe_with_options(
        directory,
        target,
        development,
        catalogue,
        piece,
        images,
        false,
        tier2,
        false,
        false,
        false,
        links,
    )
}

#[allow(clippy::too_many_arguments)]
pub(super) fn recipe_with_options(
    directory: &str,
    target: &str,
    development: bool,
    catalogue: &str,
    piece: &str,
    images: bool,
    worlds: bool,
    tier2: bool,
    gestures: bool,
    ibex_carrier: bool,
    tier2_stress_lab: bool,
    links: Option<&str>,
) -> Vec<String> {
    let mut selected = Selected::of(&BuildAction::LinkOwn(if tier2 {
        Own::Tier2
    } else {
        Own::Core
    }));
    selected.config.images = images;
    selected.config.worlds = worlds;
    selected.config.gestures = gestures;
    selected.config.ibex_carrier = ibex_carrier;
    selected.stress_lab = tier2_stress_lab;
    let plan = selected.ios_plan(development, (catalogue, target, piece), false);
    core_archive_recipe(directory, &plan, links).unwrap()
}

#[test]
fn every_actor_source_reaches_the_worker() {
    let mut selected = Selected::of(&BuildAction::Link);
    let recipe = |selected: &Selected| {
        let plan = selected.ios_plan(true, ("rust-native", "aarch64-apple-ios", "session"), false);
        core_archive_recipe("out", &plan, Some("links.rs")).unwrap()
    };
    assert!(!recipe(&selected)
        .iter()
        .any(|arg| arg.contains("DATA_ACTOR")));
    selected.config.data_actor = vec!["save".into(), "read".into()];
    let args = recipe(&selected);
    let names = args
        .iter()
        .find_map(|arg| arg.strip_prefix("env.EXACT_DATA_ACTOR.value="));
    assert_eq!(names, Some(r#""save\nread""#));
    let socket = |args: &[String]| args.iter().any(|arg| arg.contains("exact_app_socket"));
    assert!(!socket(&args));
    let module = exact_js_ibex_compile::compile_module("app.ts", "export function read() {}");
    let module = module
        .unwrap()
        .with_fetch_grants(&["net.websocket wss://a.example.test".into()]);
    // The host of an app without `dataActor` has no worker to give the transport to.
    assert!(!app_socket(Some(&module.bytes), &[]));
    selected.config.app_socket = app_socket(Some(&module.bytes), &selected.config.data_actor);
    assert!(socket(&recipe(&selected)));
}

#[test]
fn seeded_intersection_follows_the_uikit_plan() {
    let source = r#"component App:
  state last = -1
  action seen(i: number, e: IntersectionObserverEntry):
    if e.isIntersecting:
      last = i
  action sized(width: number, height: number):
    last = width
  action clipped(truncated: bool):
    last = truncated ? 1 : 0
  view:
    scroll height=200:
      for i in range(40) key=i:
        text `Row ${i}` height=44 intersect=seen(i)
"#;
    let dir = tempfile::tempdir().unwrap();
    for (binding, listens) in [
        (" intersect=seen(i)", true),
        (" resize=sized", true),
        (" truncationchange=clipped", true),
        ("", false),
    ] {
        let plan = contract::compile(&source.replace(" intersect=seen(i)", binding)).unwrap();
        let [selected, collection] = [false, true].map(|origin| {
            crate::admit::admit_ios_plan(&plan, dir.path(), origin).unwrap();
            let mut selected = Selected::of(&BuildAction::Link);
            selected
                .configure_plan_providers(&plan, &serde_json::Value::Null, (false, false, origin))
                .unwrap();
            assert_eq!(selected.config.geometry_observers, listens);
            selected
        });
        // An app with a collection keeps the archive of its collection.
        assert_eq!([selected.is_core(), collection.is_core()], [listens, false]);
        // Scrolling moves an element without a change of its size.
        assert_eq!(
            crate::selection::reports(&plan),
            binding.contains("intersect")
        );
        let inputs = CapturedInputs::for_plan(&plan, false, true, false, false).unwrap();
        assert_eq!(inputs.shown, listens);
        let mut swift = String::new();
        selected.link_intersections(&mut swift, false);
        assert_eq!(swift.contains("final class GeometryObservers"), listens);
        assert_eq!(swift.contains("EXACT_GEOMETRY_INTERSECT"), listens);
        let mut header = String::new();
        inputs.emit(
            &mut header,
            &mut swift,
            LinkSelection {
                worker: true,
                native: selected.native_inputs(true, true),
                ..Default::default()
            },
        );
        assert_eq!(header.contains("bool exact_worker_native("), listens);
        assert_eq!(
            swift.contains("let exact_session_native = exact_worker_native"),
            listens
        );
        let archive =
            selected.ios_plan(false, ("rust-native", "aarch64-apple-ios", "shown"), false);
        let args = core_archive_recipe("out", &archive, Some("links.rs")).unwrap();
        assert_eq!(
            args.iter()
                .any(|arg| arg.contains("exact_geometry_observers")),
            listens
        );
        let mut shared = Selected::of(&BuildAction::LinkOwn(Own::DynamicCore));
        assert_eq!(
            shared
                .configure_plan_providers(&plan, &serde_json::Value::Null, (false, false, false))
                .is_err(),
            listens
        );
    }
}

#[test]
fn shared_canvas_and_game_hosts_refuse_intersect_at_check_and_build() {
    for canvas in [false, true] {
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path();
        let element = if canvas {
            fs::create_dir(root.join("data")).unwrap();
            fs::write(root.join("data/Cargo.toml"), "").unwrap();
            "canvas"
        } else {
            fs::write(root.join("app.json"), r#"{"app":{"id":"dev.exact.rows","name":"Rows"},"worlds":{"world":"exact-game-vector-swarm"}}"#).unwrap();
            "column"
        };
        let plan = contract::compile(&format!(
            "component App:\n  state inside = false\n  action see(e: IntersectionObserverEntry):\n    inside = e.isIntersecting\n  view:\n    {element} intersect=see\n"
        )).unwrap();
        let errors = crate::admit::admit_ios_plan(&plan, root, false).unwrap_err();
        let message = errors
            .iter()
            .find(|e| e.key.as_deref() == Some("handlers.event.intersect"))
            .unwrap();
        assert!(message.message.contains("standalone UIKit"));
        let mut selected = Selected::of(&BuildAction::Link);
        selected.set_worlds(!canvas);
        let failure = selected
            .configure_plan_providers(&plan, &serde_json::Value::Null, (canvas, false, false))
            .unwrap_err();
        assert!(failure.to_string().contains(&message.message), "{failure}");
    }
}

#[test]
fn intersection_hooks_connect_to_the_displayed_revision_and_clip() {
    let take = include_str!("../../../swift/ApplierTake.swift");
    let host = include_str!("../../../swift/Applier.swift");
    let reports = include_str!("../../../swift/Reports.swift");
    let link = include_str!("swift_link.rs");
    let product = include_str!("swift_link/product.rs");
    let broken: Vec<_> = [
        (take, "pendingIntersections(self, revision)"),
        (take, "intersections.apply(self, accepted)"),
        (take, "intersections.apply(self, false)"),
        (host, "moveIntersections(self, nil)"),
        (host, "closeIntersections(self)"),
        (reports, "moveIntersections(self, id)"),
        (link, "-DEXACT_GEOMETRY_OBSERVERS"),
        (product, r#"=> ["GeometryObservers"]"#),
    ]
    .into_iter()
    .filter_map(|(source, call)| (source.matches(call).count() != 1).then_some(call))
    .collect();
    assert!(
        broken.is_empty(),
        "missing or repeated UIKit hooks {broken:?}"
    );
}

#[test]
fn described_controls_select_the_hint_publisher() {
    for (element, enabled) in [
        (r#"button "Share" title="Send""#, false),
        (r#"button "Share" aria-description="Send""#, true),
        (
            r#"input aria-label="Name" aria-description="Full name""#,
            true,
        ),
        (
            r#"text "Guide" href="/guide" aria-description="Opens guide""#,
            true,
        ),
        (
            r#"image "symbol:star" alt="Star" aria-description="Favorite""#,
            true,
        ),
        (
            r#"column role="img" aria-label="Chart" aria-description="Trend""#,
            true,
        ),
        (
            r#"column role="link" aria-label="Details" aria-description="Opens guide""#,
            true,
        ),
        (
            r#"input type="checkbox" switch aria-label="Daily reminder" aria-description="Uses the default time""#,
            true,
        ),
    ] {
        let plan = contract::compile(&format!("component App:\n  view:\n    {element}\n")).unwrap();
        let mut own = Selected::of(&BuildAction::LinkOwn(Own::Core));
        own.select_app_providers(&plan, &serde_json::json!({}), true)
            .unwrap();
        for catalogue in ["rust", "rust-native", "rust-admission"] {
            let archive = own.ios_plan(false, (catalogue, "aarch64-apple-ios", "inputs"), true);
            let args = core_archive_recipe("out", &archive, Some("links.rs")).unwrap();
            assert_eq!(
                args.iter().any(|arg| arg.contains("exact_advisory")),
                enabled,
                "{element} in {catalogue}"
            );
        }
    }
}

#[test]
fn uikit_release_links_stacking_only_when_the_plan_needs_paint_order() {
    let badge = r#"      column height=40:
        text "Badge" position="absolute" top=0 left=0
"#;
    for (children, stacking) in [
        (badge.to_owned(), false),
        (format!("      box height=80\n{badge}"), true),
        ("      box height=80\n      box order=1\n".to_owned(), true),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  view:
    column position="relative":
{children}"#
        ))
        .unwrap();
        let selected = registered_product(&plan, Own::Core, false, false);
        for target in ["aarch64-apple-ios", "aarch64-apple-ios-sim"] {
            let archive = selected.ios_plan(false, ("rust", target, "session"), false);
            let args = core_archive_recipe("out", &archive, Some("links.rs")).unwrap();
            assert_eq!(
                args.iter().any(|arg| arg.contains(NO_STD)),
                !stacking,
                "{target}"
            );
        }
        // UIKit reads the ranks in the appearance sources.
        assert!(!children.contains("order") || crate::selection::appearance(&plan));
    }
}

#[test]
fn slider_options_link_only_where_used_or_on_reload() {
    let dir = tempfile::tempdir().unwrap();
    let slider =
        |description| format!(r#"input type="range" value=50 aria-label="Volume" {description}"#);
    let group = r#"box role="group" tabindex=0 keydown=adjust aria-label="N" aria-valuenow=n"#;
    for (body, text, neutral, thumbless) in [
        (slider(""), false, false, false),
        (slider(r#"aria-valuetext="Half""#), true, false, false),
        (slider("-exact-enabled-max=75"), false, false, false),
        (slider("-exact-neutral-value=50"), false, true, false),
        (group.to_owned(), false, false, false),
        (group.replace("group", "spinbutton"), true, false, false),
        (
            slider(r#"appearance="-exact-thumbless""#),
            false,
            false,
            true,
        ),
    ] {
        let app = contract::compile(&format!(
            r#"component App:
  state n = 1
  action adjust(key: string):
    n = key == "ArrowUp" ? n + 1 : n - 1
  view:
    column:
      {body}
      box aria-valuetext="Other"
"#
        ))
        .unwrap();
        for reload in [false, true] {
            let mut own = Selected::of(&BuildAction::LinkOwn(Own::Core));
            let hooks = swift_link::select_opt_in_hosts(
                &app,
                dir.path(),
                false,
                reload,
                false,
                &mut Vec::new(),
                &own,
            )
            .unwrap();
            let mut swift = String::new();
            hooks.emit(&mut swift);
            own.config.slider_text = hooks.slider_text;
            own.config.slider_neutral = hooks.slider_neutral;
            own.config.uikit.slider_thumbless = hooks.slider_thumbless;
            own.config.slider_limits = hooks.slider_limits;
            let mut header = String::new();
            if hooks.slider {
                crate::build::emit_slider_limits(
                    hooks.slider_limits,
                    false,
                    &mut header,
                    &mut swift,
                );
            }
            let plan = own.ios_plan(false, ("rust-native", "aarch64-apple-ios", "session"), true);
            let args = core_archive_recipe("out", &plan, Some("links.rs")).unwrap();
            // Only a slider has Swift code that asks. An own spinbutton needs the engine's part.
            let asks = reload || body.starts_with("input");
            for (name, cfg, written) in [
                ("Text", "exact_slider_text", text),
                ("Neutral", "exact_slider_neutral", neutral),
                ("Thumbless", "exact_slider_thumbless", thumbless),
                (
                    "Limits",
                    "exact_slider_limits",
                    body.contains("-exact-enabled-"),
                ),
            ] {
                let expected = reload || written;
                let hook = format!("linksSlider{name}() -> Bool {{ {expected} }}");
                if name == "Limits" {
                    assert_eq!(swift.contains("func sliderLimits("), asks, "{body}");
                    for code in [&header, &swift] {
                        assert_eq!(
                            code.contains("exact_snapshot_slider_limits"),
                            expected,
                            "{body}"
                        );
                    }
                } else {
                    assert_eq!(swift.contains(&hook), asks, "{body}");
                }
                assert_eq!(args.iter().any(|a| a.contains(cfg)), expected, "{body}");
            }
        }
    }
}

#[test]
fn the_page_of_a_select_links_only_where_used_or_on_reload() {
    let dir = tempfile::tempdir().unwrap();
    let entry = dir.path().join("app.contract");
    let asking = include_str!("../../tests/navigation/pushed_select.contract");
    for (source, asks, wheel) in [
        (asking.to_owned(), true, false),
        (
            include_str!("../../tests/select/wheel.contract").to_owned(),
            false,
            true,
        ),
        (
            asking.replace(r#" navigationPresentation="push""#, ""),
            false,
            false,
        ),
    ] {
        let mut session = contract::CompileSession::new();
        session.set_contract_overlay(&entry, source.as_str());
        let checked = session.check_target(&entry, Some("ios"), &mut Default::default());
        let Ok(contract::PortCompiled::Ordinary(app, _)) = checked else {
            panic!("the app compiles for iOS")
        };
        for reload in [false, true] {
            let mut own = Selected::of(&BuildAction::LinkOwn(Own::Core));
            let mut sources = Vec::new();
            let hooks = swift_link::select_opt_in_hosts(
                &app,
                dir.path(),
                false,
                reload,
                false,
                &mut sources,
                &own,
            )
            .unwrap();
            own.config.select_controls(&hooks);
            let plan = own.ios_plan(false, ("rust-native", "aarch64-apple-ios", "session"), true);
            let args = core_archive_recipe("out", &plan, Some("links.rs")).unwrap();
            assert_eq!(
                sources.iter().any(|s| s.ends_with("WheelSelect.swift")),
                wheel || reload
            );
            assert_eq!(
                args.iter().any(|a| a.contains("exact_select_wheel")),
                wheel || reload
            );
            let expected = asks || reload;
            assert_eq!(
                sources
                    .iter()
                    .any(|s| s.ends_with("NavigationPicker.swift")),
                expected
            );
            assert_eq!(
                args.iter().any(|a| a.contains("exact_select_push")),
                expected
            );
        }
    }
}

#[test]
fn the_titles_a_button_names_select_their_layout_and_are_captured_with_its_own() {
    for (attributes, words) in [
        ("", ["Hide"].as_slice()),
        ("-exact-sizing-titles=[]", &["Hide"]),
        (
            r#"-exact-sizing-titles=["Reveal character\u00a0", `Hide`]"#,
            &["Hide", "Reveal", "character"],
        ),
    ] {
        let app = contract::compile(&format!(
            "component App:\n  view:\n    button \"Hide\" -exact-control-size=\"small\" {attributes}\n"
        ))
        .unwrap();
        let captured = words.iter().map(|&word| word.to_owned()).collect();
        assert_eq!(
            button_metrics::content(&app).titles,
            [((1, 2), captured)].into()
        );
        let mut own = Selected::of(&BuildAction::LinkOwn(Own::Core));
        own.config.sizing_titles = exact_core_plan::sizing_titles(&app);
        let plan = own.ios_plan(false, ("rust-native", "aarch64-apple-ios", "session"), true);
        let args = core_archive_recipe("out", &plan, Some("links.rs")).unwrap();
        assert_eq!(
            args.iter().any(|a| a.contains("exact_sizing_titles")),
            words.len() > 1
        );
    }
}

#[test]
fn a_sized_glass_button_needs_ios_26_whatever_titles_it_names() {
    let dir = tempfile::tempdir().unwrap();
    let error = |title: &str, attributes: &str| {
        let source = format!(
            r#"component App:
  state count = 0
  state labels = ["Go"]
  action rename:
    count = count + 1
    labels = ["Stop"]
  view:
    button {title} press=rename {attributes} -exact-control-size="regular"
"#
        );
        let manifest = contract::Manifest::read(dir.path()).unwrap();
        button_metrics::target_error(&contract::compile(&source).unwrap(), &manifest)
    };
    let glass = r#"buttonStyle="glass""#;
    for titles in [
        "",
        r#"-exact-sizing-titles=["Stop"]"#,
        "-exact-sizing-titles=labels",
    ] {
        assert!(
            error("\"Go\"", &format!("{glass} {titles}")).is_some(),
            "{titles}"
        );
        assert!(error("\"Go\"", titles).is_none(), "{titles}");
        // A button with a computed title is never captured.
        assert!(
            error("`Go ${count}`", &format!("{glass} {titles}")).is_none(),
            "{titles}"
        );
    }
}

#[test]
fn file_picker_links_only_its_own_listeners_or_reload() {
    let dir = tempfile::tempdir().unwrap();
    for listener in [
        "",
        "cancel=reset",
        "error=failed",
        "cancel=reset error=failed",
    ] {
        let app = contract::compile(&format!(
            r#"component App:
  state count = 0
  action reset:
    count = 0
  action failed(message: string):
    count = 1
  view:
    column:
      image "https://example.com/icon.png" error=failed
      input type="file" aria-label="Upload" {listener}
      dialog id="draft" aria-label="Draft" cancel=reset:
        text "Draft"
"#
        ))
        .unwrap();
        for reload in [false, true] {
            let mut own = Selected::of(&BuildAction::LinkOwn(Own::Core));
            let hooks = swift_link::select_opt_in_hosts(
                &app,
                dir.path(),
                false,
                reload,
                false,
                &mut Vec::new(),
                &own,
            )
            .unwrap();
            assert!(hooks.file_picker);
            let mut swift = String::new();
            hooks.emit(&mut swift);
            own.config.select_controls(&hooks);
            let plan = own.ios_plan(false, ("rust-native", "aarch64-apple-ios", "session"), true);
            let args = core_archive_recipe("out", &plan, Some("links.rs")).unwrap();
            for event in ["Cancel", "Error"] {
                let name = event.to_lowercase();
                let expected = reload || listener.contains(&name);
                assert!(swift.contains(&format!("linksFile{event}() -> Bool {{ {expected} }}")));
                assert_eq!(
                    args.iter()
                        .any(|a| a.contains(&format!("exact_file_{name}"))),
                    expected
                );
            }
        }
    }
}

#[test]
fn a_line_gap_links_only_for_an_app_with_its_own_fonts_or_reload() {
    let dir = tempfile::tempdir().unwrap();
    // No text can use a bundled font that the plan does not name.
    let fonts = dir.path().join("assets/fonts");
    std::fs::create_dir_all(&fonts).unwrap();
    std::fs::write(fonts.join("Unnamed.ttf"), "").unwrap();
    for (style, named) in [
        (r#"font-style="italic""#, false),
        (r#"font-family="ui-serif""#, false),
        (r#"font-family="Georgia, serif""#, true),
    ] {
        let source = format!("component App:\n  view:\n    text \"Title\" {style}\n");
        let app = contract::compile(&source).unwrap();
        for reload in [false, true] {
            let mut sources = Vec::new();
            let mut hooks = swift_link::select_opt_in_hosts(
                &app,
                dir.path(),
                false,
                reload,
                false,
                &mut sources,
                &Selected::of(&BuildAction::Link),
            )
            .unwrap();
            let links = |name: &str| sources.iter().any(|s| s.ends_with(name));
            assert!(links("fonts/FontsHost.swift"));
            for rule in ["fonts/NormalBox.swift", "fonts/NormalLine.swift"] {
                assert_eq!(links(rule), reload || named, "{style}");
            }
            (hooks.worker_engine, hooks.typography) = (true, true);
            let mut swift = String::new();
            hooks.emit(&mut swift);
            let worker = swift.contains("func workerNormalLine");
            assert_eq!(worker, reload || named, "{style}");
        }
    }
}

#[test]
fn only_a_computed_delay_selects_the_delay_reader() {
    for simulator in [false, true] {
        assert!(archive_recipes(simulator)
            .iter()
            .all(|args| args.iter().any(|s| s.contains("exact_literal_timers"))));
    }
    for (timer, computed) in [
        ("after(250, stop)", false),
        ("after(ms, stop)", true),
        ("every(ms, stop)", true),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state ms = 250
  action stop:
    ms = 0
  task retry when ms > 0:
    {timer}
  view:
    text "Retry"
"#
        ))
        .unwrap();
        let mut selected = Selected::of(&BuildAction::Link);
        selected
            .select_app_providers(&plan, &serde_json::Value::Null, true)
            .unwrap();
        assert_eq!(selected.is_core(), computed);
        let product = selected.ios_plan(false, ("rust", "aarch64-apple-ios", "inputs"), false);
        let args = core_archive_recipe("out", &product, Some("links.rs")).unwrap();
        assert_eq!(
            args.iter().any(|s| s.contains("exact_literal_timers")),
            !computed
        );
    }
}

#[test]
fn only_a_fixed_literal_uses_the_text_session() {
    use exact_plan::input::TEXT_ROOT_TABLES;
    use exact_plan::{table_id, Plan, PlanError};
    let literal = contract::compile("component App:\n  view:\n    text \"Other text\"\n").unwrap();
    assert!(Plan::decode_admitted::<TEXT_ROOT_TABLES>(&literal.encode()).is_ok());
    let mut extra = literal.clone();
    extra.add_hatch("badge", Plan::hatch_platform_bit("web"));
    assert!(matches!(
        Plan::decode_admitted::<TEXT_ROOT_TABLES>(&extra.encode()),
        Err(PlanError::UnadmittedTable {
            id: table_id::HATCHES,
            ..
        })
    ));
    let boxes = contract::compile("component App:\n  view:\n    box:\n      text \"Other text\"\n")
        .unwrap();
    for (plan, development, updates, expected) in [
        (&literal, false, false, "session"),
        (&extra, false, false, "transport"),
        (&literal, true, false, "transport"),
        (&literal, false, true, "transport"),
        (&boxes, false, false, "transport"),
    ] {
        let mut selected = Selected::for_build(&BuildAction::Link, development);
        selected.config.uikit.delivery_check = updates;
        let piece = selected.base_session(plan);
        let (_, registry) = register(
            &mut selected,
            plan,
            false,
            false,
            false,
            ("header", "registry"),
        );
        let archive = selected
            .archive(
                Path::new("/out"),
                Options {
                    development,
                    ..Options::release(false)
                },
                Path::new("/catalogue"),
                ("rust", "aarch64-apple-ios", piece),
                false,
            )
            .unwrap();
        assert!(archive.ends_with(format!("libexact_apple_{expected}.a")));
        assert_eq!(registry.contains(OPENS), expected == "session");
        assert_eq!(registry.contains("fixedTextRoot"), expected == "session");
        assert_eq!(
            registry.contains("FixedTextPublication"),
            expected == "session"
        );
    }
}

#[test]
fn a_store_build_of_a_fixed_text_compiles_the_text_session() {
    let literal = "component App:\n  view:\n    text \"Other text\"\n";
    let boxes = "component App:\n  view:\n    box:\n      text \"Other text\"\n";
    // Every feature beside the text needs links that the text session does not hold.
    let selections: [(&str, &str, fn(&mut Selected)); 8] = [
        ("text", literal, |_| {}),
        ("box", boxes, |_| {}),
        ("updates", literal, |s| s.config.uikit.delivery_check = true),
        ("world", literal, |s| s.set_worlds(true)),
        ("watch", literal, |s| s.config.uikit.watch_state = true),
        ("widget", literal, |s| s.config.uikit.widget_values = true),
        ("background", literal, |s| s.background_tasks = true),
        ("observed", literal, |s| s.observed = true),
    ];
    for (name, source, select) in selections {
        let fixed = name == "text";
        let plan = contract::compile(source).unwrap();
        let action = BuildAction::LinkPath {
            core: true,
            out: None,
        };
        let mut selected = Selected::for_build(&action, false);
        select(&mut selected);
        assert_eq!(selected.base_session(&plan), "session");
        let (_, registry) = register(&mut selected, &plan, false, false, false, ("", ""));
        let out = tempfile::tempdir().unwrap();
        let options = Options::release(false);
        let (_, args) = command(out.path(), options, ("rust", "session"), &selected).unwrap();
        let has = |word: &str| args.iter().any(|arg| arg.contains(word));
        assert!(
            !has("exact_watch_state") || (has("exact_root_settings") && !has("exact_core_no_std")),
            "{name}"
        );
        assert_eq!(has("exact_text_root"), fixed, "{name}");
        assert_eq!(has("EXACT_CORE_LINKS"), !fixed, "{name}");
        assert!(has("exact_core_product"), "{name}");
        assert_eq!(registry.contains("fixedTextRoot"), fixed, "{name}");
        assert!(!fixed || selected.delivery.is_none(), "{name}");
    }
}

#[test]
fn the_slot_parent_decides_whether_a_link_needs_inline_controls() {
    let calls = "      Panel():\n        text \"Other\" href=\"/\"\n".repeat(64);
    let source = format!(
        r#"component App:
  view:
    column:
      button "Save" -exact-control-size="small"
{calls}component Panel:
  slot
  view:
    column:
      children
"#
    );
    let mut plan = contract::compile(&source).unwrap();
    assert_eq!(plan.component_uses.len(), 64);
    assert_eq!(plan.component_use_frames.len(), 64);
    let titles = button_metrics::content(&plan).titles;
    assert_eq!(titles, [((1, 2), ["Save".to_owned()].into())].into());
    let inline = |plan: &exact_plan::Plan| {
        swift_link::text_sources(&mut Vec::new(), false, false, plan, None).0
    };
    assert!(!inline(&plan));
    // Contract only permits explicit runs in a paragraph. A decoded plan can use a slot.
    let parent = plan.component_slots[0].parent.unwrap();
    plan.nodes.to_mut()[parent.0 as usize].node_type = exact_schema::NodeType::Text as u8;
    assert!(inline(&exact_plan::Plan::decode(&plan.encode()).unwrap()));
}

#[test]
fn a_reloadable_host_links_symbols_and_hover_in_text_only_with_their_views() {
    let plan = contract::compile("component App:\n  view:\n    text \"Hi\"\n").unwrap();
    for linked in [false, true] {
        let hooks = swift_hooks::SwiftHooks {
            images: linked,
            hover: linked,
            ..Default::default()
        };
        let mut sources = Vec::new();
        swift_link::text_sources(&mut sources, true, true, &plan, Some(&hooks));
        for file in ["fonts/RunSymbol.swift", "hover/InlineHover.swift"] {
            assert_eq!(sources.iter().any(|s| s.ends_with(file)), linked, "{file}");
        }
    }
}

#[test]
fn shipping_apple_release_archives_merge_functions_without_outlining() {
    let own = Selected::of(&BuildAction::LinkOwn(Own::Core));
    for (target, development, debug_info, merge) in [
        ("aarch64-apple-darwin", false, true, true),
        ("aarch64-apple-darwin", false, false, true),
        ("x86_64-apple-darwin", false, true, true),
        ("aarch64-apple-darwin", true, false, false),
        ("aarch64-apple-ios", false, false, true),
        ("aarch64-apple-ios", true, false, false),
        ("aarch64-apple-ios-sim", false, false, false),
    ] {
        let mut plan = own.ios_plan(development, ("rust-native", target, "inputs"), true);
        plan.appkit_host = target.ends_with("-darwin");
        plan.debug_info = debug_info;
        let args = core_archive_recipe("out", &plan, Some("links.rs")).unwrap();
        for (flag, expected) in [
            ("-Cpasses=mergefunc", merge),
            ("-Cllvm-args=-mergefunc-use-aliases", merge),
            ("-Cllvm-args=-tail-merge-size=2", false),
            ("-Cllvm-args=-enable-machine-outliner=always", false),
            ("-Cllvm-args=-machine-outliner-reruns=2", false),
        ] {
            let count = args
                .iter()
                .filter(|arg| arg.starts_with("build.rustflags="))
                .map(|arg| arg.matches(&format!("'{flag}'")).count())
                .sum::<usize>();
            assert_eq!(count, usize::from(expected), "{flag} in {args:?}");
        }
    }
}

#[test]
fn position_blocks_require_a_keyed_translation_and_a_release_uikit_reader() {
    let compile = |body: &str| {
        contract::compile(&format!(
            "component App:\n  state t = 0\n  view:\n    column:\n{body}\n"
        ))
        .unwrap()
    };
    let moving = compile("      for i in range(3) key=i:\n        box translate=`${t + i}px`");
    let outside = compile(
        "      box translate=`${t}px`\n      for i in range(3) key=i:\n        box width=i",
    );
    let fixed = compile("      for i in range(3) key=i:\n        box translate=\"2px\"");
    let mut enabled = Vec::new();
    for (name, plan) in [
        ("keyed", &moving),
        ("images", &moving),
        ("gestures", &moving),
        ("canvas", &moving),
        ("development", &moving),
        ("shared", &moving),
        ("mac", &moving),
        ("outside", &outside),
        ("fixed", &fixed),
    ] {
        let dev = matches!(name, "development" | "shared");
        let mut own = Selected::for_build(&BuildAction::LinkOwn(Own::Core), dev);
        own.configure_plan_providers(
            plan,
            &serde_json::json!({}),
            (name == "canvas", false, false),
        )
        .unwrap();
        own.config.gestures = name == "gestures";
        own.config.appkit_host = name == "mac";
        register(
            &mut own,
            plan,
            name == "images",
            true,
            name == "canvas",
            ("", ""),
        );
        let target = if name == "mac" {
            "aarch64-apple-darwin"
        } else {
            "aarch64-apple-ios"
        };
        let archive = own.ios_plan(dev, ("rust-native", target, "session"), true);
        let args =
            core_archive_recipe("out", &archive, (name != "shared").then_some("links.rs")).unwrap();
        if args.iter().any(|arg| arg.contains("exact_positions")) {
            enabled.push(name);
        }
    }
    assert_eq!(enabled, ["keyed", "images", "gestures"]);
}

#[test]
fn ios_dynamic_archives_link_gestures_with_and_without_app_modules() {
    for (action, expected) in [
        (
            BuildAction::ModuleHost(Path::new("kit"), false),
            "exact-apple-session/gestures,exact-apple-session/app-modules,exact-apple-session/ibex-carrier,clipboard-writer",
        ),
        (
            BuildAction::LinkOwn(Own::DynamicCore),
            "exact-apple-session/gestures,clipboard-writer",
        ),
    ] {
        let mut host = Selected::of(&action);
        host.config.uikit.sheet_return = host.module_host;
        host.config.app_http = host.module_host;
        host.config.app_upload = host.module_host;
        host.config.app_download = host.module_host;
        host.config.app_secrets = host.module_host;
        for piece in ["session", "inputs"] {
            let args = ios_dynamic_recipe(
                "out",
                "aarch64-apple-ios",
                ("rust-vectors-admission-images", piece),
                &host,
            );
            assert_eq!(
                args.iter().any(|arg| arg.contains("exact_sheet_return")),
                host.config.uikit.sheet_return,
                "{piece}"
            );
            assert_eq!(
                args.iter().any(|arg| arg.contains("exact_app_http")),
                host.config.app_http,
                "{piece}"
            );
            assert_eq!(
                args.iter().any(|arg| arg.contains("exact_app_upload")),
                host.config.app_upload,
                "{piece}"
            );
            assert_eq!(
                args.iter().any(|arg| arg.contains("exact_app_download")),
                host.config.app_download,
                "{piece}"
            );
            assert_eq!(
                args.iter().any(|arg| arg.contains("exact_app_secrets")),
                host.config.app_secrets,
                "{piece}"
            );
            let features: Vec<_> = args
                .windows(2)
                .filter(|pair| pair[0] == "--features")
                .map(|pair| pair[1].as_str())
                .collect();
            assert_eq!(features, [expected], "{piece}");
        }
    }
}

#[test]
fn core_image_shims_wire_real_image_sizes_entry_for_plain_and_captured_sessions() {
    let plan = contract::compile_path(&root().join("apps/hello/app.contract")).unwrap();
    for own in [Own::Core, Own::Tier2, Own::DynamicCore] {
        let mut selected = Selected::of(&BuildAction::LinkOwn(own));
        let (header, registry) = register(&mut selected, &plan, true, false, false, ("", ""));
        assert!(registry.contains("exact_images_snapshot_source"));
        assert!(
            selected.config.images,
            "missing image entries for {}",
            own.suffix(false)
        );
        assert!(
            !registry.contains("func exact_images_sizes("),
            "CORE_IMAGE_SHIMS must not stub exact_images_sizes as a no-op closure"
        );

        let captured = Some(captured_inputs::CapturedInputs {
            clock: true,
            shown: true,
        });
        for (inputs, worker, prefix) in [
            (None, false, "exact_session"),
            (captured, false, "exact_clock_shown"),
            (captured, true, "exact_worker"),
        ] {
            let (mut h, mut r) = (header.clone(), registry.clone());
            selected.emit_image_sizes(inputs, worker, &mut h, &mut r);
            assert!(h.contains(&format!("bool {prefix}_image_sizes(")));
            assert!(r.contains(&format!("let exact_images_sizes = {prefix}_image_sizes\n")));
        }

        if own == Own::DynamicCore {
            let catalogue = swift_hooks::scene_catalogue(false, false, true, true, true);
            let args = ios_dynamic_recipe(
                "out",
                "aarch64-apple-ios",
                (&catalogue, "inputs"),
                &selected,
            );
            assert!(args.iter().any(|arg| arg.contains("exact_canvas_images")));
            assert!(!args.iter().any(|arg| arg.contains("exact_vectors")));
        }
        let (mut no_img_h, mut no_img_r) = (String::new(), String::new());
        register(&mut selected, &plan, false, false, false, ("", ""));
        selected.emit_image_sizes(captured, false, &mut no_img_h, &mut no_img_r);
        assert!(no_img_h.is_empty() && no_img_r.is_empty());
    }
}

#[test]
fn launch_requests_with_routed_false_omits_route_resolution() {
    let plain = contract::compile(
        "type Item = { id: string }\nsource load() -> Item[]:\n  url \"http://127.0.0.1:1/plain\"\ncomponent App:\n  resource items = load() as shape Item[] else empty()\n  view:\n    text \"Plain\"\n",
    )
    .unwrap()
    .encode();
    let shop = root().join("apps/shop/app.contract");
    let routed = contract::compile_path(&shop).unwrap().encode();
    assert_eq!(
        exact_loader::launch::requests_with::<false>(&plain, "exact3:///").len(),
        1
    );
    assert_eq!(
        exact_loader::launch::requests_with::<true>(&plain, "exact3:///").len(),
        1
    );
    assert!(
        exact_loader::launch::requests_with::<false>(&routed, "exact3:///").is_empty(),
        "ROUTED=false must not resolve routed plans"
    );
    assert_eq!(
        exact_loader::launch::requests_with::<true>(&routed, "exact3:///").len(),
        1
    );
}

#[test]
fn only_an_app_that_can_scroll_to_the_left_links_that_start() {
    use exact_core_plan::lists::scrolls_left;
    for (attrs, links) in [
        ("", false),
        (" direction=\"ltr\"", false),
        (" direction=\"rtl\"", true),
        (" direction=(turned ? \"rtl\" : \"ltr\")", true),
        (
            " display=\"flex\" flex-direction=\"column\" flex-wrap=\"wrap\"",
            false,
        ),
        (
            " display=\"flex\" flex-direction=\"column\" flex-wrap=\"wrap-reverse\"",
            true,
        ),
    ] {
        let source = format!(
            "component App:\n  state turned = false\n  view:\n    scroll height=40 overflow-x=\"auto\"{attrs}:\n      text \"One\"\n"
        );
        let plan = contract::compile(&source).unwrap();
        assert_eq!(scrolls_left(&plan), links, "{attrs}");
    }
}

#[test]
fn only_an_app_with_the_systems_gap_links_its_distances() {
    for (gap, links) in [("8", false), ("\"-exact-system\"", true)] {
        let source = format!(
            "component App:\n  view:\n    column gap={gap}:\n      text \"One\"\n      text \"Two\"\n"
        );
        let plan = contract::compile(&source).unwrap();
        let mut core = CoreArchivePlan::default();
        core.system_spacing = exact_core_plan::needs_system_spacing(&plan);
        assert_eq!(crate::selection::typography(&plan), links);
        let without = |args: &[String]| args.iter().any(|a| a.contains("exact_no_system_spacing"));
        assert_eq!(without(&native_archive_args(&plan, true)), !links);
        let session = SessionArchive::for_plan(&plan, false, None);
        assert_eq!(session.is_some_and(|archive| archive.system_spacing), links);
        let origin = crate::build::origin_product::target_flags(&core);
        assert_eq!(origin.contains(&"exact_no_system_spacing"), !links);
    }
}

#[test]
fn stream_delivery_flags_follow_the_live_stream_kind() {
    let source = "component App:\n  resource v = weight() as shape number\n  state total = 0\n  task collect when current(v) key=v:\n    change(add)\n  action add:\n    total = total + v\n  view:\n    text v\n";
    for (stream, links) in [("", false), ("lossless", false), ("latest-value", true)] {
        let plan = contract::compile(source).unwrap();
        let mut plan = exact_plan::builder::PlanBuilder::from_plan(plan);
        let kind = format!(r#"{{"other":{{"kind":"lossless"}},"stream":{{"kind":"{stream}"}}}}"#);
        let (live, name) = (!stream.is_empty(), ("scale", "local/scale"));
        plan.module(
            exact_plan::SourcesId(0),
            name,
            "weight",
            false,
            live,
            "",
            "",
            &kind,
        );
        let target = ("rust-native", "aarch64-apple-ios", "session");
        let mut core =
            Selected::of(&BuildAction::LinkOwn(Own::Core)).ios_plan(false, target, false);
        core.app_modules = true;
        let plan = plan.finish().unwrap();
        assert_eq!(
            exact_core_plan::lossless_stream(&plan, &plan.modules[0]),
            stream == "lossless"
        );
        core.lossless_changes = exact_core_plan::lossless_changes(&plan);
        core.shared_streams = exact_core_plan::shares_streams(&plan);
        let omits = |core: &CoreArchivePlan, flag: &str| {
            let args = core_archive_recipe("rust-core", core, Some("links.rs")).unwrap();
            args.iter().any(|a| a.contains(flag))
        };
        assert_eq!(
            omits(&core, "exact_no_lossless_changes"),
            stream != "lossless"
        );
        assert_eq!(omits(&core, "exact_no_shared_streams"), !links, "{stream}");
        core.development = true;
        assert!(!omits(&core, "exact_no_shared_streams"));
        assert!(!omits(&core, "exact_no_lossless_changes"));
    }
}

#[test]
fn rust_queries_keep_the_clipboard_entry_of_the_captured_archive() {
    for (piece, package) in [
        ("session", "exact-apple-session"),
        ("inputs", "exact-apple-inputs"),
        ("shown", "exact-apple-shown"),
    ] {
        let target = ("rust-native", "aarch64-apple-ios", piece);
        let mut core =
            Selected::of(&BuildAction::LinkOwn(Own::Core)).ios_plan(false, target, false);
        core.clipboard_writer = true;
        core.queries = Some(Box::new(queries::Selection {
            sdk: "sdk".into(),
            data: "data".into(),
            package: "sample-data".into(),
            constructor: "sample_data::Queries".into(),
            stateful: false,
            drawing: false,
            supply: exact_engine_carrier::Supply::Sdk,
            grants: String::new(),
        }));
        let args = core_archive_recipe("rust-core", &core, Some("links.rs")).unwrap();
        assert!(
            args.contains(&format!("{package}/clipboard-writer")),
            "{args:?}"
        );
    }
}

#[test]
fn field_defaults_select_a_per_app_reader_outside_the_shared_catalogue() {
    for simulator in [false, true] {
        assert!(archive_recipes(simulator).iter().all(|args| args
            .iter()
            .any(|s| s.contains("exact_no_field_defaults") && s.contains("exact_no_functions"))));
    }
    let plan = contract::compile_path(&crate::root().join("apps/notes/app.contract")).unwrap();
    for development in [false, true] {
        let mut selected = Selected::for_build(&BuildAction::Link, development);
        selected
            .configure_plan_providers(&plan, &serde_json::Value::Null, (false, false, false))
            .unwrap();
        let (dedicated, archive) = selected.select_session_archive(Some(&plan), false, false, None);
        assert!(!dedicated, "Notes exercises the general session");
        assert!(archive.unwrap().field_defaults);
    }
}

#[test]
fn live_options_link_only_for_changing_menus_or_reload() {
    let dir = tempfile::tempdir().unwrap();
    let lines = "option value=\"calm\":\n        text \"Calm\"\n        text \"Slow\"";
    let group = |options| format!("optgroup label=\"Quiet\":\n        {options}");
    for (body, live, groups, two) in [
        ("option \"Calm\"".into(), false, false, false),
        (
            "for m in [\"Calm\"] key=m:\n        option m".into(),
            true,
            false,
            false,
        ),
        (lines.into(), false, false, true),
        (group("option \"Calm\""), false, true, false),
        (
            group("for m in [\"Calm\"] key=m:\n          option m"),
            true,
            true,
            false,
        ),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    select aria-label=\"Mood\":\n      {body}\n"
        ))
        .unwrap();
        let args = native_archive_args(&plan, true);
        assert_eq!(args.iter().any(|a| a.contains("exact_live_options")), live);
        for (resident, dynamic) in [(false, false), (true, false), (false, true)] {
            let hooks = swift_link::select_opt_in_hosts(
                &plan,
                dir.path(),
                false,
                resident,
                dynamic,
                &mut Vec::new(),
                &Selected::default(),
            )
            .unwrap();
            let mut swift = String::new();
            hooks.emit(&mut swift);
            for (name, used) in [
                ("LiveOptions", live),
                ("OptionGroups", groups),
                ("OptionLines", two),
            ] {
                let expected = used || resident || dynamic;
                let flag = format!("links{name}() -> Bool {{ {expected} }}");
                assert!(swift.contains(&flag), "{body}: {flag}");
            }
        }
    }
}

#[test]
fn updates_keep_the_whole_ibex_prelude() {
    use exact_plan::code_links::{header, NO_NORMALIZE, NO_URL};
    let module = exact_js_ibex_compile::compile_module("app.ts", "export const run = () => 1;");
    let ibc = module.unwrap().bytes;
    for updates in [false, true] {
        let mut links = header(false).to_string();
        select_code(&mut links, updates, Some(&ibc));
        assert_eq!(links.contains(NO_NORMALIZE), !updates);
        assert_eq!(links.contains(NO_URL), !updates);
    }
}

#[test]
fn only_a_drawing_with_clips_or_gradients_selects_their_readers() {
    for (source, draws, clips, gradients) in [
        (
            include_str!("../../../../apps/hello/app.contract"),
            false,
            false,
            false,
        ),
        (
            include_str!("../../../../apps/apple-vectors/app.contract"),
            true,
            false,
            false,
        ),
        (
            include_str!("../../../../vector/tests/clips/app.contract"),
            true,
            true,
            false,
        ),
        (
            include_str!("../../../../vector/tests/clips/masks.contract"),
            true,
            true,
            false,
        ),
        (
            include_str!("../../../../vector/tests/gradients/app.contract"),
            true,
            true,
            true,
        ),
    ] {
        let plan = contract::compile(source).unwrap();
        let mut selected = Selected::of(&BuildAction::LinkOwn(Own::Core));
        selected
            .select_app_providers(&plan, &serde_json::Value::Null, true)
            .unwrap();
        assert_eq!(exact_apple_stamp::vectors::needed(&plan), draws);
        assert_eq!(selected.config.uikit.vector_clips, clips);
        assert_eq!(selected.config.uikit.vector_gradients, gradients);
        let catalogue = if draws { "rust-vectors" } else { "rust" };
        let product = selected.ios_plan(false, (catalogue, "aarch64-apple-ios", "inputs"), false);
        let args = core_archive_recipe("out", &product, Some("links.rs")).unwrap();
        for (cfg, linked) in [
            ("exact_vector_clips", clips),
            ("exact_vector_gradients", gradients),
        ] {
            assert_eq!(args.iter().any(|arg| arg.contains(cfg)), linked);
        }
    }
}

#[test]
fn popovers_link_text_layout_and_modal_state_independently() {
    for (tip, text, modal) in [
        (r#"text "More""#, false, false),
        (r#"text "More" id="tip" popover="auto""#, true, false),
        (r#"column id="tip" popover="auto""#, false, false),
        (r#"dialog id="tip""#, false, false),
        (r#"dialog id="tip" popover="manual""#, false, true),
    ] {
        let content = ":\n        text \"More\"";
        let child = if tip.starts_with("text") { "" } else { content };
        let source = format!("component App:\n  view:\n    column:\n      {tip}{child}\n");
        let plan = contract::compile(&source).unwrap();
        let mut own = Selected::of(&BuildAction::Link);
        own.configure_plan_providers(&plan, &serde_json::Value::Null, (false, false, false))
            .unwrap();
        let archive = own.ios_plan(false, ("rust-native", "aarch64-apple-ios", "shown"), false);
        let args = core_archive_recipe("out", &archive, Some("links.rs")).unwrap();
        let has = |flag: &str| args.iter().any(|a| a.contains(flag));
        assert_eq!(has("exact_text_popover"), text, "{source}");
        assert_eq!(has("exact_popovers"), modal, "{source}");
    }
}

#[test]
fn the_subtitle_reader_and_layout_link_together_in_each_ios_archive() {
    let flag = "exact_button_subtitles";
    for (direction, stacks) in [("row", false), ("column", true)] {
        let app = contract::compile(&format!(
            "component App:\n  view:\n    button flex-direction=\"{direction}\":\n      text \"Good\"\n      text \"10 minutes\"\n"
        ))
        .unwrap();
        let mut own = Selected::of(&BuildAction::LinkOwn(Own::Core));
        own.config.button_subtitles = exact_core_plan::button_subtitles(&app);
        let plan = own.ios_plan(false, ("rust-native", "aarch64-apple-ios", "session"), true);
        let args = core_archive_recipe("out", &plan, Some("links.rs")).unwrap();
        let session = SessionArchive::for_plan(&app, false, None).unwrap_or_default();
        let (_, _, ordinary) = session.recipe("out", "aarch64-apple-ios", "rust-native", "session");
        let mut sources = Vec::new();
        button_metrics::link_faces(&app, false, &mut sources);
        assert_eq!(
            sources
                .iter()
                .any(|s| s.ends_with("glass/ButtonSubtitle.swift")),
            stacks
        );
        assert_eq!(args.iter().any(|a| a.contains(flag)), stacks);
        assert_eq!(ordinary.iter().any(|a| a.contains(flag)), stacks, "session");
    }
    let resident = prebuilt::Recipe::new(ResidentKind::Core);
    assert!(resident.rust_flags(true, None).contains(flag));
}

#[test]
fn resource_usage_links_for_its_field_or_reload() {
    for field in ["prefersReducedResourceUsage", "prefersReducedMotion"] {
        let plan = contract::compile(&format!(
            "type Media = {{ {field}: bool }}\ncomponent App:\n  resource m = exactViewport() as shape Media\n  view:\n    text `${{m.{field}}}`\n"
        )).unwrap();
        for resident in [false, true] {
            let mut own = Selected::of(&BuildAction::LinkOwn(Own::Core));
            own.configure_plan_providers(&plan, &serde_json::Value::Null, (false, resident, false))
                .unwrap();
            let archive = own.ios_plan(false, ("rust-native", "aarch64-apple-ios", "shown"), false);
            let args = core_archive_recipe("out", &archive, Some("links.rs")).unwrap();
            assert_eq!(
                args.iter().any(|arg| arg.contains("exact_resource_usage")),
                resident || field == "prefersReducedResourceUsage"
            );
        }
    }
}
