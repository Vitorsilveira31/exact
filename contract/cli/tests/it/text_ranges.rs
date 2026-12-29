//! `TextRange` and `commitTextRange` (LLP 1258.001 D3.2).

const APP: &str = r#"component App:
  state word = "生と生"
  state pending: TextRange? = none
  mutation result as shape RangeResult then landed
  action remember(range: TextRange):
    pending = some(range)
  action edit(range: TextRange):
    pending = range.start < range.end ? some(range) : none
  action landed:
    match result:
      some(r):
        word = r.status == "applied" ? word : "kept"
      none:
        word = ""
  action save(reading: string):
    match pending:
      some(range):
        send result = commitTextRange(range=range, replacement=some(reading))
      none:
        word = reading
  view:
    column:
      textarea id="word" bind=word aria-label="Word" selectionchange=remember
      button "Edit Reading" aria-controls="word" -exact-menu="selection" press=edit
      button "Save" press=save("せい")
"#;

const MENU: &str = r#"      button "Edit Reading" aria-controls="word" -exact-menu="selection" press=edit
"#;

/// The first refusal for `host`, as its id, its line and its text.
fn refused(source: &str, host: &str) -> (String, u32, String) {
    let dir = std::env::temp_dir().join(format!("exact3-ranges-{}", std::process::id()));
    let dir = dir.join(format!("{:?}", std::thread::current().id()));
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("app.contract");
    std::fs::write(&path, source).unwrap();
    match contract::compile_path_ported_for_target(&path, host) {
        Ok(_) => (String::new(), 0, String::new()),
        Err(errors) => {
            let e = &errors[0];
            (e.id.to_string(), e.span.line, e.message.clone())
        }
    }
}

#[test]
fn a_selection_and_a_selection_action_give_a_range_that_a_commit_takes_back() {
    for host in ["ios", "macos"] {
        assert_eq!(refused(APP, host).2, "");
    }
    let field = APP.replace(MENU, "");
    assert_ne!(field, APP);
    assert_eq!(refused(&field, "web").2, "");
    for host in ["android", "linux", "windows"] {
        let (id, line, message) = refused(&field, host);
        assert_eq!((id.as_str(), line), ("lower-text-range", 5), "{host}");
        assert!(
            message.contains("requires the web, iOS or macOS"),
            "{message}"
        );
    }
    // The order of the two arguments is free.
    let swapped = "commitTextRange(replacement=some(reading), range=range)";
    let turned = APP.replace(
        "commitTextRange(range=range, replacement=some(reading))",
        swapped,
    );
    assert_ne!(turned, APP);
    assert_eq!(refused(&turned, "ios").2, "");
}

#[test]
fn a_commit_can_name_both_ends_of_the_enclosing_word() {
    let field = APP.replace(MENU, "");
    let with =
        |args: &str| field.replace("range=range, replacement", &format!("{args}, replacement"));
    let word = with("end=range.end, range=range, start=range.start - 1");
    for host in ["web", "ios", "macos"] {
        assert_eq!(refused(&word, host).2, "");
    }
    for host in ["android", "linux", "windows"] {
        assert_eq!(refused(&word, host).0, "lower-text-range");
    }
    for (args, remedy) in [
        ("range=range, start=0", "end="),
        ("range=range, end=1", "start="),
        ("range=range, start=0, end=1, start=1", "start="),
        ("range=range, start=reading, end=1", "`start=`"),
        ("range=range, start=0, end=false", "`end=`"),
    ] {
        let (_, line, message) = refused(&with(args), "ios");
        assert_eq!(line, 18, "{args}: {message}");
        assert!(message.contains(remedy), "{args}: {message}");
    }
}

