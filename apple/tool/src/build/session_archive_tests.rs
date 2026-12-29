use super::SessionArchive;

#[test]
fn shortcuts_add_a_row_and_hints_select_the_publisher_on_every_catalogue() {
    for (prop, feature) in [
        (r#"aria-keyshortcuts="Meta+Shift+S""#, "shortcuts"),
        (r#"aria-description="Sends a copy""#, "advisory"),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    button \"Share\" {prop}\n"
        ))
        .unwrap();
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap();
        for (catalogue, standalone) in [
            ("rust", true),
            ("rust-typography", true),
            ("rust-native", false),
            ("rust-admission", false),
        ] {
            let (_, _, args) = archive.recipe("out", "aarch64-apple-ios", catalogue, "session");
            let enabled = standalone || feature == "advisory";
            let flag = format!("exact_{feature}");
            let suffix = format!("-{feature}");
            assert_eq!(args.iter().any(|arg| arg.contains(&flag)), enabled);
            assert_eq!(args.iter().any(|arg| arg.ends_with(&suffix)), enabled);
        }
    }
}

#[test]
fn only_a_list_with_a_rotor_links_the_reader() {
    let source = include_str!("../../../../apps/apple-list/a-rotor.contract");
    let plain = source.replace(
        r#" -exact-rotor=Rotor(name="Missed answers", keys=missedIds)"#,
        "",
    );
    for (source, selected) in [(source, true), (plain.as_str(), false)] {
        let plan = contract::compile(source).unwrap();
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        assert_eq!(archive.list_rotors, selected);
        let files = crate::selection::element_access(&plan, false);
        assert_eq!(files.contains(&"accessibility/ListRotors"), selected);
        if selected {
            assert!(crate::selection::native_hints(&plan));
        }
    }
}

#[test]
fn only_a_designated_button_links_the_system_action_responder() {
    for (attr, selected) in [
        ("", false),
        (r#"-exact-accessibility-action="escape""#, true),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state n = 0\n  action stop:\n    n = 1\n  view:\n    button \"Stop\" press=stop {attr}\n"
        )).unwrap();
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        let mut hooks = crate::build::swift_hooks::SwiftHooks::default();
        hooks.configure_window_hosts(&plan, false, false, false, false, false);
        let mut source = String::new();
        hooks.emit(&mut source);
        assert_eq!(
            source.contains("override func accessibilityPerformEscape"),
            selected
        );
        assert_eq!(archive.accessibility_actions, selected);
        assert!(!hooks.shortcuts);
    }
}

#[test]
fn only_a_press_with_an_event_selects_the_click_count_reader() {
    for (signature, value, selected) in [("", "1", false), ("(e: MouseEvent)", "e.detail", true)] {
        let plan = contract::compile(&format!(
            "component App:\n  state n = 0\n  action pick{signature}:\n    n = {value}\n  view:\n    button \"Pick\" press=pick\n"
        )).unwrap();
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        assert_eq!(archive.press_detail, selected);
    }
}

#[test]
fn a_calendar_selects_its_session_reader() {
    for (style, selected) in [("medium", false), ("month", true)] {
        let dates = contract::compile(&format!(
            "component App:\n  view:\n    text formatDate(0, 0, \"{style}\")\n"
        ))
        .unwrap();
        assert_eq!(
            SessionArchive::for_plan(&dates, false, None).is_some(),
            selected
        );
    }
}

#[test]
fn a_returned_selection_selects_its_session_reader() {
    let source = include_str!("../../tests/navigation/visit_picker.contract");
    let plain = source
        .replace(", result=choose", "")
        .replace(", result=\"Travel\"", "");
    for (source, selected) in [(source, true), (&plain, false)] {
        let plan = contract::compile(source).unwrap();
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        assert_eq!(archive.route_results, selected);
    }
}

#[test]
fn a_keyed_send_selects_its_session_reader() {
    let source = "component App:\n  mutation saved as shape number parallel\n  action save:\n    send saved = save() key=\"a\"\n  view:\n    button \"Save\" press=save\n";
    for (source, selected) in [
        (source.to_owned(), true),
        (source.replace(" key=\"a\"", ""), false),
    ] {
        let plan = contract::compile(&source).unwrap();
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        assert_eq!(archive.send_keys, selected);
    }
}

#[test]
fn a_select_alone_needs_intrinsic_sizing_without_a_javascript_carrier() {
    let text = contract::compile("component App:\n  view:\n    text \"Dark\"\n").unwrap();
    assert!(SessionArchive::for_plan(&text, false, None).is_none());
    let menu = contract::compile(
        "component App:\n  view:\n    select value=\"dark\" aria-label=\"Theme\":\n      option \"Dark\" value=\"dark\"\n",
    ).unwrap();
    for carrier in [false, true] {
        let archive = SessionArchive::for_plan(&menu, carrier, None).unwrap();
        assert!(archive.select_control);
        assert!(!archive.search_tokens);
        assert_eq!(archive.ibex_carrier, carrier);
        assert!(!archive.gestures);
    }
}

