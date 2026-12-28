use super::{super::layout_pan, SwiftHooks};

#[test]
fn seeded_a_layout_pan_only_covers_its_own_pan_handlers() {
    for (child, missing) in [
        ("view", None),
        ("view longpress=hold", Some("handlers.event.longpress")),
        ("view panrelease=shift", Some("handlers.event.panrelease")),
        (r#"view gesture="long-press" longpress=hold"#, None),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state x = 0
  action shift(dx: number, dy: number):
    x = x + dx
  action hold:
    x = 0
  view:
    column pan=shift panrelease=shift pancancel=hold:
      {child}
"#,
        ))
        .unwrap();
        let result = crate::admit::admit_ios_plan(&plan, &crate::root(), false);
        if let Some(key) = missing {
            let errors = result.unwrap_err();
            assert!(
                errors.iter().any(|error| error.key.as_deref() == Some(key)),
                "{errors:?}"
            );
        } else {
            result.unwrap();
        }
    }
}

#[test]
fn a_pan_without_styles_selects_input_and_the_uikit_scroll_policy() {
    let app = crate::root().join("apple/development");
    let (plan, map) = contract::compile_path_source_mapped(
        &app.join("app.contract"),
        "component App:\n  state x = 0\n  action shift(dx: number, dy: number):\n    x = x + dx\n  view:\n    view pan=shift\n",
    )
    .unwrap();
    crate::build::resident::admit(&plan, &map, &app, &app, None, false).unwrap();
    assert!(crate::selection::uses_box_transforms(&plan));
    assert!(super::super::plan_uses_gesture_commits(&plan));
    assert!(!exact_apple_stamp::gesture::needs_gesture_bridge(&plan));
    let captured =
        crate::build::captured_inputs::CapturedInputs::for_plan(&plan, false, false, false, false)
            .unwrap();
    assert!(captured.shown);
    crate::admit::admit_ios_plan(&plan, &crate::root(), false).unwrap();
    crate::admit::ios_links(&plan, false, false, true, true).unwrap();
    assert!(exact_core_link::emit_native(&plan, false, false, true, true).is_err());
    exact_core_link::emit_appkit(&plan, false, false, true, true).unwrap();
    let mut wired = String::new();
    SwiftHooks {
        transform: true,
        layout_pan: layout_pan(&plan),
        ..Default::default()
    }
    .emit(&mut wired);
    assert!(wired.contains("host.nativeInput(target, .pancancel"));
    assert!(wired.contains("target.target.generation == generation"));
    assert!(!wired.contains("ExactGestureBridge"));
    for native_views in [false, true] {
        for pan in [None, layout_pan(&plan)] {
            let mut sources = Vec::new();
            SwiftHooks {
                transform: true,
                native_views,
                layout_pan: pan,
                ..Default::default()
            }
            .attach_optional_bridges(
                &app,
                true,
                &plan,
                false,
                &mut String::new(),
                &mut sources,
            );
            assert_eq!(
                sources
                    .iter()
                    .any(|path| path.ends_with("TouchOwner.swift")),
                native_views && pan.is_some()
            );
        }
    }
    let mut passive = String::new();
    SwiftHooks {
        transform: true,
        gesture_commits: true,
        ..Default::default()
    }
    .emit(&mut passive);
    assert!(passive.contains("return ScrollPolicyPan("));
    assert!(!passive.contains("return LayoutPan"));
}

#[test]
fn a_pan_cannot_share_a_moving_box_or_select_a_canvas() {
    let plan = contract::compile(
        r#"component App:
  state x = 0
  action shift(dx: number, dy: number):
    x = x + dx
  view:
    column:
      view pan=shift
      view pan=shift gesture="swipe(both, knee=28, commit=56)"
"#,
    )
    .unwrap();
    assert_eq!(crate::selection::style_refusals(&plan), vec![(2, "pan")]);
    assert_eq!(
        crate::selection::style_refusals_for_product(&plan, false, true),
        vec![(1, "pan"), (2, "pan")]
    );
}

