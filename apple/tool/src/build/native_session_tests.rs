use super::Host;

macro_rules! methods {
    ($($method:ident)+) => {
        const METHODS: &[&str] = &[$(stringify!($method)),+];

        /// The full host without the named method.
        fn host_without(name: &str) -> Host {
            let mut host = Host::default();
            $(if stringify!($method) != name {
                host = host.$method();
            })+
            host
        }
    };
}

methods! {
    appearance heading text_styles typography button field padded_fields spaced_fields field_input field_keys
    textarea growing_textarea native_hints images material box_shadow transform hover
    visual_effects test_identifiers scene_content accessibility row_recycle scroll scroll_touch
    viewport fold_env clock alerts apple_backdrop gestures gesture_commits layout_pan command_drain reports
    navigation
}

const ALERT: &str = r#"column(id="warn", popover="auto", role="alertdialog"):
      text "A"
      button "Close" press=go popovertarget="warn" popovertargetaction="hide""#;

fn plan(view: &str) -> exact_plan::Plan {
    let when = |word, source| if view.contains(word) { source } else { "" };
    let routes = when("nav", "routes nav:\n  tab home \"/\"\n");
    let viewport = when("vp.", "resource vp = exactViewport() as shape Viewport");
    let find = when(
        "=find",
        "action find:\n    selectText(\"a\")\n    setRangeText(\"a\", \"New\")",
    );
    let source = format!(
        r#"type Viewport = {{ safeAreaTop: number, keyboardHeight: number }}
{routes}component App:
  state text = ""
  state open = false
  state x = 0
  {viewport}
  action edit(next: string):
    text = next
  action go:
    text = "Done"
  action over(hovered: bool):
    open = hovered
  action shift(dx: number, dy: number):
    x = x + dx
  {find}
  view:
    {view}
"#
    );
    contract::compile(&source).unwrap_or_else(|error| panic!("{view}: {error}"))
}

/// Each method that the refusal names, with what it says to add.
fn refusals(host: Host, plan: &exact_plan::Plan) -> Vec<(String, String)> {
    let error = host.emit(plan).err().map(|error| error.to_string());
    let line = |line: &str| {
        let (method, link) = line.split_once("() and add ").unwrap();
        let method = method.split_whitespace().next_back().unwrap();
        (method.to_owned(), link.trim_end_matches('.').to_owned())
    };
    error.iter().flat_map(|e| e.lines()).map(line).collect()
}

