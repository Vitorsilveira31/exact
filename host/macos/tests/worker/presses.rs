use super::*;

#[test]
fn only_worker_windows_with_test_ids_link_the_dropped_press_count() {
    let config = MacosAppConfig::defaults_for("Bursts");
    for (id, release, linked) in [
        (r#" testId="go""#, true, true),
        (r#" testId="go""#, false, false),
        ("", true, false),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state n = 0
  action go:
    n = n + 1
  view:
    column width="100%" height="100%":
      button press=go{id}:
        text `Go ${{n}}`
      list virtualized=true width="100%" height=200:
        for i in range(40) key=i:
          row width="100%" height=40:
            text `Row ${{i}}`
"#
        ))
        .unwrap();
        let selected = select_for_plan(&plan, &config, release);
        assert_eq!(selected.worker_engine, release);
        // The archive exports the count only with native inputs.
        assert!(selected.native_hints);
        let (header, swift) = emit_links(&selected);
        for source in [header, swift] {
            assert_eq!(source.contains("exact_worker_take_dropped_presses"), linked);
        }
    }
}

#[test]
fn return_presses_links_the_default_only_for_a_marked_header() {
    let config = MacosAppConfig::defaults_for("Editor");
    let editor = include_str!("../../../../apps/apple-navigation/sheet-editor/app.contract");
    let plain = editor.replace(r#" -exact-return-presses="default""#, "");
    let default = r#" -exact-return-presses="default""#;
    let role = editor.replace(default, r#" -exact-button-role="confirm""#);
    for (source, enabled) in [(editor, true), (&role, true), (&plain, false)] {
        let plan = contract::compile(source).unwrap();
        let selected = select_for_plan(&plan, &config, true);
        let (_, swift) = emit_links(&selected);
        assert_eq!(selected.archive_plan.header_default, enabled);
        assert_eq!(swift.contains("SwiftUI.framework"), enabled);
        assert!(!selected.return_presses && !selected.alert_default);
        assert_eq!(swift.contains("window.defaultButtonCell = cell"), enabled);
    }
}

#[test]
fn return_presses_links_only_for_plans_with_a_policy() {
    let config = MacosAppConfig::defaults_for("Keys");
    let rename = include_str!("../mail/rename.contract");
    let header = rename.replace("column:", "header:");
    for source in [
        rename,
        &header,
        &format!("routes nav:\n  home \"/\"\n{header}"),
    ] {
        let prompt = contract::compile(source).unwrap();
        let selected = select_for_plan(&prompt, &config, true);
        assert!(selected.alert_default && !selected.archive_plan.header_default);
        assert!(!emit_links(&selected).1.contains("row.flags >> 2"));
    }

    for (attr, policy) in [
        ("", false),
        ("tabindex=1", false),
        (r#"-exact-return-presses="none""#, true),
        (r#"-exact-return-presses="descendants""#, true),
        (
            r#"-exact-return-presses=(first ? "none" : "descendants")"#,
            true,
        ),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state first = true\n  view:\n    column {attr}:\n      button:\n        text \"Go\"\n"
        ))
        .unwrap();
        let selected = select_for_plan(&plan, &config, true);
        let (_, swift) = emit_links(&selected);
        assert_eq!(swift.contains("row.flags >> 2"), policy, "{attr}");
        assert!(!policy || selected.native_hints);
        exact_core_link::emit_appkit(&plan, false, false, selected.native_hints, false)
            .unwrap_or_else(|error| panic!("{attr}: {error}"));
    }
}

#[test]
fn only_a_press_with_a_trailing_mouse_record_selects_mouse_delivery() {
    let config = MacosAppConfig::defaults_for("Choice");
    let source = r#"component App:
  state chosen = "no"
  action pick(id: string, e: MouseEvent):
    chosen = id + (e.metaKey ? "M" : "") + (e.shiftKey ? "S" : "") + (e.ctrlKey ? "C" : "") + (e.altKey ? "A" : "") + e.clientX.toString() + "/" + e.clientY.toString()
  action plain(id: string):
    chosen = id
  view:
    column:
      Choice(id="one", choose=pick)
      Choice(id="two", choose=plain)
      text chosen
component Choice(id: string, choose: action):
  view:
    button "Pick" press=choose(id) testId=id
"#;
    for tier in [
        contract::ComponentTier::Inline,
        contract::ComponentTier::Frames,
    ] {
        for wants in [false, true] {
            let src = source.replace(
                "choose=pick",
                if wants { "choose=pick" } else { "choose=plain" },
            );
            let plan = contract::compile_at_tier(&src, tier).unwrap();
            let selected = select_for_plan(&plan, &config, true);
            let (_, swift) = emit_links(&selected);
            let activation = "SceneNativeEvent.activate.rawValue";
            assert_eq!(swift.contains("macMouseActivation: UInt32? = nil"), !wants);
            assert_eq!(swift.contains(activation), wants);
            assert!(!include_str!("../../swift/Input.swift").contains(activation));
            if wants {
                assert!(selected.native_hints && selected.captured.is_some_and(|c| c.shown));
            }
        }
    }
}