#[test]
fn a_range_comes_only_from_the_host_and_goes_only_to_a_commit() {
    let send = "commitTextRange(range=range, replacement=some(reading))";
    let field = r#"textarea id="word" bind=word aria-label="Word" selectionchange=remember"#;
    let mut wrong = Vec::new();
    for (from, to, line, says) in [
        (
            send,
            "commitTextRange(range, some(reading))",
            18,
            "commitTextRange(range=saved",
        ),
        (
            send,
            "commitTextRange(range=range)",
            18,
            "commitTextRange(range=saved",
        ),
        (
            send,
            "commitTextRange(range=range, replacement=reading)",
            18,
            "some(text)",
        ),
        (
            send,
            "commitTextRange(range=reading, replacement=none)",
            18,
            "`range=` takes",
        ),
        (
            "some(range)\n  action edit",
            "some(TextRange(start=0, end=1))\n  action edit",
            6,
            "TextRange",
        ),
        (
            "some(range)\n  action edit",
            "some(range with { start: 0 })\n  action edit",
            6,
            "TextRange",
        ),
        // A press outside a selection menu and an edit have no range to give.
        (r#" -exact-menu="selection""#, "", 24, "MouseEvent"),
        (
            field,
            r#"textarea id="word" value=word aria-label="Word" input=remember"#,
            23,
            "declared `TextRange`",
        ),
    ] {
        let source = APP.replacen(from, to, 1);
        assert_ne!(source, APP, "{from}");
        let (_, at, message) = refused(&source, "ios");
        if at != line || !message.contains(says) {
            wrong.push(format!("{to}: line {at}, {message}"));
        }
    }
    assert!(wrong.is_empty(), "{wrong:#?}");
    let other = APP.replace("shape RangeResult", "shape Answer");
    let (_, line, message) = refused(&(other + "type Answer = { status: string }\n"), "ios");
    assert_eq!(line, 18, "{message}");
    assert!(message.contains("answers a `RangeResult`"), "{message}");
    let secret =
        r#"input id="word" type="password" value=word aria-label="Word" selectionchange=remember"#;
    let secret = APP.replace(field, secret).replace(MENU, "");
    let (_, line, message) = refused(&secret, "ios");
    assert_eq!(line, 23, "{message}");
    assert!(message.contains("A password field"), "{message}");
    // Any other parameter of a selection action is told which types it can have.
    let other = APP.replace("edit(range: TextRange)", "edit(range: string)");
    let other = other.replace("range.start < range.end ? some(range) : none", "none");
    let (_, line, message) = refused(&other, "ios");
    assert_eq!(line, 24, "{message}");
    assert!(message.contains("range: TextRange"), "{message}");
}

#[test]
fn an_app_keeps_its_own_type_of_the_same_name() {
    let source = r#"type TextRange = { start: number, end: number }
component App:
  state picked = TextRange(start=0, end=0)
  action pick(range: TextRange):
    picked = range
  view:
    button "Pick" press=pick(TextRange(start=1, end=2))
"#;
    for host in ["ios", "web"] {
        assert_eq!(refused(source, host).2, "");
    }
}

#[test]
fn keyboard_buttons_take_the_named_editors_range_on_ios() {
    let keyboard = APP.replace(
        r#"-exact-menu="selection""#,
        r#"toolbarPlacement="keyboard""#,
    );
    assert_eq!(refused(&keyboard, "ios").2, "");
    for host in ["macos", "web", "android", "windows", "linux"] {
        let (_, line, message) = refused(&keyboard, host);
        assert_eq!(line, 24, "{host}: {message}");
        assert!(
            message.contains(r#"toolbarPlacement="keyboard"` requires iOS"#),
            "{message}"
        );
    }
    for broken in [
        keyboard.replace("aria-controls=\"word\"", "aria-controls=\"other\""),
        keyboard.replace("press=edit", "command=\"close\" press=edit"),
        keyboard.replace("textarea ", "input type=\"password\" "),
        keyboard.replace("press=edit", "-exact-menu=\"selection\" press=edit"),
    ] {
        assert_eq!(refused(&broken, "ios").0, "lower-menu-placement");
    }
}

#[test]
fn scan_text_names_one_mounted_editor_on_ios() {
    let source = r#"component App:
  state sentence = "a red book"
  view:
    column:
      textarea id="sentence" bind=sentence aria-label="Sentence"
      button "Scan Text" commandfor="sentence" command="capture-text-from-camera"
"#;
    for tag in ["input", "textarea"] {
        assert_eq!(refused(&source.replace("textarea", tag), "ios").2, "");
    }
    for host in ["macos", "web", "android", "linux", "windows"] {
        let (_, line, message) = refused(source, host);
        assert_eq!(line, 6, "{host}: {message}");
        assert!(
            message.contains("capture-text-from-camera") && message.contains("requires iOS"),
            "{message}"
        );
    }
    for broken in [
        source.replace(r#"command="capture-text-from-camera""#, "command=sentence"),
        source.replace("commandfor=\"sentence\"", "commandfor=\"other\""),
        source.replace("textarea", "input type=\"password\""),
        source.replace("textarea", "input type=\"search\""),
        source.replace("commandfor", "aria-controls=\"x\" commandfor"),
        source.replace("commandfor", "popovertarget=\"menu\" commandfor"),
    ] {
        let (_, line, message) = refused(&broken, "ios");
        assert_eq!(line, 6, "{message}");
        assert!(
            message.contains("capture-text-from-camera") && message.contains("commandfor"),
            "{message}"
        );
    }
}

#[test]
fn editor_commands_and_placements_must_be_literals() {
    for (action, value) in [
        (
            r#"aria-controls="word" press=add toolbarPlacement"#,
            "keyboard",
        ),
        (r#"commandfor="word" command"#, "capture-text-from-camera"),
    ] {
        let source = format!(
            r#"component App:
  state wide = true
  state word = "red"
  action add:
    word = ""
  view:
    column:
      input id="word" bind=word aria-label="Word"
      button "Edit" {action}=(wide ? "{value}" : "")
"#
        );
        let (id, line, message) = refused(&source, "ios");
        assert_eq!(
            (id.as_str(), line),
            ("lower-menu-placement", 9),
            "{message}"
        );
        assert!(
            message.contains(value) && message.contains("literal"),
            "{message}"
        );
    }
}

#[test]
fn a_dynamic_dialog_command_still_lowers_on_the_web() {
    let source = r#"component App:
  state raw = "show-modal"
  view:
    main:
      input aria-label="Cmd" bind=raw
      button "Open" commandfor="d" command=raw
      dialog id="d" aria-label="Details":
        text "Body"
"#;
    assert_eq!(refused(source, "web").2, "");
}

#[test]
fn a_passive_reader_gives_its_menu_button_a_selection() {
    let source = r#"component App:
  state chapter = "data:text/html;charset=utf-8,%3Cp%3EHello%3C/p%3E"
  state marked = ""
  action mark(s: Selection):
    marked = `${s.start}-${s.end}: ${s.text}`
  view:
    column:
      iframe src=chapter id="chapter" sandbox="" width="100%" height=600 title="Chapter"
      button "Mark Read" aria-controls="chapter" -exact-menu="selection" press=mark
      text marked
"#;
    assert_eq!(refused(source, "ios").2, "");
    for host in ["macos", "windows", "android", "web", "linux"] {
        assert!(refused(source, host).2.contains("-exact-menu"), "{host}");
    }
    for invalid in [
        source.replace("sandbox=\"\"", "sandbox=\"allow-scripts\""),
        source.replace("controls=\"chapter", "controls=\"other"),
    ] {
        assert!(refused(&invalid, "ios").2.contains("-exact-menu"));
    }
}
