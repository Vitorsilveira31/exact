use super::*;

/// `on failed` presents a failure when something on screen reads what it wrote (LLP 1172.025 A8).
#[test]
fn a_failure_handler_counts_when_the_screen_shows_what_it_wrote() {
    let handled = r#"use ask from "local/desk"
component App:
  state status = "Ready"
  state busy = false
  state log = ""
  mutation reply as shape string
    on failed(e):
      busy = false
      status = "Failed"
  action press:
    SENDING
    send reply = ask()
  view:
    column:
      button "Ask" press=press disabled=busy
      text status
"#;
    let http = |source: &str| {
        source.replace(
            "use ask from \"local/desk\"",
            "source ask() -> string:\n  method \"POST\"\n  url \"https://fixture.example/ask\"",
        )
    };
    let shown = handled.replace("SENDING", "busy = true");
    let cases = [
        ("the text it wrote", shown.clone(), true),
        ("a second failure over the first", handled.replace("SENDING", "log = \"asked\""), true),
        (
            "no handler",
            {
                let start = shown.find("    on failed").unwrap();
                let end = shown.find("  action press").unwrap();
                shown[..start].to_string() + &shown[end..]
            },
            false,
        ),
        ("the waiting flag alone", shown.replace("      status = \"Failed\"\n", ""), false),
        ("a state no node reads", shown.replace("      status = ", "      log = "), false),
        (
            "a node that is not on screen",
            shown.replace("      text status", "      if log == \"open\":\n        text status"),
            false,
        ),
        (
            "the state of the send that it left",
            handled
                .replace("SENDING", "status = \"Asking\"")
                .replace("      status = \"Failed\"\n", ""),
            false,
        ),
    ];
    let dir = tempfile::tempdir().unwrap();
    for (name, source, presented) in &cases {
        std::fs::write(dir.path().join("app.contract"), http(source)).unwrap();
        let fetched = receipt(dir.path(), &Options { depth: 2, ..Options::default() });
        for (kind, r) in [("native", native(source, "ask", "\"done\"").0), ("HTTP", fetched)] {
            let verdict = said(&r, Fact::Requests).0;
            let expected = if *presented { "held" } else { "unknown" };
            assert_eq!(verdict, expected, "{kind}, {name}: {r}");
        }
    }
}

/// The first failure stands while the second send fails, so what the handler shows does not
/// change again. The screen still shows it. Another action that writes the same state in between
/// takes that away.
#[test]
fn a_failure_handler_counts_again_over_the_failure_before_it() {
    /// Refuses every call but the one with the second number.
    struct Closed(u8, u8);
    impl NativeModel for Closed {
        fn call(
            &mut self,
            _: exact_session::test_driver::LocalRequest,
        ) -> Result<Vec<u8>, exact_engine_api::CallFailure> {
            self.0 += 1;
            match self.0 == self.1 {
                true => Ok(exact_plan::Value::str("done").to_bytes()),
                false => {
                    Err(exact_engine_api::CallFailure::new(CallFailureKind::Unavailable, "closed"))
                }
            }
        }
        fn state_key(&self) -> Vec<u8> {
            vec![self.0]
        }
    }
    let (dir, builder) = desk_app();
    let source = r#"component App:
  state status = "Ready"
  state asked = 0
  mutation reply as shape string
    on failed(e):
      status = "Failed"
  action ask:
    asked = asked + 1
    send reply = quote()
  view:
    column:
      button "Ask" press=ask
      text status
"#;
    let first_only = source.replace("      status = ", "      if asked < 2:\n        status = ");
    let other = r#"component App:
  state status = "Ready"
  state asked = 0
  mutation reply as shape string
    on failed(e):
      if asked < 5:
        status = "Failed"
  mutation other as shape string
    on failed(e):
      status = "Other failed"
  action ask:
    asked = asked + 1
    send reply = quote()
  action mix:
    asked = 5
    send other = quote()
  view:
    column:
      button "Ask" press=ask
      if asked > 0:
        button "Mix" press=mix
      text status
"#;
    // The second press sends twice: the reply to the first writes the state, the second fails.
    let answered = first_only
        .replace("shape string\n", "shape string queue then done\n")
        .replace(
            "    send reply = quote()\n",
            "    send reply = quote()\n    send reply = quote()\n",
        )
        .replace("  view:", "  action done:\n    status = \"Saved\"\n  view:");
    let twice = source.replace("shape string\n", "shape string queue\n").replace(
        "    send reply = quote()\n",
        "    send reply = quote()\n    send reply = quote()\n",
    );
    let shared = first_only
        .replace("status = \"Failed\"", "note(\"Failed\")")
        .replace("    send", "    note(\"Asking\")\n    send")
        .replace("  view:", "  action note(text: string):\n    status = text\n  view:");
    let launch =
        first_only.replace("  action ask:", "  task begin key=0:\n    change(ask)\n  action ask:");
    let cases = [
        ("the same handler", source.to_string(), "held"),
        ("two failures after one press", twice, "held"),
        ("a send at launch", launch, "held"),
        ("a reply wrote the state last", answered, "unknown"),
        ("the send ran the action that the handler runs too", shared, "unknown"),
        (
            "the send wrote the state last",
            first_only.replace("    send", "    status = \"Asking\"\n    send"),
            "unknown",
        ),
        ("another handler wrote the state last", other.to_string(), "unknown"),
    ];
    let opts = Options { depth: 3, build: Some(builder), ..Options::default() };
    for (name, source, expected) in cases {
        std::fs::write(dir.path().join("app.contract"), source).unwrap();
        let answered = if name.starts_with("a reply") { 3 } else { 0 };
        let model = move || Closed(0, answered);
        let r = verify_with_native(dir.path(), &opts, exact_session::built_carrier(), model);
        let r = r.unwrap();
        assert_eq!(said(&r, Fact::Requests).0, expected, "{name}: {r}");
    }
}