#[test]
fn standalone_archives_admit_changing_options_only_when_the_menu_links_them() {
    for (options, live) in [
        ("option \"Dark\"", false),
        ("for id in [\"dark\"] key=id:\n        option id", true),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    select aria-label=\"Theme\":\n      {options}\n"
        ))
        .unwrap();
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap();
        let (_, _, args) = archive.recipe("out", "aarch64-apple-ios", "rust-native", "session");
        assert_eq!(args.iter().any(|a| a.contains("exact_live_options")), live);
    }
}

#[test]
fn a_switch_alone_selects_native_measurement() {
    let plan = contract::compile(
        "component App:\n  view:\n    input type=\"checkbox\" switch aria-label=\"On\"\n",
    )
    .unwrap();
    let archive = SessionArchive::for_plan(&plan, false, None).unwrap();
    let (_, _, args) = archive.recipe(
        "target/skelios",
        "aarch64-apple-ios",
        "rust-native",
        "inputs",
    );
    assert!(args.iter().any(|arg| arg.contains("exact_switch_control")));
}

#[test]
fn selected_archive_keeps_other_session_features_and_isolates_the_cache() {
    for simulator in [false, true] {
        for args in crate::build::archive_recipes(simulator) {
            assert!(!args.iter().any(|arg| arg.contains("exact_key_routes")));
            assert!(!args.iter().any(|arg| arg.contains("exact_context_events")));
            assert!(!args.iter().any(|arg| arg.contains("exact_advisory")));
            assert!(!args.iter().any(|arg| arg.contains("exact_select_control")));
            assert!(!args.iter().any(|arg| arg.contains("exact_switch_control")));
            assert!(!args.iter().any(|arg| arg.contains("exact_wall_clock")));
            assert!(!args.iter().any(|arg| arg.contains("exact_page")));
            assert!(args
                .iter()
                .any(|arg| arg.contains("exact_no_system_spacing")));
            assert!(args
                .iter()
                .any(|arg| arg.contains("exact_no_route_results")));
            assert!(args.iter().any(|arg| arg.contains("exact_no_send_keys")));
        }
    }
    let mut directories = std::collections::BTreeSet::new();
    // The last bit joins only the first 12, so that it does not double the loop.
    for mask in (1..524288).chain(524288..528384) {
        let selected = SessionArchive {
            functions: mask & 4096 != 0,
            scalars: mask & 65536 != 0,
            field_defaults: mask & 2048 != 0,
            live_reads: mask & 8192 != 0,
            system_spacing: mask & 128 != 0,
            rereads: mask & 32768 != 0,
            timeouts: mask & 16384 != 0,
            date_styles: mask & 131072 != 0,
            route_results: mask & 65536 != 0,
            shared_answers: mask & 1024 != 0,
            send_keys: mask & 262144 != 0,
            update_script: mask & 6 == 6,
            app_http: mask & 1024 != 0,
            app_upload: mask & 32 != 0,
            app_download: mask & 64 != 0,
            app_secrets: mask & 524288 != 0,
            bundle_version: mask & 128 != 0,
            development: mask & 256 != 0,
            markdown_runs: mask & 512 != 0,
            file_drops: mask & 8 != 0,
            link_moves: false,
            drag_results: false,
            gestures: mask & 1 != 0,
            restart_session: mask & 24 == 24,
            motion_results: mask & 2 != 0,
            motion_transaction: mask & 4 != 0,
            ibex_carrier: mask & 2 != 0,
            select_control: mask & 4 != 0,
            live_options: false,
            search_tokens: false,
            keyboard_context: false,
            shared_labels: false,
            suggestions: false,
            inset_clip: false,
            button_subtitles: false,
            text_size_limit: false,
            switch_control: mask & 32 != 0,
            grouped_rows: mask & 64 != 0,
            key_routes: mask & 16 != 0,
            pointer_events: mask & 256 != 0,
            pointer_samples: mask & 512 != 0,
            context_events: mask & 4096 != 0,
            shortcuts: false,
            button_hints: false,
            access_options: false,
            list_rotors: false,
            accessibility_actions: false,
            access_focus: false,
            focus_pairs: false,
            access_disabled: false,
            press_detail: mask & 2048 != 0,
            layout_pan: mask & 4096 != 0,
            apple_backdrop: false,
            modal_panels: false,
            popover_side: false,
            popover_anchor: false,
            popover_rect: false,
            background_layers: false,
            box_edges: false,
            scroll_clip: false,
            scroll_zoom: false,
            localized: mask & 8192 != 0,
            wall_clock: mask & 8 != 0,
            page: mask & 16 != 0,
            activities: mask & 32 != 0,
        };
        let (_, _, args) = selected.recipe(
            "row/session",
            "aarch64-apple-ios-sim",
            "rust-vectors-admission-images",
            "session",
        );
        let value = |key| args.windows(2).find(|p| p[0] == key).map(|p| p[1].as_str());
        let directory = std::path::Path::new(value("--target-dir").unwrap());
        assert_eq!(
            directory.parent().unwrap(),
            std::path::Path::new("row/session")
        );
        assert!(directories.insert(directory.to_owned()));
        let features = value("--features").unwrap_or("");
        assert_eq!(
            value("--features").is_some(),
            selected.gestures || selected.ibex_carrier
        );
        assert_eq!(features.contains("gestures"), selected.gestures);
        assert_eq!(features.contains("ibex-carrier"), selected.ibex_carrier);
        let flags = args
            .iter()
            .find(|arg| arg.starts_with("build.rustflags="))
            .unwrap();
        assert_eq!(
            flags.contains("exact_restart_session"),
            selected.restart_session
        );
        assert_eq!(
            flags.contains("exact_motion_results"),
            selected.motion_results
        );
        assert_eq!(
            flags.contains("exact_motion_transaction"),
            selected.motion_transaction
        );
        assert_eq!(
            flags.contains("exact_apple_motion"),
            selected.motion_transaction
        );
        assert_eq!(flags.contains("exact_mac_file_drops"), selected.file_drops);
        assert_eq!(
            flags.contains("exact_update_script"),
            selected.update_script
        );
        assert_eq!(flags.contains("exact_app_http"), selected.app_http);
        assert_eq!(flags.contains("exact_app_upload"), selected.app_upload);
        assert_eq!(flags.contains("exact_app_download"), selected.app_download);
        assert_eq!(flags.contains("exact_app_secrets"), selected.app_secrets);
        assert!(flags.contains("exact_literal_timers"), "{flags}");
        assert_eq!(flags.contains("exact_no_functions"), !selected.functions);
        assert_eq!(flags.contains("exact_no_count_scalars"), !selected.scalars);
        assert_eq!(
            flags.contains("exact_no_field_defaults"),
            !selected.field_defaults
        );
        assert_eq!(
            flags.contains("exact_no_system_spacing"),
            !(selected.system_spacing || selected.development)
        );
        assert_eq!(flags.contains("exact_no_live_reads"), !selected.live_reads);
        assert_eq!(flags.contains("exact_no_rereads"), !selected.rereads);
        assert_eq!(
            flags.contains("exact_no_shared_answers"),
            !selected.shared_answers
        );
        assert_eq!(flags.contains("exact_no_timeouts"), !selected.timeouts);
        assert_eq!(
            flags.contains("exact_no_date_styles"),
            !selected.date_styles
        );
        assert_eq!(
            flags.contains("exact_no_route_results"),
            !selected.route_results
        );
        assert_eq!(flags.contains("exact_no_send_keys"), !selected.send_keys);
        for flag in [
            "exact_vectors",
            "exact_typography",
            "exact_native",
            "exact_scene_admission",
            "exact_vector_images",
        ] {
            assert!(flags.contains(flag), "{flags}");
        }
        assert_eq!(
            flags.contains("exact_ios_development"),
            selected.development
        );
        assert_eq!(
            flags.contains("exact_switch_control"),
            selected.switch_control
        );
        assert_eq!(flags.contains("exact_grouped_rows"), selected.grouped_rows);
        assert_eq!(
            flags.contains("exact_apple_markdown"),
            selected.markdown_runs
        );
        assert_eq!(flags.contains("exact_key_routes"), selected.key_routes);
        assert_eq!(
            flags.contains("exact_pointer_samples"),
            selected.pointer_samples
        );
        assert_eq!(
            flags.contains("exact_pointer_events"),
            selected.pointer_events
        );
        assert_eq!(
            flags.contains("exact_context_events"),
            selected.context_events
        );
        assert_eq!(flags.contains("exact_press_detail"), selected.press_detail);
        assert_eq!(
            flags.contains("exact_layout_pan"),
            selected.layout_pan || selected.development
        );
        assert_eq!(flags.contains("exact_localized"), selected.localized);
        assert_eq!(flags.contains("exact_wall_clock"), selected.wall_clock);
        assert_eq!(flags.contains("exact_page"), selected.page);
        assert_eq!(flags.contains("exact_activities"), selected.activities);
        assert_eq!(
            flags.contains("exact_bundle_version"),
            selected.bundle_version
        );
        assert_eq!(
            flags.contains("exact_select_control"),
            selected.select_control
        );
    }
}

