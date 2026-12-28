//! `lower-byte-bound`: typed text for a server that bounds its UTF-8 bytes.

/// The client's types as they are generated, and a field for each of two of them.
const DESK: &str = r#"type Submit = {
  id: string, // An ID of 1 to 128 letters, digits, `.`, `_` or `-`.
  title: string, // 1 to 120 bytes.
  details: string, // 0 to 1000 bytes.
  amount: number, // A whole number, 0 to 500.
}
type Decision = { kind: string }
source submit(args: Submit) -> Decision:
  url "https://desk.example/submit"
  method "POST"
  body json
  refusal "error"
fn byteLength(text: string) -> number = 2 * encodeURIComponent(text).replaceAll("%", "").length - encodeURIComponent(text).length
assert byteLength("") === 0
assert byteLength("a b%/") === 5
assert byteLength("Zoë 東京 🧵") === 16
component App:
  state title = ""
  state details = ""
  state note = ""
  mutation sent as shape Decision then answered
  action write(v: string):
    title = v
  action writeDetails(v: string):
    details = v
  action send:
    let clean = title.trim()
    send sent = submit(Submit(id="a1", title=clean, details=details, amount=5))
  action answered:
    note = "Sent"
  view:
    column:
      input value=title input=write maxlength=120 aria-label="Title"
      textarea value=details input=writeDetails aria-label="Details"
      button "Send" press=send
      if failed(sent):
        text "Try again."
      text note
"#;

fn named(edits: &[(&str, &str)]) -> Vec<String> {
    let source = edits.iter().fold(DESK.to_owned(), |app, (from, to)| {
        assert!(app.contains(from), "{from}");
        app.replace(from, to)
    });
    let (result, warnings) = contract::compile_warned(&source);
    result.unwrap_or_else(|e| panic!("{e}\n{source}"));
    (warnings.into_iter())
        .filter(|w| w.id == "lower-byte-bound")
        .map(|w| w.message)
        .collect()
}

#[test]
fn typed_text_that_can_pass_the_servers_bytes_is_named_with_what_fits() {
    let said = "the server takes at most 120 bytes for `Submit.title`, and nothing here counts the bytes of what a person types. `maxlength` counts letters, and one letter can take 3 bytes. The server refuses a longer text every time, and the app sees only `failed(sent)`, so trying again never helps. Set `maxlength=40`, which always fits, or refuse more than 120 bytes before the `send`: `fn byteLength(text: string) -> number = 2 * encodeURIComponent(text).replaceAll(\"%\", \"\").length - encodeURIComponent(text).length`. The same goes for `Submit.details` (1000)";
    assert_eq!(named(&[]), [said]);

    let cut = named(&[("title=clean", "title=clean.slice(0, 100)")]);
    assert_eq!(cut, [said]);
    let details = named(&[("maxlength=120", "maxlength=40")]);
    assert!(details[0].contains("for `Submit.details`"), "{details:?}");
    assert!(!details[0].contains("The same goes"), "{details:?}");
}

#[test]
fn text_that_always_fits_or_is_counted_is_quiet() {
    let none: [String; 0] = [];
    let fits = ("details=details", "details=details.slice(0, 333)");
    assert_eq!(named(&[fits, ("maxlength=120", "maxlength=40")]), none);
    assert_eq!(
        named(&[fits, ("title=clean", "title=clean.slice(0, 40)")]),
        none
    );
    for (from, to) in [
        // Counted before the send, and told apart after it.
        (
            "press=send",
            "press=send disabled=(byteLength(title) > 120)",
        ),
        (
            "\"Try again.\"",
            "(match failure(sent) { case some(f) => f.code, case none => \"\" } == \"InvalidArguments\" ? \"Too long.\" : \"Try again.\")",
        ),
    ] {
        assert_eq!(named(&[(from, to)]), none, "{to}");
    }
    // What the person did not type, and a comment that gives no bound.
    let chosen = [
        ("title=clean", "title=\"Nets\""),
        ("details=details", "details=\"\""),
    ];
    assert_eq!(named(&chosen), none);
    let words = [
        ("1 to 120 bytes.", "At most 120 bytes."),
        ("0 to 1000 bytes.", ""),
    ];
    assert_eq!(named(&words), none);
}