#[test]
fn embedded_number_fields_select_the_sign_key_and_its_archive_hint_together() {
    for (kind, number) in [("text", false), ("number", true)] {
        let view = format!(r#"input type="{kind}" submit=go aria-label="Amount""#);
        let bindings = host_without("").emit(&plan(&view)).unwrap();
        let links = |file: &str| bindings.required_sources.iter().any(|p| p.ends_with(file));
        assert!(links("FieldAccessory.swift"));
        assert_eq!(links("NumberSign.swift"), number);
        assert_eq!(
            bindings.required_cfgs.contains(&"exact_number_field"),
            number
        );
    }
}

#[test]
fn only_wrapping_inputs_request_the_axis_from_the_embedded_archive() {
    for (field, vertical) in [
        (
            r#"input -exact-text-axis="vertical" field-sizing="content""#,
            true,
        ),
        (r#"textarea field-sizing="content""#, false),
    ] {
        let plan = plan(&format!(r#"{field} bind=text aria-label="Address""#));
        let bindings = host_without("").emit(&plan).unwrap();
        assert_eq!(
            bindings.required_cfgs.contains(&"exact_vertical_input"),
            vertical
        );
    }
}

#[test]
fn a_wrapping_input_needs_no_single_line_editor() {
    use crate::selection::{appkit::uses_shared_editor, bare_field, spaced_field};
    let metrics = |view: &str| {
        let plan = plan(view);
        (
            spaced_field(&plan),
            bare_field(&plan),
            uses_shared_editor(&plan),
        )
    };
    let input = r#"input aria-label="Address" letter-spacing=2 appearance="none" outline="none""#;
    assert_eq!(metrics(input), (true, true, true));
    assert_eq!(
        metrics(&format!(
            r#"{input} -exact-text-axis="vertical" field-sizing="content""#
        )),
        (false, false, false)
    );
}

#[test]
fn letter_spacing_links_only_the_editor_that_draws_it() {
    use crate::selection::{growing_textarea, spaced_field};
    for (view, editors) in [
        (r#"input aria-label="Code""#, (false, false)),
        (r#"input aria-label="Code" letter-spacing=2"#, (true, false)),
        (
            r#"textarea aria-label="Note" letter-spacing=2"#,
            (false, true),
        ),
        // A named font can have a line gap, which the control's own lines leave out.
        (
            r#"textarea aria-label="Note" font-family="Georgia, serif""#,
            (false, true),
        ),
        // A control takes no spacing from its parents.
        (
            "column letter-spacing=2:\n      input aria-label=\"Code\"",
            (false, false),
        ),
    ] {
        let plan = plan(view);
        assert_eq!(
            (spaced_field(&plan), growing_textarea(&plan)),
            editors,
            "{view}"
        );
    }
}

#[test]
fn only_a_plan_that_cuts_a_line_in_its_middle_links_the_cut() {
    for (cut, linked) in [("ellipsis", false), ("-exact-middle", true)] {
        let view = format!(
            r#"text "lesson-01.pdf" white-space="nowrap" overflow="hidden" text-overflow="{cut}""#
        );
        let swift = host_without("").emit(&plan(&view)).unwrap().swift;
        assert_eq!(swift.contains("func cutsMiddle("), linked, "{cut}");
    }
}

#[test]
fn only_a_style_that_reads_the_display_corner_links_the_probe() {
    for (style, linked) in [
        (r#"border-radius=9"#, false),
        (
            r#"border-radius="env(-exact-display-corner-radius, 0px)""#,
            true,
        ),
        (r#"width="env(-exact-display-corner-radius, 9px)""#, true),
    ] {
        let plan = plan(&format!("column {style}"));
        assert!(!crate::selection::fold_env(&plan), "{style}");
        let bindings = host_without("fold_env").emit(&plan).unwrap();
        assert_eq!(
            bindings.swift.contains("disposeDisplayCorner(host)"),
            linked
        );
        let files = bindings.required_sources;
        assert_eq!(
            files.iter().any(|p| p.ends_with("DisplayCorner.swift")),
            linked,
            "{style}"
        );
        if linked {
            assert!(refusals(host_without("viewport"), &plan)
                .iter()
                .any(|(method, _)| method == "viewport"));
        }
    }
}

#[test]
fn only_a_plan_with_room_between_lines_links_it() {
    for (height, linked) in [("1.5", false), ("\"-exact-gap(4px)\"", true)] {
        let plan = plan(&format!("text \"One\" line-height={height}"));
        let mut sources = Vec::new();
        super::super::swift_link::text_sources(&mut sources, true, true, &plan, None);
        for files in [
            sources,
            host_without("").emit(&plan).unwrap().required_sources,
        ] {
            let room = files.iter().any(|path| path.ends_with("LineRoom.swift"));
            assert_eq!(room, linked, "{height}: {files:?}");
        }
    }
}

#[test]
fn only_a_plan_with_type_options_links_them() {
    for (style, options, variants) in [
        ("font-variant-numeric=\"tabular-nums\"", false, false),
        ("font-variant-caps=\"small-caps\"", true, false),
        ("-exact-allows-tightening=\"true\"", true, false),
        ("-exact-symbol-variant=\"fill\"", false, true),
    ] {
        let swift = host_without("")
            .emit(&plan(&format!("text \"One\" {style}")))
            .unwrap()
            .swift;
        assert_eq!(
            swift.contains("kLowerCaseSmallCapsSelector"),
            options,
            "{style}"
        );
        assert_eq!(
            swift.contains("name.hasSuffix(\"+fill\")"),
            variants,
            "{style}"
        );
    }
}

/// An update can bring a value to an app that takes updates.
#[test]
fn an_app_that_takes_updates_links_the_values_of_a_text() {
    for reloadable in [false, true] {
        let mut hosts = super::super::swift_link::select_opt_in_hosts(
            &plan("text \"01.pdf\""),
            &super::super::root().join("apps/hello"),
            false,
            false,
            reloadable,
            &mut Vec::new(),
            &super::super::core_product::Selected::of(&super::super::BuildAction::Link),
        )
        .unwrap();
        assert_eq!(hosts.middle_ellipsis, reloadable);
        (hosts.worker_engine, hosts.typography) = (true, true);
        let mut swift = String::new();
        hosts.emit(&mut swift);
        assert_eq!(swift.contains("func workerLineRoom("), reloadable);
    }
}

#[test]
fn seeded_each_missing_need_is_refused_by_name() {
    let views = [
        (
            "appearance",
            r##"column background-color="#ff0000":
      text "A""##,
        ),
        ("heading", r#"text "Title" role="heading""#),
        ("text_styles", r#"text "A" font-size=20"#),
        ("typography", r#"text "A" letter-spacing=2"#),
        ("button", r#"button "Save""#),
        ("field", r#"input aria-label="Name" submit=go"#),
        ("padded_fields", r#"input aria-label="Name" padding=8"#),
        (
            "spaced_fields",
            r#"input aria-label="Code" letter-spacing=2"#,
        ),
        (
            "field_input",
            r#"input aria-label="Name" value=text input=edit"#,
        ),
        (
            "field_keys",
            r#"column keydown=edit:
      text "A""#,
        ),
        ("textarea", r#"textarea aria-label="Note""#),
        (
            "growing_textarea",
            r#"textarea aria-label="Note" field-sizing="content""#,
        ),
        (
            "native_hints",
            r#"input aria-label="Code" value=text input=edit maxlength=4"#,
        ),
        ("images", r#"image "a.png" width=8 height=8"#),
        (
            "material",
            r#"column backgroundMaterial="regular":
      text "A""#,
        ),
        (
            "box_shadow",
            r#"column box-shadow="0 1px 2px black":
      text "A""#,
        ),
        (
            "transform",
            r#"column rotate="4deg":
      text "A""#,
        ),
        (
            "hover",
            r#"column hover=over:
      text "A""#,
        ),
        ("visual_effects", r#"text "A" opacity=0.6"#),
        ("test_identifiers", r#"text "A" testId="a""#),
        ("scene_content", ALERT),
        (
            "accessibility",
            r#"column role="status":
      text "A""#,
        ),
        (
            "row_recycle",
            r#"list height=200:
      for i in range(40) key=i:
        text "A""#,
        ),
        (
            "scroll",
            r#"scroll height=80:
      text "A""#,
        ),
        (
            "scroll_touch",
            r#"scroll height=80:
      button "Save""#,
        ),
        ("viewport", r#"text vp.safeAreaTop.toString()"#),
        ("fold_env", r#"text vp.keyboardHeight.toString()"#),
        (
            "clock",
            r#"column rotate=(open ? "4deg" : "0deg") transition="rotate 1s":
      text "A""#,
        ),
        ("alerts", ALERT),
        (
            "apple_backdrop",
            r#"dialog aria-label="Edit":
      ::backdrop:
        background-color="red"
      text "A""#,
        ),
        (
            "gestures",
            r#"column gesture="pan(x)":
      text "A""#,
        ),
        (
            "gesture_commits",
            r#"column gesture="long-press" longpress=go:
      text "A""#,
        ),
        (
            "layout_pan",
            r#"column pan=shift:
      text "A""#,
        ),
        (
            "command_drain",
            r#"column:
      input id="a" aria-label="A"
      button "Find" press=find"#,
        ),
        (
            "reports",
            r#"list height=200:
      for i in range(40) key=i:
        text "A""#,
        ),
        (
            "navigation",
            r#"column:
      for entry in stack(nav) key=entry.id:
        text entry.name"#,
        ),
    ];
    assert_eq!(views.map(|(method, _)| method), METHODS);
    for (method, view) in views {
        let plan = plan(view);
        let missing = refusals(host_without(method), &plan);
        assert_eq!(missing.len(), 1, "{method}: {missing:?}");
        assert_eq!(missing[0].0, method);
        let full = host_without("").emit(&plan).unwrap();
        // The message names a file that exists, and the define that the full host returns.
        for word in missing[0].1.split_whitespace() {
            if word.ends_with(".swift") {
                assert!(crate::root().join(word).is_file(), "{method}: {word}");
            } else if word.len() > 1 && !word.contains(|c: char| c.is_lowercase()) {
                let flags = &full.required_flags;
                assert!(flags.iter().any(|f| f == word), "{method}: {word}");
            }
        }
        let mut files = full.required_sources;
        assert!(files.iter().all(|file| file.is_file()), "{files:?}");
        let count = files.len();
        files.sort();
        files.dedup();
        assert_eq!(files.len(), count, "{method} repeats a file");
    }
}

#[test]
fn seeded_a_presenter_without_its_companion_is_refused_by_name() {
    let plain = plan("text \"Ready\"");
    assert!(Host::default().emit(&plain).is_ok());
    for (host, companions) in [
        (Host::default().hover(), &["appearance", "native_hints"][..]),
        (Host::default().field_input(), &["field"]),
        (Host::default().field_keys(), &["native_hints"]),
        (Host::default().growing_textarea(), &["field", "textarea"]),
        (Host::default().padded_fields(), &["field", "native_hints"]),
        (Host::default().gestures(), &["appearance", "native_hints"]),
        (
            Host::default().gesture_commits(),
            &["appearance", "native_hints", "gestures"],
        ),
        (
            Host::default().layout_pan(),
            &["appearance", "native_hints", "transform"],
        ),
        (Host::default().scroll_touch(), &["scroll"]),
        (
            Host::default().alerts(),
            &["native_hints", "scene_content", "accessibility"],
        ),
        (
            Host::default().apple_backdrop(),
            &[
                "appearance",
                "native_hints",
                "scene_content",
                "accessibility",
                "alerts",
            ],
        ),
    ] {
        let named = refusals(host, &plain).into_iter().map(|(method, _)| method);
        assert_eq!(named.collect::<Vec<_>>(), companions);
    }
}

#[test]
fn only_field_hosts_link_keyboard_dismissal_on_removal() {
    for (host, view, linked) in [
        (Host::default(), r#"text "Ready""#, false),
        (
            Host::default().field().native_hints().command_drain(),
            r#"input aria-label="Name""#,
            true,
        ),
    ] {
        let files = host.emit(&plan(view)).unwrap().required_sources;
        assert_eq!(
            files
                .iter()
                .any(|file| file.ends_with("keyboard/LeavingField.swift")),
            linked
        );
    }
}

#[test]
fn seeded_a_field_without_submit_keeps_the_delivery_stubs() {
    let plan = plan("input aria-label=\"Name\" value=text input=edit");
    let field = || Host::default().field().field_input().command_drain();
    let bindings = field().emit(&plan).unwrap();
    for name in [
        "let exact_session_field_edit_queued",
        "func discardFieldDraft<",
        "func rememberFieldDelivery(",
        "func settleFieldDelivery(",
        "func clearRecycledFieldSubmit(",
    ] {
        assert_eq!(bindings.swift.matches(name).count(), 1, "{name}");
    }
    assert!(!bindings.swift.contains("postFieldSubmit"));
}

#[test]
fn seeded_button_hosts_link_the_configuration_and_read_overrides_with_native_hints() {
    for (attrs, enabled) in [("", false), (" destructive=true", true)] {
        let app = plan(&format!("button \"Save\"{attrs}"));
        let b = Host::default()
            .button()
            .heading()
            .native_hints()
            .emit(&app)
            .unwrap();
        assert_eq!(b.swift.contains("button.role ="), enabled);
        assert_eq!(
            b.required_cfgs
                .iter()
                .any(|v| *v == "exact_destructive_button"),
            enabled
        );
    }
    let plan = plan("button \"Save\"");
    let config = crate::root().join("apple/glass/ButtonConfiguration.swift");
    let button = || Host::default().button().heading();
    for (host, face) in [(button(), false), (button().native_hints(), true)] {
        let b = host.emit(&plan).unwrap();
        assert!(b.required_sources.contains(&config));
        assert_eq!(b.swift.contains("func sceneButtonFace("), face);
    }
}

#[test]
fn seeded_button_hosts_link_only_titles_that_can_shrink() {
    let fit = crate::root().join("apple/glass/ButtonFit.swift");
    for (value, linked) in [
        ("shrink 75%", true),
        ("shrink 100%", false),
        ("none", false),
    ] {
        let plan = plan(&format!(
            r#"button "Save" buttonStyle="bordered" white-space="nowrap" text-fit="{value}""#
        ));
        let sources = host_without("").emit(&plan).unwrap().required_sources;
        assert_eq!(sources.contains(&fit), linked, "{value}");
    }
}

#[test]
fn a_button_with_press_facts_needs_the_touch_sample_and_native_input() {
    let plan = contract::compile(
        r#"component App:
  state source = ""
  action save(e: MouseEvent):
    source = e.getModifierState("CapsLock") ? e.target : e.pointerType
  view:
    button "Save" press=save
"#,
    )
    .unwrap();
    let host = || Host::default().button().heading();
    let bindings = host().native_hints().emit(&plan).unwrap();
    assert!(bindings.swift.contains("let sendsPressPointer = true"));
    assert!(bindings.swift.contains("let sendsPressCaps = true"));
    assert!(bindings.swift.contains("touch.location(in: control)"));
    assert!(bindings
        .required_sources
        .contains(&crate::root().join("apple/swift/NativeInput.swift")));
    assert_eq!(refusals(host(), &plan)[0].0, "native_hints");
}

#[test]
fn seeded_button_hosts_link_the_ink_of_prominent_glass_only_for_that_style() {
    let ink = crate::root().join("apple/glass/ButtonInk.swift");
    for (style, linked) in [("glass", false), ("prominent-glass", true)] {
        let plan = plan(&format!("button \"Save\" buttonStyle=\"{style}\""));
        let host = Host::default().button().heading().native_hints();
        let sources = host.emit(&plan).unwrap().required_sources;
        assert_eq!(sources.contains(&ink), linked, "{style}");
    }
}

#[test]
fn seeded_password_capture_uses_the_same_entry_in_c_and_swift() {
    let entry = "exact_clock_shown_text_with_capture(";
    let host = || Host::default().field().native_hints().command_drain();
    for (kind, secure) in [("password", true), ("text", false)] {
        let plan = plan(&format!("input type=\"{kind}\" aria-label=\"Name\""));
        let bindings = host().emit(&plan).unwrap();
        assert_eq!(bindings.header.contains(entry), secure);
        assert_eq!(bindings.swift.contains(entry), secure);
        assert_eq!(bindings.swift.contains("composingFields"), secure);
    }
}

#[test]
fn seeded_host_commands_work_with_a_plan_that_has_no_commands_yet() {
    let plan = plan("text \"Ready\"");
    for (host, command_drain) in [
        (Host::default(), false),
        (Host::default().command_drain(), true),
        (Host::default().field().command_drain(), true),
    ] {
        let bindings = host.emit(&plan).unwrap();
        let entry = "let acknowledgeFieldCommands = exact_clock_shown_acknowledge_host_commands\n";
        assert_eq!(
            bindings.swift.matches(entry).count(),
            usize::from(command_drain)
        );
        let file = crate::root().join("apple/swift/FieldCommands.swift");
        assert_eq!(bindings.required_sources.contains(&file), command_drain);
    }
}

#[test]
fn reloading_a_document_needs_the_command_drain() {
    let plan = contract::compile(
        r#"component App:
  action again:
    reload("chapter")
  view:
    column:
      button "Again" press=again
      iframe "/chapter.html" id="chapter" sandbox=""
"#,
    )
    .unwrap();
    let missing = refusals(host_without("command_drain"), &plan);
    assert_eq!(missing.len(), 1, "{missing:?}");
    assert_eq!(missing[0].0, "command_drain");
}

#[test]
fn a_focus_command_for_a_box_needs_the_command_drain() {
    let plan = contract::compile(
        r#"component App:
  state last = ""
  action hear(key: string):
    last = key
  action go:
    focus("box")
  view:
    column:
      button "Go" press=go
      view id="box" tabindex=0 keydown=hear
"#,
    )
    .unwrap();
    let missing = refusals(host_without("command_drain"), &plan);
    assert_eq!(missing.len(), 1, "{missing:?}");
    assert_eq!(missing[0].0, "command_drain");
    let bindings = host_without("").emit(&plan).unwrap();
    for file in [
        "apple/keyboard/KeySurface.swift",
        "apple/swift/TakeFocus.swift",
    ] {
        let path = crate::root().join(file);
        let linked = bindings.required_sources.iter().filter(|f| **f == path);
        assert_eq!(linked.count(), 1, "{file}");
    }
}

#[test]
fn a_box_that_voiceover_adjusts_keeps_its_keys() {
    for (role, base) in [("spinbutton", "KeyBox"), ("separator", "PlatformBox")] {
        let plan = contract::compile(&format!(
            r#"component App:
  state n = 1
  action adjust(key: string):
    n = key == "ArrowUp" ? n + 1 : n - 1
  view:
    box role="{role}" tabindex=0 keydown=adjust aria-label="Boxes" aria-valuenow=n
"#
        ))
        .unwrap();
        let bindings = host_without("").emit(&plan).unwrap();
        let alias = format!("typealias SeparatorBase = {base}\n");
        assert!(bindings.swift.contains(&alias), "{role}");
    }
}

#[test]
fn a_reveal_that_names_an_action_brings_the_way_its_answer_takes() {
    let source = |then: &str| {
        let plan = format!(
            r#"component App:
  state last = ""
  action finished(outcome: string):
    last = outcome
  action show:
    scrollIntoView("end"{then})
  view:
    scroll height=100:
      column id="end" height=300
"#
        );
        contract::compile(&plan).unwrap()
    };
    let host = || Host::default().scroll().command_drain();
    for (then, answered) in [("", false), (", then=finished", true)] {
        let plan = source(then);
        let refused = refusals(host(), &plan);
        assert_eq!(
            refused.iter().any(|(method, _)| method == "native_hints"),
            answered
        );
        let bindings = host().native_hints().emit(&plan).unwrap();
        for file in [
            "apple/swift/NativeInput.swift",
            "apple/swift/RevealFollowing.swift",
        ] {
            let file = crate::root().join(file);
            assert_eq!(bindings.required_sources.contains(&file), answered);
        }
    }
}

#[test]
fn seeded_editor_commands_bring_their_sources() {
    let plan = plan(
        r#"column:
      input id="a" aria-label="A"
      button "Find" press=find"#,
    );
    let bindings = host_without("").emit(&plan).unwrap();
    for file in [
        "apple/selection/TextReplacement.swift",
        "apple/swift/ReplaceText.swift",
        "apple/swift/SelectEditorText.swift",
        "apple/swift/FieldCommands.swift",
        "apple/swift/FieldFocus.swift",
    ] {
        let path = crate::root().join(file);
        assert!(bindings.required_sources.contains(&path), "{file}");
    }
}

#[test]
fn embedded_access_disabled_follows_the_plan() {
    for (attr, expected) in [("", false), (" aria-disabled=open", true)] {
        let plan = plan(&format!("button \"More\" press=go{attr}"));
        let bindings = host_without("").emit(&plan).unwrap();
        assert_eq!(
            bindings.required_cfgs.contains(&"exact_access_disabled"),
            expected
        );
    }
}

#[test]
fn seeded_only_a_plan_with_aria_expanded_links_the_state_of_a_disclosure() {
    let field = "column:\n      input aria-label=\"Name\"";
    let both = format!("{field}\n      button \"More\" aria-expanded=open press=go");
    for (body, linked) in [(field, false), (&both, true)] {
        let bindings = host_without("").emit(&plan(body)).unwrap();
        for file in ["Disclosure", "HiddenEditor"] {
            let path = crate::root().join(format!("apple/swift/{file}.swift"));
            assert_eq!(bindings.required_sources.contains(&path), linked, "{file}");
        }
    }
    // A box that hears keys keeps them as a field does.
    let button = "column:\n      button \"More\" aria-expanded=open press=go";
    let keys =
        format!("{button}\n      view tabindex=0 keydown=edit role=\"group\" aria-label=\"Keys\"");
    for (body, linked) in [(button, false), (&keys, true)] {
        let host = Host::default().appearance().text_styles().button();
        let host = host.native_hints().accessibility().heading();
        let bindings = host.field_keys().command_drain().emit(&plan(body)).unwrap();
        let path = crate::root().join("apple/swift/HiddenEditor.swift");
        assert_eq!(bindings.required_sources.contains(&path), linked, "{body}");
    }
}

#[test]
fn an_embedded_scroll_links_zoom_and_its_cleanup_together() {
    for (attr, zoom) in [(" -exact-max-zoom=4", true), ("", false)] {
        let plan = plan(&format!(
            "scroll height=200{attr}:\n      column height=200:\n        text \"Label\""
        ));
        let bindings = Host::default().appearance().scroll().emit(&plan).unwrap();
        assert_eq!(bindings.required_cfgs.contains(&"exact_scroll_zoom"), zoom);
        for call in ["applyScrollZoom(", "resetScrollZoom(", "retireScrollZoom("] {
            assert_eq!(bindings.swift.contains(call), zoom, "{call}");
        }
    }
}

#[test]
fn seeded_a_scrolling_host_links_the_reading_position_of_its_lists() {
    let apple = crate::root().join("apple");
    let scroll = plan("scroll height=80:\n      text \"A\"");
    for (host, plan, linked) in [
        (Host::default().scroll(), scroll, true),
        (Host::default(), plan("text \"A\""), false),
    ] {
        let files = host.emit(&plan).unwrap().required_sources;
        for file in [
            "list-placement/ReadingPosition.swift",
            "scroll/ScrollExtents.swift",
        ] {
            assert_eq!(files.contains(&apple.join(file)), linked, "{files:?}");
        }
    }
}

#[test]
fn seeded_an_alert_host_links_the_updates_of_an_open_alert() {
    let bindings = host_without("").emit(&plan(ALERT)).unwrap();
    let path = crate::root().join("apple/swift/AlertUpdate.swift");
    assert!(bindings.required_sources.contains(&path));
    let panels = crate::root().join("apple/controls/ModalPanels.swift");
    assert!(!bindings.required_sources.contains(&panels));
    let panel = plan(
        r#"dialog id="warn" popover="manual" aria-label="Review":
      text "Review""#,
    );
    let linked = host_without("").emit(&panel).unwrap();
    assert!(linked.required_sources.contains(&panels));
}

#[test]
fn embedded_popovers_select_only_the_requested_anchor_readers() {
    for rect in [
        "",
        ", sourceRect=DOMRect(x=20, y=32, width=64, height=18)",
        ", selectionStart=1, selectionEnd=3",
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  action open:
    showPopover("panel", source="page"{rect})
  view:
    column:
      textarea id="page" aria-label="Sentence"
      button "Define" press=open
      column popover="manual" id="panel":
        text "Word"
"#
        ))
        .unwrap();
        let bindings = host_without("").emit(&plan).unwrap();
        let needed = !rect.is_empty();
        assert_eq!(
            bindings
                .required_sources
                .iter()
                .any(|p| p.ends_with("PopoverRange.swift")),
            rect.contains("selectionStart")
        );
        for cfg in ["exact_popover_side", "exact_popover_rect"] {
            assert_eq!(bindings.required_cfgs.contains(&cfg), needed, "{cfg}");
        }
        assert_eq!(
            bindings
                .required_flags
                .contains(&"-DEXACT_POPOVER_SIDE".to_owned()),
            needed
        );
        for file in ["PopoverSide.swift", "PopoverRect.swift"] {
            assert_eq!(
                bindings.required_sources.iter().any(|p| p.ends_with(file)),
                needed,
                "{file}"
            );
        }
    }
}

#[test]
fn a_format_command_needs_the_markdown_editor_of_the_product_builder() {
    let plan = contract::compile(
        r#"component App:
  state draft = "text"
  action bold:
    format("note", "bold")
  view:
    column:
      textarea id="note" aria-label="Note" markup="markdown" bind=draft
      button "Bold" press=bold
"#,
    )
    .unwrap();
    let refused = host_without("").emit(&plan).err().unwrap();
    assert!(refused
        .to_string()
        .contains("command.format requires the product builder"));
}

#[test]
fn a_motion_end_requires_the_product_builder() {
    let plan = contract::compile(
        r#"component App:
  state moved = false
  action done:
    moved = false
  action go:
    moved = true
    motion("card", then=done)
  view:
    button "Go" id="card" press=go
"#,
    )
    .unwrap();
    let refused = host_without("").emit(&plan).err().unwrap();
    assert!(refused
        .to_string()
        .contains("command.motion.then requires the iOS product builder"));
}

#[test]
fn seeded_gesture_commits_link_a_bridge_even_before_the_first_handler() {
    let linked = Host::default()
        .appearance()
        .native_hints()
        .gestures()
        .gesture_commits()
        .emit(&plan("text \"Ready\""))
        .unwrap();
    assert!(linked.swift.contains("func dispatchGestureCommit("));
    assert!(!linked.gesture_header.is_empty());
    for file in [
        "motion/GestureEvents.swift",
        "motion/NoReorder.swift",
        "haptics/HapticFeedback.swift",
    ] {
        let path = crate::root().join("apple").join(file);
        assert!(linked.required_sources.contains(&path), "{file}");
    }
}

#[test]
fn seeded_layout_pans_install_native_input_without_a_commit_dispatcher() {
    let pan = || {
        Host::default()
            .layout_pan()
            .transform()
            .appearance()
            .native_hints()
    };
    let compile = |child: &str| {
        plan(&format!(
            "column pan=shift panrelease=shift pancancel=go:\n      {child}"
        ))
    };
    let bindings = pan().emit(&compile("view")).unwrap();
    assert!(bindings.gesture_header.is_empty());
    assert!(bindings.swift.contains("return LayoutPan"));
    assert!(!bindings.swift.contains("dispatchGestureCommit"));
    let receiver = "exact_clock_shown_install_gesture_receiver";
    assert!(bindings.header.contains(receiver));
    assert!(bindings.swift.contains(&format!("{receiver}(session)")));
    for child in [
        r#"view gesture="long-press" longpress=go"#,
        r#"view gesture="pan(x)" panrelease=shift"#,
    ] {
        let mixed = compile(child);
        let missing = refusals(pan(), &mixed)
            .into_iter()
            .map(|(method, _)| method);
        assert_eq!(missing.collect::<Vec<_>>(), ["gestures", "gesture_commits"]);
        let both = pan().gestures().gesture_commits().emit(&mixed).unwrap();
        assert!(both.swift.contains("func dispatchGestureCommit("));
        assert!(both.swift.contains("return LayoutPan"));
    }
    let passive = compile(r#"view gesture="pan(x)""#);
    let bindings = pan().gestures().emit(&passive).unwrap();
    assert!(!bindings.swift.contains("dispatchGestureCommit"));
}

#[test]
fn seeded_pan_companions_follow_the_axis_and_selectable_text() {
    let plan = plan(
        r#"column pan=shift touch-action="pan-y":
      text "Word" user-select="text""#,
    );
    let bindings = host_without("").emit(&plan).unwrap();
    for file in ["AxisLayoutPan.swift", "PanSelection.swift"] {
        assert!(
            bindings.required_sources.iter().any(|s| s.ends_with(file)),
            "{file}"
        );
    }
}

#[test]
fn seeded_tap_handlers_receive_the_requested_positions() {
    let plan = contract::compile(include_str!(
        "../../../../contract/tests/fixtures/tap-positions.contract"
    ))
    .unwrap();
    let bindings = host_without("").emit(&plan).unwrap();
    assert!(bindings.swift.contains("touch.location(in: target)"));
}

#[test]
fn seeded_maxlength_installs_field_policy_for_an_input_only_editor() {
    let plan = plan("input value=text input=edit maxlength=4 aria-label=\"Draft\"");
    let linked = Host::default()
        .field()
        .field_input()
        .native_hints()
        .command_drain()
        .emit(&plan)
        .unwrap();
    assert!(linked
        .swift
        .contains("exact_clock_shown_install_field_policy(session)"));
    assert!(linked
        .required_sources
        .iter()
        .any(|p| p.ends_with("FieldLength.swift")));
    for flags in [["-D", "FIELD_POLICY"], ["-Xcc", "-DNATIVE_HINTS"]] {
        assert!(linked.required_flags.windows(2).any(|pair| pair == flags));
    }
}

#[test]
fn a_field_that_can_cut_or_refuse_an_edit_inserts_its_own_paste() {
    for (attributes, paste, limited) in [
        ("value=text input=edit", false, false),
        ("value=text input=edit maxlength=4", true, true),
        (
            r#"value=text input=edit maxlength=4 data-label="exact-maxlength-boundary""#,
            true,
            true,
        ),
        (
            r#"value=text input=edit maxlength=4 -exact-maxlength-boundary="grapheme""#,
            true,
            true,
        ),
        ("value=text input=edit readonly=true", true, false),
        ("value=text", true, false),
        ("value=\"fixed\"", false, false),
        ("", false, false),
    ] {
        let linked = Host::default()
            .field()
            .field_input()
            .native_hints()
            .command_drain()
            .emit(&plan(&format!("input {attributes} aria-label=\"Draft\"")))
            .unwrap();
        let sources = &linked.required_sources;
        assert_eq!(
            sources.iter().any(|p| p.ends_with("FieldGraphemes.swift")),
            attributes.contains("grapheme"),
            "{attributes}"
        );
        assert_eq!(
            sources.iter().any(|p| p.ends_with("FieldPaste.swift")),
            paste,
            "{attributes}"
        );
        assert_eq!(
            linked
                .swift
                .contains("typealias PlatformTextField = LimitedTextField")
                && linked
                    .swift
                    .contains("class LimitedTextField: UITextField {"),
            limited,
            "{attributes}"
        );
    }
}

#[test]
fn embedded_hosts_refuse_scroll_drag_release() {
    let plan = plan("scroll height=80 scrolldragend=go:\n      text \"A\"");
    let error = host_without("")
        .emit(&plan)
        .err()
        .expect("the embedded host cannot deliver drag release")
        .to_string();
    assert!(
        error.contains("scrolldragend") && error.contains("scrollend"),
        "{error}"
    );
}

#[test]
fn custom_hosts_refuse_accessibility_focus_without_an_observer() {
    let plan = plan(r#"text "Page" accessibilityfocuschange=over"#);
    let error = host_without("")
        .emit(&plan)
        .err()
        .expect("missing observer");
    assert!(
        error.to_string().contains("accessibilityfocuschange"),
        "{error}"
    );
}

#[test]
fn page_pans_follow_sibling_mounts_in_an_embedded_host() {
    let looped = r#"row:
      for i in range(2) key=i:
        scroll width=(i == 0 ? 80 : 240) height=120:
          text "Pane""#;
    let panes = |body: &str| {
        contract::compile(&format!(
            r#"component App:
  state open = true
  view:
    row:
      {body}
component Pane(width: number):
  view:
    scroll width=width height=120:
      text "Pane""#
        ))
        .unwrap()
    };
    let routes = r#"routes nav:
  tab first "/"
  tab second "/second"
component App:
  view:
    main:
      if nav.tab == "first":
        scroll height=120:
          text "First"
      else:
        scroll height=120:
          text "Second"
"#;
    let choices = [
        plan(looped),
        plan("row:\n      if open:\n        scroll width=80 height=120\n        scroll width=240 height=120"),
        plan("row:\n      if open:\n        for i in range(2) key=i:\n          scroll height=120"),
        panes("Pane(width=80)\n      Pane(width=240)"),
        plan("row:\n      column width=80:\n        scroll height=120\n      scroll width=240 height=120"),
        panes("for i in range(2) key=i:\n        Pane(width=(i == 0 ? 80 : 240))"),
        panes("if open:\n        Pane(width=80)\n        Pane(width=240)"),
        panes("if open:\n        Pane(width=80)\n      else:\n        Pane(width=240)"),
        contract::compile(routes).unwrap(),
        plan("scroll height=200:\n      scroll height=120:\n        text \"Child\""),
    ];
    let selected = choices.map(|p| {
        host_without("")
            .emit(&p)
            .unwrap()
            .swift
            .contains("class ChainScroll: ChainScrollBase")
    });
    assert_eq!(
        selected,
        [true, true, true, true, true, true, true, false, false, false]
    );
}

#[test]
fn embedded_layout_joins_link_their_presenter() {
    let field = || Host::default().field().native_hints().command_drain();
    for (host, view, joins, paint) in [
        (Host::default(), r#"text "Ready""#, false, false),
        (field(), r#"input aria-label="Name""#, true, false),
        (
            Host::default().viewport().native_hints(),
            r#"text "Ready""#,
            true,
            true,
        ),
        (
            field()
                .textarea()
                .growing_textarea()
                .text_styles()
                .typography(),
            r#"textarea aria-label="Note" field-sizing="content""#,
            true,
            true,
        ),
    ] {
        let bindings = host.emit(&plan(view)).unwrap();
        assert_eq!(
            bindings
                .required_sources
                .iter()
                .any(|file| file.ends_with("keyboard/FieldResize.swift")),
            view.starts_with("textarea"),
            "{view}"
        );
        assert_eq!(
            bindings.swift.contains("joinLayout(self, l,"),
            paint,
            "{view}"
        );
        assert_eq!(
            bindings
                .required_sources
                .iter()
                .any(|file| file.ends_with("keyboard/LayoutAnimation.swift")),
            joins,
            "{view}"
        );
    }
}

#[test]
fn only_a_plan_with_a_text_size_limit_links_it_and_captures_its_categories() {
    let page = |limit: &str| {
        plan(&format!(
            "button \"1x\" appearance=\"auto\" -exact-control-size=\"large\"{limit}"
        ))
    };
    for (limit, sizes) in [
        ("", vec![]),
        (" -exact-max-text-size=\"none\"", vec![]),
        (" -exact-max-text-size=\"xxx-large\"", vec![7]),
        (
            r#" -exact-max-text-size=(open ? "accessibility-5" : "none")"#,
            vec![12],
        ),
        (" -exact-max-text-size=text", (1..=12).collect()),
    ] {
        let page = page(limit);
        let linked = !limit.is_empty();
        let host = host_without("").emit(&page).unwrap();
        assert_eq!(host.swift.contains("limitTextSize(id)"), linked, "{limit}");
        assert_eq!(host.header.contains("text_size_limit"), linked, "{limit}");
        let cfg = host.required_cfgs.contains(&"exact_text_size_limit");
        assert_eq!(cfg, linked, "{limit}");
        let source = |path: &std::path::PathBuf| path.ends_with("text-size/TextSizeLimit.swift");
        assert_eq!(host.required_sources.iter().any(source), linked, "{limit}");
        let found: Vec<_> = super::super::button_metrics::limits(&page)
            .into_iter()
            .collect();
        assert_eq!(found, sizes, "{limit}");
    }
}

#[test]
fn title_sizing_is_opt_in() {
    let plan = plan(r#"text "The next train to the city leaves in ten minutes""#);

    for (host, expected) in [
        (Host::default(), false),
        (Host::default().title_sizing(), true),
    ] {
        let bindings = host.emit(&plan).unwrap();
        for source in [
            "embedding/TitleSurface",
            "embedding/TitleFit",
            "swift/FittingWidth",
        ] {
            let file = crate::root().join(format!("apple/{source}.swift"));
            assert_eq!(bindings.required_sources.contains(&file), expected);
        }
    }
}

#[test]
fn inset_clip_links_only_for_a_clipped_leaf() {
    for (style, selected) in [("", false), (r#" clip-path="inset(50%)""#, true)] {
        let plan = plan(&format!(r#"button "Previous day" press=go{style}"#));
        let app = tempfile::tempdir().unwrap();
        crate::admit::admit_ios_plan(&plan, app.path(), false).unwrap();
        let bindings = host_without("").emit(&plan).unwrap();
        assert_eq!(
            bindings.required_cfgs.contains(&"exact_inset_clip"),
            selected
        );
        assert_eq!(bindings.header.contains("snapshot_inset_clip"), selected);
        for source in ["clip/InsetClip.swift", "clip/ButtonClip.swift"] {
            assert_eq!(
                bindings
                    .required_sources
                    .iter()
                    .any(|p| p.ends_with(source)),
                selected
            );
        }
    }
}

#[test]
fn share_answers_select_the_matching_archive_and_observer() {
    for (call, answers, html) in [
        (r#"share(text="Review")"#, false, false),
        (
            r#"send outcome = share(text="Review") key="word""#,
            true,
            false,
        ),
        (
            r#"send outcome = share(text="Review", html="<b>Review</b>") key="word""#,
            true,
            true,
        ),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  mutation outcome as shape string parallel
  action send:
    {call}
  view:
    button "Share" press=send
"#
        ))
        .unwrap();
        let bindings = host_without("").emit(&plan).unwrap();
        let links = |file: &str| bindings.required_sources.iter().any(|p| p.ends_with(file));
        assert_eq!(links("ActivityResult.swift"), answers);
        assert_eq!(links("Excerpt.swift"), html);
        assert_eq!(
            bindings.required_cfgs.contains(&"exact_share_results"),
            answers
        );
        assert_eq!(bindings.required_cfgs.contains(&"exact_share_html"), html);
    }
}

#[test]
fn embedded_keyboard_context_links_the_reader_and_override() {
    let plan = plan(r#"input aria-label="Word" -exact-keyboard-context="word""#);
    let bindings = Host::default()
        .field()
        .native_hints()
        .command_drain()
        .emit(&plan)
        .unwrap();
    assert!(bindings.required_cfgs.contains(&"exact_keyboard_context"));
    assert!(bindings.header.contains("exact_snapshot_keyboard_context"));
    assert!(bindings.swift.contains("func keyboardContext("));
    assert!(bindings
        .swift
        .contains("override var textInputContextIdentifier"));
}

#[test]
fn embedded_list_rotors_link_both_sides_of_the_reader() {
    let plan =
        contract::compile(include_str!("../../../../apps/apple-list/a-rotor.contract")).unwrap();
    let bindings = host_without("").emit(&plan).unwrap();
    assert!(bindings.required_cfgs.contains(&"exact_list_rotors"));
    assert!(bindings.header.contains("exact_snapshot_list_rotor"));
    assert!(bindings.swift.contains("func listRotorName("));
    assert!(bindings
        .required_sources
        .iter()
        .any(|path| path.ends_with("accessibility/ListRotors.swift")));
}

#[test]
fn only_tile_reorder_selects_grid_geometry_in_embedded_and_origin_archives() {
    use crate::build::{core_product::Selected, origin_product, BuildAction};
    for (layout, tiles) in [
        (r#"display="flex" flex-wrap="wrap""#, true),
        ("virtualized=true height=200", false),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state cards = ["a", "b"]
  state last = ""
  action moved(item: string, before: string?):
    last = item
  view:
    list id="cards" {layout} reorderdrop=moved:
      for card in cards key=card:
        column width=100 height=100:
          button "Move" reorderFor="cards" touch-action="none" aria-label=card
"#
        ))
        .unwrap();
        let embedded = host_without("").emit(&plan).unwrap();
        let mut origin = Selected::of(&BuildAction::LinkOrigin);
        origin
            .register(
                &plan,
                None,
                false,
                false,
                false,
                true,
                &mut String::new(),
                &mut String::new(),
            )
            .unwrap();
        let cfg = &"exact_tile_reorder";
        assert_eq!(
            [
                embedded.required_cfgs.contains(cfg),
                origin_product::target_flags(&origin.config).contains(cfg),
            ],
            [tiles; 2]
        );
    }
}

#[test]
fn embedded_colours() {
    use crate::build::{swift_hooks, system_colours};
    let drawing = plan(
        r#"column background-color="AccentColor":
      dialog id="sheet":
        text "Details"
      view background-color="-exact-secondary-grouped-background"
      svg width=20 height=20:
        rect width=20 height=20 fill="Canvas""#,
    );
    let plain = plan(r##"view background-color="#112233""##);
    for (plan, painted) in [(&drawing, true), (&plain, false)] {
        let bindings = host_without("").emit(plan).unwrap();
        let (mut hooks, mut sources) = Default::default();
        swift_hooks::window_hooks::attach_effect_hosts(
            &mut hooks,
            plan,
            false,
            false,
            &mut sources,
        );
        for file in ["AccentPaint.swift", "SystemBackground.swift"] {
            assert_eq!(sources.iter().any(|p| p.ends_with(file)), painted, "{file}");
            assert_eq!(
                bindings
                    .required_sources
                    .iter()
                    .filter(|p| p.ends_with(file))
                    .count(),
                usize::from(painted),
                "{file}"
            );
        }
        for file in [
            "vectors/Host.swift",
            "VectorRecord.swift",
            "VectorView.swift",
        ] {
            assert_eq!(
                bindings.required_sources.iter().any(|p| p.ends_with(file)),
                painted,
                "{file}"
            );
        }
        assert_eq!(
            bindings
                .required_flags
                .iter()
                .any(|s| s == "VECTOR_SYSTEM_COLOURS"),
            painted
        );
        assert_eq!(bindings.vectors.is_some(), painted);
        if painted {
            assert_eq!(
                bindings.vectors.unwrap(),
                exact_apple_stamp::vectors::bake(plan).unwrap()
            );
            assert!(bindings
                .swift
                .contains(&system_colours::swift(&hooks.vector_colours)));
            assert!(bindings
                .swift
                .contains(&system_colours::backgrounds(&hooks.background_colours)));
        }
    }
}

#[test]
fn embedded_drawings_link_motion_without_window_colour_scopes() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("app.forma"), "forma t\n\ndials\n  hue: number = 295  in 0..360  step=1  runtime\n\ntheme\n  AccentColor = oklch(0.54 0.15 hue)\n").unwrap();
    let plan = contract::compile_path_source(&dir.path().join("app.contract"),r#"component App:
  state n = 20
  view:
    svg width=100 height=100:
      circle cx=50 cy=50 r=40 fill="none" stroke="red" stroke-width=8 stroke-dasharray="252" stroke-dashoffset=(252 - n)
"#).unwrap();
    assert!(exact_core_link::accent_follows_dial(&plan));
    let bindings = host_without("").emit(&plan).unwrap();
    for flag in ["VECTOR_MOTION", "VECTOR_DASHES"] {
        assert!(bindings.required_flags.iter().any(|s| s == flag), "{flag}");
    }
    assert!(!bindings
        .required_sources
        .iter()
        .any(|p| p.ends_with("WindowAccent.swift")));
}

#[test]
fn only_section_disclosures_link_the_list_accessory() {
    let button = r#"button "Favorites" aria-expanded=open press=go"#;
    let section = format!("list listStyle=\"inset-grouped\":\n      section:\n        header:\n          {button}\n        if open:\n          text \"Birds\"");
    for (view, linked) in [(button, false), (section.as_str(), true)] {
        let bindings = host_without("").emit(&plan(view)).unwrap();
        if linked {
            assert!(crate::selection::uikit_native_hints(&plan(view), false));
        }
        let path = crate::root().join("apple/panes/SectionDisclosure.swift");
        assert_eq!(bindings.required_sources.contains(&path), linked, "{view}");
    }
}