#[test]
fn ibex_features_reach_the_session_through_each_package() {
    let (pkg, lib, args) = SessionArchive {
        ibex_carrier: true,
        ..Default::default()
    }
    .recipe(
        "target/skelios",
        "aarch64-apple-ios-sim",
        "rust-native",
        "session",
    );
    assert_eq!(pkg, "exact-apple-session");
    assert_eq!(lib, "exact_apple_session");
    assert!(args
        .windows(2)
        .any(|w| w[0] == "--features" && w[1] == "ibex-carrier"));
    assert!(args
        .windows(2)
        .any(|w| w[0] == "--target-dir" && w[1] == "target/skelios/rust-native-ibex"));

    let (pkg_in, lib_in, args_both) = SessionArchive {
        gestures: true,
        ibex_carrier: true,
        ..Default::default()
    }
    .recipe(
        "target/skelios",
        "aarch64-apple-ios-sim",
        "rust-native",
        "inputs",
    );
    assert_eq!(pkg_in, "exact-apple-inputs");
    assert_eq!(lib_in, "exact_apple_inputs");
    assert!(args_both.windows(2).any(|w| w[0] == "--features"
        && w[1] == "exact-apple-session/gestures,exact-apple-session/ibex-carrier"));
    assert!(args_both
        .windows(2)
        .any(|w| w[0] == "--target-dir" && w[1] == "target/skelios/rust-native-gestures-ibex"));

    // The image reports package forwards both features through the images package.
    let (pkg_ir, lib_ir, args_ir) = SessionArchive {
        gestures: true,
        ibex_carrier: true,
        ..Default::default()
    }
    .recipe(
        "target/skelios",
        "aarch64-apple-ios-sim",
        "rust-native",
        "image_reports",
    );
    assert_eq!(pkg_ir, "exact-apple-image-reports");
    assert_eq!(lib_ir, "exact_apple_image_reports");
    assert!(args_ir
        .windows(2)
        .any(|w| w[0] == "--features" && w[1] == "gestures,ibex-carrier"));
}

