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