#[test]
fn changed_text_fits_only_with_room_for_what_it_grows_by() {
    let title = |sent: &str, most: u32| {
        named(&[
            ("details=details", "details=\"\""),
            ("title=clean", &format!("title={sent}")),
            ("maxlength=120", &format!("maxlength={most}")),
        ])
    };
    const N9: &str = "9 bytes once it is normalized";
    const N33: &str = "33 bytes once it is normalized";
    // U+0390 takes 6 bytes in upper case, U+0CCB takes 9 in NFD, and U+FDFA takes 33 in NFKC.
    for (sent, bytes, fits) in [
        ("clean.toUpperCase()", "6 bytes once it is uppercased", 20),
        ("clean.toUpperCase().normalize()", N9, 13),
        ("clean.normalize().toUpperCase()", N9, 13),
        ("clean.normalize()", N9, 13),
        ("clean.normalize(\"NFD\")", N9, 13),
        ("foldAccents(clean)", N9, 13),
        ("clean.normalize(\"NFKC\")", N33, 3),
        ("foldAccents(clean.normalize(\"NFKD\").trim())", N33, 3),
    ] {
        let said = title(sent, fits + 1);
        let advice = format!("one letter can take {bytes}");
        assert!(said[0].contains(&advice), "{sent}: {said:?}");
        let advice = format!("Set `maxlength={fits}`, which always fits");
        assert!(said[0].contains(&advice), "{sent}: {said:?}");
        assert_eq!(title(sent, fits).len(), 0, "{sent}");
    }
    // A cut after the call bounds what it made, and a cut before it bounds what it reads.
    assert_eq!(
        title("clean.normalize(\"NFKC\").slice(0, 40)", 120).len(),
        0
    );
    let before = "clean.slice(0, 40).normalize(\"NFKC\")";
    assert_eq!(title(before, 120).len(), 1);
    let local = [
        ("title.trim()", "title.slice(0, 40)"),
        ("title=clean", "title=clean.normalize(\"NFKC\")"),
        ("details=details", "details=\"\""),
    ];
    assert_eq!(named(&local).len(), 1);
}

#[test]
fn one_letter_can_pass_a_small_bound_in_upper_case() {
    let sent = |clean: &str, title: &str| {
        named(&[
            ("1 to 120 bytes.", "1 to 3 bytes."),
            ("maxlength=120", "maxlength=1"),
            ("details=details", "details=\"\""),
            ("title.trim()", clean),
            ("title=clean", &format!("title={title}")),
        ])
    };
    assert_eq!(sent("title", "title").len(), 0);
    assert_eq!(sent("title", "clean").len(), 0);
    for (clean, title) in [
        ("title", "title.toUpperCase()"),
        ("title.toUpperCase()", "clean"),
        ("title", "clean.toUpperCase()"),
        ("title.slice(0, 1)", "clean.toUpperCase()"),
    ] {
        let said = sent(clean, title);
        assert_eq!(said.len(), 1, "{clean}, {title}");
        // No `maxlength` fits, so the advice is only to refuse.
        let advice = "never helps. Refuse more than 3 bytes before the `send`";
        assert!(said[0].contains(advice), "{said:?}");
    }
}

#[test]
fn an_apps_own_function_is_not_read_as_the_standard_one() {
    let own = [
        (
            "component App:",
            "fn normalize(text: string) -> string = \"\"\ncomponent App:",
        ),
        ("details=details", "details=\"\""),
        ("title=clean", "title=normalize(clean)"),
    ];
    assert_eq!(named(&own).len(), 0);
}