#[test]
fn the_session_and_image_archives_match_the_label_reader() {
    for (name, selected) in [("", false), (r#"sharedElement="label""#, true)] {
        let plan = contract::compile(&format!(
            "component Search:\n  view:\n    text \"Find\" {name} -exact-layout-transition=\"300ms ease\"\n"
        )).unwrap();
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        for (catalogue, piece) in [("rust", "session"), ("rust-images", "images_shown")] {
            let (_, _, args) = archive.recipe("out", "aarch64-apple-ios", catalogue, piece);
            assert_eq!(
                args.iter().any(|a| a.contains("exact_shared_labels")),
                selected,
                "{piece}"
            );
        }
    }
}

#[test]
fn resident_rust_flags_match_the_uikit_host() {
    use crate::build::prebuilt::{Recipe, ResidentKind};
    for kind in [
        ResidentKind::Core,
        ResidentKind::Calls,
        ResidentKind::Canvas,
        ResidentKind::CanvasCalls,
    ] {
        let recipe = Recipe::new(kind);
        for development in [false, true] {
            let flags = recipe.rust_flags(development, None);
            assert_eq!(flags.contains("exact_shared_labels"), !kind.draws());
            assert!(flags.contains("exact_layout_pan"));
            assert_eq!(flags.contains("exact_motion_results"), !kind.draws());
            assert!(flags.contains("exact_motion_transaction"));
            assert!(flags.contains("exact_apple_motion"));
            assert_eq!(flags.contains("exact_mac_file_drops"), !kind.draws());
            assert_eq!(flags.contains("exact_link_drags"), !kind.draws());
            assert_eq!(flags.contains("exact_drag_results"), !kind.draws());
            assert!(flags.contains("exact_apple_markdown"));
            assert!(flags.contains("exact_apple_backdrop"));
            assert!(flags.contains("exact_popover_side"));
            assert!(flags.contains("exact_popover_anchor"));
            assert!(flags.contains("exact_popovers"));
            assert!(flags.contains("exact_advisory"));
            assert!(flags.contains("exact_access_focus"));
            assert_eq!(flags.contains("exact_ios_development"), development);
            assert_eq!(flags.contains("'exact_app_calls'"), kind.calls());
            assert_eq!(
                flags.contains("'exact_wall_clock'"),
                !kind.draws(),
                "{flags}"
            );
            assert_eq!(
                flags.contains("'exact_canvas_measure'"),
                development && kind.draws()
            );
            assert_eq!(flags.contains("'exact_switch_control'"), !kind.draws());
            assert_eq!(flags.contains("'exact_live_options'"), !kind.draws());
            assert_eq!(flags.contains("'exact_suggestions'"), !kind.draws());
            assert_eq!(flags.contains("'exact_grouped_rows'"), !kind.draws());
            assert_eq!(
                flags.contains("'exact_select_control'"),
                !kind.draws(),
                "resident select sizing must match the host: {flags}"
            );
        }
    }
}

const DELIVERY: &str = r#"type Delivery = { production: bool }
component App:
  resource d = exactDelivery() as shape Delivery
  view:
    text (d.production ? "Release" : "Development")
"#;

#[test]
fn a_development_archive_covers_reads_in_the_embedded_plan_or_an_update() {
    let plan = contract::compile(DELIVERY).unwrap();
    let dir = tempfile::tempdir().unwrap();
    let development_app = Some(dir.path());
    assert!(SessionArchive::for_plan(&plan, false, None).is_none());
    assert!(SessionArchive::for_plan(&plan, false, development_app)
        .is_some_and(|archive| archive.development));
    let staged = contract::compile(&DELIVERY.replace("production", "staged")).unwrap();
    assert!(SessionArchive::for_plan(&staged, false, development_app)
        .is_some_and(|archive| archive.layout_pan));
    std::fs::write(dir.path().join("delivery.json"), "{}").unwrap();
    assert!(SessionArchive::for_plan(&staged, false, development_app)
        .is_some_and(|archive| archive.development));
    assert!(SessionArchive::for_plan(&staged, false, None).is_none());
}

#[test]
fn ios_delivery_production_requires_a_boolean_and_an_installed_build() {
    use exact_core_plan::AdmissionHost;
    let plan = contract::compile(DELIVERY).unwrap();
    exact_core_link::admit_ios(&plan, false).unwrap();
    let product = exact_core_link::emit_uikit(&plan, false, false, false, false).unwrap();
    assert!(product.contains(".with_host_facts()"));
    for host in [
        AdmissionHost::AppKit,
        AdmissionHost::AndroidCanvas,
        AdmissionHost::Gtk,
    ] {
        let admission = exact_core_link::DYNAMIC
            .admit_on(host, &plan, |_, _| {})
            .unwrap();
        assert!(admission.missing.contains_key("resources.host-fact-fields"));
    }
    for field in ["production: string", "production: bool, unknown: bool"] {
        let source = format!(
            r#"type Delivery = {{ {field} }}
component App:
  resource d = exactDelivery() as shape Delivery
  view:
    text "Status"
"#
        );
        let invalid = contract::compile(&source).unwrap();
        let error = exact_core_link::admit_ios(&invalid, false).unwrap_err();
        assert!(error.contains("resources.host-fact-fields"), "{error}");
    }
}

#[test]
fn delivery_production_is_available_at_bake_and_projects_both_flavors() {
    use exact_core_plan::host_facts::{project, HostFacts};
    use exact_plan::Value;
    let plan = contract::compile(DELIVERY).unwrap();
    contract::check(&plan).unwrap();
    for production in [true, false] {
        let mut facts = HostFacts::default();
        facts.delivery.production = Some(production);
        facts.delivery.staged = !production;
        assert_eq!(
            project(&plan, &plan.resources[0], &facts),
            Some(Value::record(vec![Value::Bool(production)]))
        );
    }
}

#[test]
fn bundle_version_selects_the_reader_in_an_ordinary_development_or_release_app() {
    let plan = contract::compile(
        r#"type Delivery = { version: string, buildNumber: string }
component App:
  resource d = exactDelivery() as shape Delivery
  view:
    text d.version + " (" + d.buildNumber + ")"
"#,
    )
    .unwrap();
    exact_core_link::admit_ios(&plan, false).unwrap();
    let dir = tempfile::tempdir().unwrap();
    for development in [Some(dir.path()), None] {
        let archive = SessionArchive::for_plan(&plan, false, development).expect("version reader");
        let (_, _, args) = archive.recipe(
            "target/skelios",
            "aarch64-apple-ios",
            "rust-native",
            "session",
        );
        assert!(args.iter().any(|arg| arg.contains("exact_bundle_version")));
    }
}

#[test]
fn ink_overflow_is_linked_only_when_lines_can_be_tight() {
    let text = |style: &str| format!("  view:\n    text \"gypsy\" {style}\n");
    // A child inherits a length, whatever the child's own font size is.
    let inside = |tag: &str, style: &str, child: &str| {
        format!("  view:\n    {tag} {style}:\n      text \"gypsy\" {child}\n")
    };
    let view = |style: &str| inside("view", style, "font-size=40");
    let run = |style: &str| inside("text", style, "font-size=40");
    for (body, expected) in [
        (text("letter-spacing=1"), false),
        (text(r#"line-height="normal""#), false),
        (text("line-height=1.2"), false),
        (text("line-height=1.5"), false),
        (text(r#"line-height="1.5em""#), false),
        (text(r#"line-height="150%""#), false),
        (text(r#"line-height="1em""#), true),
        (text(r#"line-height="100%""#), true),
        (text("line-height=1"), true),
        (text(r#"font-size=16 line-height="24px""#), false),
        (text(r#"font-size=24 line-height="24px""#), true),
        (text(r#"line-height="24px""#), true),
        (text("line-height=(tight ? 1.2 : 1.5)"), false),
        (text("line-height=(tight ? 1 : 1.5)"), true),
        (view("line-height=1.5"), false),
        (view(r#"line-height="1.5em""#), true),
        (run("line-height=1.5"), false),
        (run(r#"line-height="1.5em""#), true),
        (run(r#"line-height="150%""#), true),
        (run(r#"font-size=16 line-height="24px""#), true),
        (
            inside("text", r#"line-height="1.5em""#, "font-weight=600"),
            false,
        ),
    ] {
        let plan =
            contract::compile(&format!("component App:\n  state tight = true\n{body}")).unwrap();
        let hooks = crate::build::swift_hooks::SwiftHooks::default();
        for reloadable in [false, true] {
            let reload = reloadable.then_some(&hooks);
            let mut sources = Vec::new();
            crate::build::swift_link::text_sources(&mut sources, true, true, &plan, reload);
            assert_eq!(
                sources.iter().any(|p| p.ends_with("LineHeight.swift")),
                expected || reloadable,
                "{body}, reloadable={reloadable}"
            );
        }
    }
}

#[test]
fn markdown_labels_select_native_run_records_and_the_reader() {
    for (markup, expected) in [
        (r#"markup="markdown""#, true),
        (r#"markup=(formatted ? "markdown" : "none")"#, true),
        (r#"markup="none""#, false),
        ("", false),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state formatted = true\n  view:\n    text \"**bold**\" {markup}\n"
        ))
        .unwrap();
        let archive = SessionArchive::for_plan(&plan, false, None);
        assert_eq!(archive.is_some(), expected, "{markup}");
        assert_eq!(crate::selection::native_hints(&plan), expected, "{markup}");
        let hooks = crate::build::swift_hooks::SwiftHooks::default();
        for reloadable in [false, true] {
            let reload = reloadable.then_some(&hooks);
            let mut sources = Vec::new();
            crate::build::swift_link::text_sources(&mut sources, true, true, &plan, reload);
            for file in ["MarkdownWire.swift", "MarkdownText.swift"] {
                assert_eq!(
                    sources.iter().any(|p| p.ends_with(file)),
                    expected || reloadable,
                    "{file} with {markup}"
                );
            }
        }
        if let Some(archive) = archive {
            let (_, _, args) = archive.recipe(
                "target/skelios",
                "aarch64-apple-ios",
                "rust-native",
                "session",
            );
            assert!(args.iter().any(|arg| arg.contains("exact_apple_markdown")));
        }
    }
}

#[test]
fn only_a_dialog_with_popover_selects_modal_state() {
    use crate::build::{core_product::Selected, swift_link, BuildAction};
    let app = crate::root().join("apps/hello");
    for (tag, selected) in [("column", false), ("dialog", true)] {
        let source = format!("component App:\n  view:\n    {tag} popover=\"manual\" id=\"panel\":\n      text \"Review\"\n");
        let plan = contract::compile(&source).unwrap();
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        let (_, _, args) = archive.recipe("out", "aarch64-apple-ios", "rust-native", "session");
        let mut own = Selected::of(&BuildAction::Link);
        own.configure_plan_providers(&plan, &serde_json::Value::Null, (false, false, false))
            .unwrap();
        let mut sources = Vec::new();
        swift_link::select_opt_in_hosts(&plan, &app, false, false, false, &mut sources, &own)
            .unwrap();
        assert_eq!(
            sources.iter().any(|p| p.ends_with("ModalPanels.swift")),
            selected,
            "{tag}"
        );
        for flag in ["exact_popovers", "-modal-panels"] {
            assert_eq!(
                args.iter().any(|arg| arg.contains(flag)),
                selected,
                "{tag} {flag}"
            );
        }
    }
}

#[test]
fn popover_side_selects_the_session_publisher() {
    let named = r#"position-anchor="--word""#;
    for (area, selected) in [
        ("", false),
        (r#"position-area="right""#, true),
        (named, true),
    ] {
        let plan = crate::build::scene_headers::panel(area);
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        let (_, _, args) = archive.recipe("out", "aarch64-apple-ios", "rust-native", "session");
        assert_eq!(
            args.iter().any(|arg| arg.contains("exact_popover_side")),
            selected
        );
        assert_eq!(
            args.iter().any(|arg| arg.ends_with("-popover-side")),
            selected && area != named
        );
        for part in ["exact_popover_anchor", "-popover-side-popover-anchor"] {
            assert_eq!(
                args.iter().any(|arg| arg.contains(part)),
                area == named,
                "{part}"
            );
        }
    }
}

#[test]
fn a_named_menu_links_its_anchor_but_a_side_alone_needs_no_code() {
    let source = r#"component App:
  state saved = false
  action save:
    saved = true
  view:
    column:
      button "Actions" anchor-name="--actions" popovertarget="actions"
      column id="actions" popover="auto" role="menu" position-anchor="--actions" position-area="right span-bottom":
        button "Save" press=save popovertarget="actions" popovertargetaction="hide"
"#;
    let named = contract::compile(source).unwrap();
    let warnings = crate::admit::menu_warnings(&named);
    assert_eq!(warnings.len(), 1);
    assert!(warnings[0].1.contains("position-area"));
    let row = contract::compile(&source.replace(
        r#"button "Actions" anchor-name="--actions" popovertarget"#,
        r#"row anchor-name="--actions" contextmenu=save contextPopover"#,
    ))
    .unwrap();
    assert!(crate::admit::menu_warnings(&row)
        .iter()
        .any(|(_, text)| text.contains("position-anchor")));
    assert!(!crate::selection::popover_anchor(&row));
    assert!(!crate::selection::popover_side(&row));
    assert!(crate::selection::popover_anchor(&named));
    assert!(crate::selection::popover_side(&named));
    // The engine refuses a plan with a side that its links lack.
    let links = exact_core_link::emit_uikit(&named, false, false, true, false).unwrap();
    assert!(links.contains("PaintOp::popover_side"));
    let menu = contract::compile(&source.replace(r#"position-anchor="--actions""#, "")).unwrap();
    assert!(!crate::selection::popover_side(&menu));
    assert!(!crate::selection::popover_anchor(&menu));
    let links = exact_core_link::emit_uikit(&menu, false, false, true, false).unwrap();
    assert!(!links.contains("PaintOp::popover_side"));
}

#[test]
fn share_handler_has_its_own_archive_and_device_size_flags() {
    for (target, shipping) in [
        ("aarch64-apple-ios", true),
        ("aarch64-apple-ios-sim", false),
    ] {
        let (_, _, args) =
            SessionArchive::default().recipe("private", target, "rust-share", "session");
        assert!(args
            .windows(2)
            .any(|w| w == ["--target-dir", "private/rust-share"]));
        assert!(args
            .windows(2)
            .any(|w| w == ["--features", "share-handler"]));
        assert_eq!(args.iter().any(|arg| arg.contains("mergefunc")), shipping);
    }
}

#[test]
fn pointer_and_context_handlers_link_only_what_the_app_reads() {
    use crate::build::{swift_hooks::SwiftHooks, swift_link::context_sources};
    let link = "link \"Item\" href=\"/\" contextmenu=run contextPopover=\"menu\"\n      column id=\"menu\" popover=\"auto\" role=\"menu\":\n        button \"Save\" press=save";
    for (event, view, expected) in [
        (
            "",
            "text \"Some text\" contextmenu=run",
            &["ContextClick"][..],
        ),
        ("", link, &[]),
        ("", "box pointercancel=run", &["PointerInput"]),
        ("", "text \"Some text\"", &[]),
        (
            "e: PointerEvent",
            "text \"Some text\" contextmenu=run",
            &["ContextClick", "CharacterRange", "TextSelectionLayout"],
        ),
        (
            "e: PointerEvent",
            link,
            &["ContextClick", "CharacterRange", "TextSelectionLayout"],
        ),
    ] {
        let read = if event.is_empty() {
            "1"
        } else {
            "e.characterRange?.start ?? -1"
        };
        let plan = contract::compile(&format!(
            "routes nav:\n  home \"/\"\n\ncomponent App:\n  state start = 0\n  action run({event}):\n    start = {read}\n  action save:\n    start = 2\n  view:\n    column:\n      text `${{start}}`\n      {view}\n"
        ))
        .unwrap();
        let events = crate::selection::context_events(&plan);
        let pointer_events = exact_core_plan::pointer_events(&plan);
        let archive = SessionArchive::for_plan(&plan, false, None);
        assert_eq!(
            archive.is_some_and(|archive| archive.context_events),
            events
        );
        assert_eq!(
            archive.is_some_and(|archive| archive.pointer_events),
            pointer_events
        );
        let hooks = SwiftHooks {
            pointer_events,
            context_events: events,
            ..Default::default()
        };
        let mut sources = Vec::new();
        assert_eq!(hooks.needs_native_hints(&plan), events || pointer_events);
        context_sources(&mut sources, &hooks, plan.names_character(), false);
        let names: Vec<_> = sources
            .iter()
            .map(|path| path.file_stem().unwrap().to_str().unwrap())
            .collect();
        assert_eq!(names, expected, "{view}");
    }
}

#[test]
fn only_reading_the_sample_list_links_the_touch_history() {
    use crate::build::{
        core_product::{registered_product, Own, Selected},
        swift_hooks::SwiftHooks,
        swift_link::context_sources,
    };
    for (event, field, samples) in [
        ("pointermove", "offsetX", false),
        ("pointermove", "samples.length", true),
        ("contextmenu", "offsetX", false),
        ("contextmenu", "samples.length", true),
    ] {
        let plan = contract::compile(&format!(
            "component Pad:\n  state n = 0\n  action read(e: PointerEvent):\n    n = e.{field}\n  view:\n    view {event}=read\n"
        )).unwrap();
        let mut hooks = SwiftHooks::default();
        hooks.select_plan_readers(&plan, &Selected::default(), false);
        let mut files = Vec::new();
        context_sources(&mut files, &hooks, false, false);
        let moves = event == "pointermove";
        assert_eq!(
            files
                .iter()
                .any(|p| p.ends_with("swift/PointerInput.swift")),
            moves
        );
        assert_eq!(
            files
                .iter()
                .any(|p| p.ends_with("pointer/PointerSamples.swift")),
            moves && samples
        );
        let core = registered_product(&plan, Own::Core, true, true);
        let flags = core.config.product_rustflags();
        assert_eq!(
            flags.contains(&"exact_pointer_samples"),
            samples,
            "{event} {field}"
        );
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap();
        let (_, _, args) = archive.recipe("out", "aarch64-apple-ios", "rust-native", "session");
        assert_eq!(
            args.iter().any(|arg| arg.contains("exact_pointer_samples")),
            samples
        );
    }
}

#[test]
fn only_an_action_that_reads_the_other_element_links_the_focus_pairs() {
    for (read, linked) in [
        ("e.target", false),
        ("e.relatedTarget ?? \"\"", true),
        ("e.within ? \"in\" : \"out\"", true),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state last = ""
  action left(e: FocusEvent):
    last = {read}
  view:
    column focusout=left:
      input id="name" aria-label="Name"
"#
        ))
        .unwrap();
        let bindings = crate::build::native_session::Host::default()
            .field()
            .native_hints()
            .accessibility()
            .command_drain()
            .emit(&plan)
            .unwrap();
        let path = crate::root().join("apple/focus/FocusPairs.swift");
        assert_eq!(bindings.required_sources.contains(&path), linked, "{read}");
        assert_eq!(
            bindings.required_cfgs.contains(&"exact_focus_pairs"),
            linked,
            "{read}"
        );
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        for catalogue in ["rust-native", "rust-admission"] {
            let (_, _, args) = archive.recipe("out", "aarch64-apple-ios", catalogue, "session");
            let flagged = args.iter().any(|arg| arg.contains("exact_focus_pairs"));
            assert_eq!(flagged, linked, "{read}");
        }
    }
}

#[test]
fn focus_listener_selects_a_session_archive() {
    for (source, listens) in [
        ("component App:\n  view:\n    text \"Page\"\n", false),
        (
            include_str!("../../tests/accessibility/access-focus.contract"),
            true,
        ),
    ] {
        let plan = contract::compile(source).unwrap();
        let archive = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        for catalogue in ["rust-native", "rust-admission"] {
            let (_, _, args) = archive.recipe("out", "aarch64-apple-ios", catalogue, "session");
            assert_eq!(
                args.iter().any(|a| a.contains("exact_access_focus")),
                listens
            );
        }
    }
}

#[test]
fn inactive_row_skips_context_menu_actions() {
    let plan = contract::compile(
        r#"component App:
  state shown = false
  action toggle:
    shown = !shown
  view:
    column:
      if shown:
        row contextmenu=toggle contextPopover="actions"
      button "Show" press=toggle
"#,
    )
    .unwrap();
    assert!(crate::selection::context_menu_actions(&plan));
    let mut builder = exact_plan::builder::PlanBuilder::from_plan(plan);
    let ty = builder.primitive(exact_plan::TypeKind::Bool);
    let body = builder.constant(&exact_plan::Value::Bool(false));
    let guard = builder.derive("#app-data-guard-false", ty, body);
    let mut asm = exact_plan::asm::Asm::new();
    asm.load_derive(guard);
    let code = builder.code(asm);
    let mut fixed = builder.finish().unwrap();
    fixed.regions[0].subject = code;
    fixed.validate().unwrap();
    assert!(!crate::selection::context_menu_actions(&fixed));
}