#[test]
fn only_a_layout_pan_with_an_axis_links_early_scroll_arbitration() {
    for (view, axis) in [
        (r#"view translate="8px 0px""#, false),
        ("view pan=shift", false),
        (r#"view touch-action="pan-y""#, false),
        (r#"view pan=shift touch-action="auto""#, false),
        (r#"view pan=shift touch-action="none""#, false),
        ("view pan=shift:\n      view touch-action=\"pan-y\"", false),
        (r#"view pan=shift touch-action="pan-x""#, true),
        (r#"view pan=shift touch-action="pan-y""#, true),
    ] {
        check_pan_links(view, axis, false);
    }
}

#[test]
fn pan_selection_follows_possible_descendants() {
    check_pan_links(
        r#"view pan=shift touch-action="pan-y":
      text "Word" user-select="text""#,
        true,
        true,
    );
    for (view, selection) in [
        (r#"text "Word" user-select="text""#, false),
        (
            r#"view pan=shift:
      text "Word" user-select="text""#,
            true,
        ),
        (
            r#"view pan=shift:
      column user-select="text":
        text "Word""#,
            true,
        ),
        (
            r#"column:
      view pan=shift:
        text "Plain"
      text "Outside" user-select="text""#,
            false,
        ),
        (
            r#"column:
      text "Outside" user-select="text"
      view pan=shift:
        column:
          if x > 0:
            text "Dynamic""#,
            true,
        ),
        (
            r#"column:
      view pan=shift:
        Label(value="One")
        Label(value="Two")
        Label(value="Three")
      text "Outside" user-select="text"

component Label(value: string):
  derive caption = `${value}!`
  view:
    text caption"#,
            true,
        ),
        (
            r#"column:
      Frame():
        text "One"
      Frame():
        text "Two" user-select="text"

component Frame:
  slot
  state x = 0
  action shift(dx: number, dy: number):
    x = x + dx
  view:
    view pan=shift:
      children"#,
            true,
        ),
    ] {
        check_pan_links(view, false, selection);
    }
}

fn check_pan_links(view: &str, axis: bool, selection: bool) {
    let source = format!(
        r#"component App:
  state x = 0
  action shift(dx: number, dy: number):
    x = x + dx
  view:
    {view}
"#
    );
    let plan = contract::compile_at_tier(&source, contract::ComponentTier::Frames).unwrap();
    if view.contains("component Label") {
        assert!(!plan.component_uses.is_empty());
    }
    if view.contains("component Frame") {
        assert!(!plan.component_slots.is_empty());
    }
    let mut hooks = SwiftHooks {
        transform: crate::selection::uses_box_transforms(&plan),
        layout_pan: layout_pan(&plan),
        ..Default::default()
    };
    let mut sources = Vec::new();
    hooks.attach_optional_bridges(
        &crate::root(),
        false,
        &plan,
        false,
        &mut String::new(),
        &mut sources,
    );
    let mut links = String::new();
    hooks.emit(&mut links);
    let pan = exact_core_plan::presentation::hears_pan(&plan);
    let linked = |file: &str| sources.iter().any(|path| path.ends_with(file));
    assert_eq!(linked("AxisLayoutPan.swift"), axis, "{view}");
    assert_eq!(
        links.contains("func scrollDirection("),
        pan && !axis,
        "{view}"
    );
    assert_eq!(linked("PanSelection.swift"), selection, "{view}");
    assert_eq!(
        links.contains("typealias PanSelection = ScrollPolicyPan"),
        pan && !selection,
        "{view}"
    );
}

#[test]
fn layout_pan_selects_the_condition_reader() {
    use crate::build::{
        canvas::{Configuration, Host},
        core_archive_recipe, native_session, CoreArchivePlan, SessionArchive,
    };
    const CFG: &str = "exact_layout_pan";
    let host = Host::Standalone {
        declares_activities: false,
        ibex_carrier: false,
        app_http: false,
        app_upload: false,
        app_download: false,
        app_secrets: false,
    };
    let reads = |args: &[String]| args.iter().any(|s| s.contains(CFG));
    for pan in [
        "",
        "pan=shift",
        "pan=(x > 0 ? none : shift)",
        r#"pan=shift -exact-pan-start="left 20px""#,
        r#"pan=shift -exact-pan-start=(x > 0 ? "auto" : "left 20px")"#,
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state x = 0\n  action shift(dx: number, dy: number):\n    x = x + dx\n  view:\n    column {pan}:\n      text x.toString()\n"
        )).unwrap();
        let expected = pan.contains('?') || pan.contains("-exact-pan-start");
        let bindings = native_session::Host::default()
            .layout_pan()
            .transform()
            .appearance()
            .native_hints()
            .emit(&plan)
            .unwrap();
        let session = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        let session_args = session
            .recipe("out", "aarch64-apple-ios", "rust-native", "session")
            .2;
        let config = Configuration::for_host(&plan, host);
        let mut archive = CoreArchivePlan {
            target: "aarch64-apple-ios".into(),
            catalogue: "rust-native".into(),
            piece: "session".into(),
            ..Default::default()
        };
        archive
            .emit_links(&plan, false, Some(true), &mut Default::default())
            .unwrap();
        let args = core_archive_recipe("out", &archive, Some("links.rs")).unwrap();
        assert_eq!(
            [
                bindings.required_cfgs.contains(&CFG),
                reads(&session_args),
                config.rust_flags(host, false).contains(CFG),
                reads(&args),
                crate::build::origin_product::target_flags(&archive).contains(&CFG),
            ],
            [expected; 5],
            "{pan}"
        );
    }
    let archive = CoreArchivePlan {
        development: true,
        ..Default::default()
    };
    let plan = contract::compile("component App:\n  view:\n    text \"Ready\"\n").unwrap();
    let config = Configuration::for_host(&plan, host);
    let app = tempfile::tempdir().unwrap();
    let dev = SessionArchive::for_plan(&plan, true, Some(app.path())).unwrap_or_default();
    let dev_args = dev
        .recipe("out", "aarch64-apple-ios", "rust-native", "session")
        .2;
    let resident = Host::Resident(crate::build::ResidentKind::Canvas);
    let shared = Configuration::for_host(&plan, resident);
    assert_eq!(
        [
            reads(&dev_args),
            config.rust_flags(host, true).contains(CFG),
            shared.rust_flags(resident, false).contains(CFG),
            crate::build::origin_product::target_flags(&archive).contains(&CFG)
        ],
        [true; 4]
    );
}

#[test]
fn only_live_hosts_need_bands_in_a_shared_archive() {
    use crate::build::{archive_recipes, prebuilt::Recipe};
    assert!(Recipe::LIVE
        .rust_flags(true, None)
        .contains("exact_layout_pan"));
    for simulator in [false, true] {
        for args in archive_recipes(simulator) {
            assert!(!args.iter().any(|s| s.contains("exact_layout_pan")));
        }
    }
}
