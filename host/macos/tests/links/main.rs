//! Which optional Swift parts a plan links into the Mac host. The suites share one binary
//! because each test binary links the whole compiler.
mod geometry_observers;
mod hidden_views;
mod motion_admission;
mod page_zoom;
mod popover_commands;
mod settings;
mod text_commands;
mod updates;
mod video_controls;
mod wheel_history;

#[test]
fn only_bound_lists_link_selection_and_mouse_modifiers() {
    use exact_macos::build::{emit_links, preview_recipe_args};
    let config = exact_macos::MacosAppConfig::defaults_for("List");
    for bind in [
        "",
        " keep-mounted=[1]",
        " bind=selected",
        " bind=selected delete=ask",
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state selected: number[] = []
  action ask:
    selected = []
  view:
    list virtualized=true{bind} height=120:
      for i in [0, 1, 2] key=i:
        button "Select" height=40
"#
        ))
        .unwrap();
        let (selected, args) = preview_recipe_args(&plan, &config, true).unwrap();
        let bound = bind.contains("bind=");
        assert_eq!(
            args.iter().any(|a| a.contains("exact_list_pins")),
            bind.contains("keep-mounted")
        );
        assert_eq!(
            args.iter().any(|a| a.contains("exact_list_selection")),
            bound
        );
        let (_, swift) = emit_links(&selected);
        assert!(swift.contains(&format!("let macMouseValues: Bool = {bound}")));
        // The rows already have a selected state, so `delete` links no more than its menu item.
        assert_eq!(swift.contains("let macChoiceMask"), bound);
        let deletes = bind.contains("delete");
        assert_eq!(swift.contains(r#"macMenuTitle("Delete")"#), deletes);
    }
}

#[test]
fn a_release_reads_the_back_control_that_a_page_names() {
    use exact_macos::build::{emit_links, preview_recipe_args};
    let config = exact_macos::MacosAppConfig::defaults_for("Back");
    for (back, read) in [(r#" navigationBack="back""#, true), ("", false)] {
        let plan = contract::compile(&format!(
            r#"routes nav:
  list "/":
    note "/note"
component App:
  action back:
    nav = back(nav)
  view:
    main navigationKey=`${{top(nav).id}}`{back}:
      button "Back" id="back" press=back
"#
        ))
        .unwrap();
        let (selected, _) = preview_recipe_args(&plan, &config, true).unwrap();
        let (header, _) = emit_links(&selected);
        assert_eq!(header.contains("_back_guards("), read);
    }
}

#[test]
fn a_context_menu_measures_its_event_only_for_an_action_that_takes_it() {
    use exact_macos::build::{emit_links, preview_recipe_args};
    let config = exact_macos::MacosAppConfig::defaults_for("Menu");
    for (event, read, taken) in [("", "1", false), ("(e: PointerEvent)", "e.offsetX", true)] {
        let plan = contract::compile(&format!(
            "component App:\n  state x = 0\n  action inspect{event}:\n    x = {read}\n  view:\n    column contextmenu=inspect:\n      text x.toString()\n"
        ))
        .unwrap();
        let (selected, _) = preview_recipe_args(&plan, &config, true).unwrap();
        let (_, swift) = emit_links(&selected);
        assert!(swift.contains(&format!("let macContextEvents: Bool = {taken}")));
    }
}

#[test]
fn an_app_links_the_text_menu_and_the_character_test_only_when_it_uses_them() {
    use exact_macos::build::{emit_links, preview_recipe_args};
    let config = exact_macos::MacosAppConfig::defaults_for("Menu");
    for (read, on_box, on_text, characters, text_menu) in [
        ("e.offsetX", "contextmenu=inspect", "", false, false),
        (
            "e.offsetX",
            "",
            "user-select=\"text\" contextmenu=inspect",
            false,
            false,
        ),
        // The engine shapes this app's text, and shaped text has no menu of its own.
        (
            "e.offsetX",
            "",
            "text-wrap-style=\"balance\" user-select=\"text\" contextmenu=inspect",
            false,
            true,
        ),
        ("e.offsetX", "", "contextmenu=inspect", false, true),
        (
            "e.characterRange?.start ?? -1",
            "",
            "contextmenu=inspect",
            true,
            true,
        ),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state x = 0\n  action inspect(e: PointerEvent):\n    x = {read}\n  view:\n    column {on_box}:\n      text x.toString() {on_text}\n"
        ))
        .unwrap();
        let (selected, _) = preview_recipe_args(&plan, &config, true).unwrap();
        let (_, swift) = emit_links(&selected);
        assert_eq!(
            !swift.contains("func macCharacterRange("),
            characters,
            "{read} {on_text}"
        );
        assert_eq!(
            swift.contains("text.frame.contains(point)"),
            text_menu,
            "{on_text}"
        );
    }
}

#[test]
fn pointer_samples_only_grow_for_an_action_that_reads_movement() {
    use exact_macos::build::{emit_links, preview_recipe_args};
    let config = exact_macos::MacosAppConfig::defaults_for("Pad");
    for (read, facts, moves) in [
        ("e.clientX", false, false),
        ("e.width", true, false),
        ("e.movementY", true, true),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state x = 0
  action move(e: PointerEvent):
    x = {read}
  view:
    view width=100 height=100 pointermove=move
"#
        ))
        .unwrap();
        let (selected, args) = preview_recipe_args(&plan, &config, true).unwrap();
        assert_eq!(args.iter().any(|a| a.contains("exact_event_facts")), facts);
        let (_, swift) = emit_links(&selected);
        assert!(swift.contains(&format!("let macPointerMovement: Bool = {moves}")));
        assert_eq!(
            swift.contains("struct MacMovement { var previous: NSPoint? }"),
            moves
        );
        assert!(swift.contains("let macPointerTarget: Bool = false"));
        assert!(swift.contains("let macKeyTarget: Bool = false"));
        assert!(swift.contains("let macPointerCaps: Bool = false"));
    }
}

#[test]
fn only_an_action_that_reads_the_other_element_links_the_focus_pairs() {
    use exact_macos::build::{emit_links, preview_recipe_args};
    let config = exact_macos::MacosAppConfig::defaults_for("Form");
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
    input blur=left aria-label="Name"
"#
        ))
        .unwrap();
        let (selected, args) = preview_recipe_args(&plan, &config, true).unwrap();
        let flagged = |flag| args.iter().any(|arg| arg.contains(flag));
        assert_eq!(flagged("exact_focus_pairs"), linked, "{read}");
        // A field reports its own editing. Only a pair needs the elements around it.
        assert_eq!(flagged("exact_mac_focus"), linked, "{read}");
        let (_, swift) = emit_links(&selected);
        assert!(swift.contains(&format!("let macFocusPairs: Bool = {linked}")));
    }
}

#[test]
fn palette_code_requires_grouped_radio_choices() {
    use exact_macos::build::{emit_links, preview_recipe_args};
    let config = exact_macos::MacosAppConfig::defaults_for("Menu");
    let source = include_str!("../menus/status.contract");
    for (role, expected) in [("menuitemradio", true), ("menuitemcheckbox", false)] {
        let plan = contract::compile(&source.replace("menuitemradio", role)).unwrap();
        let (selected, _) = preview_recipe_args(&plan, &config, true).unwrap();
        let (_, swift) = emit_links(&selected);
        assert_eq!(
            swift.contains("palette.presentationStyle = .palette"),
            expected
        );
    }
}
