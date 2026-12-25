//! `lower-unheard-failure`: a request that a person starts and whose failure nothing says.

const SOURCES: &str = r#"type Begun = { id: string }
type Sent = { ok: bool }
source begin(name: string) -> Begun:
  url "https://choir.example/begin"
  method "POST"
  body json
source part(at: number) -> Sent:
  url "https://choir.example/part"
  method "POST"
  body json
"#;

/// Sends a take part by part, each from the answer to the one before. A task asks again when
/// the answer says that the server is busy.
const TAKE: &str = r#"component App:
  state uploading = false
  state again = false
  state at = 0
  state note = ""
  mutation begun as shape Begun then sendPart
  mutation sent as shape Sent then landed
  task retry when uploading && again:
    after(450, sendPart)
  action keep:
    if !uploading:
      again = false
      uploading = true
      send begun = begin("Take 1")
  action sendPart:
    again = false
    send sent = part(at)
  action landed:
    if match sent { case some(s) => s.ok, case none => false }:
      uploading = false
    else:
      again = true
      note = "Could not send. Trying again."
  action type(value: string):
    note = value
  view:
    column:
      text note
      button "Keep" press=keep disabled=uploading
"#;

fn named(app: &str) -> Vec<String> {
    let source = format!("{SOURCES}{app}");
    let (result, warnings) = contract::compile_warned(&source);
    result.unwrap_or_else(|e| panic!("{e}\n{source}"));
    (warnings.into_iter())
        .filter(|w| w.id == "lower-unheard-failure")
        .map(|w| w.message)
        .collect()
}

/// [`TAKE`] with each `(from, to)` replaced.
fn take(edits: &[(&str, &str)]) -> String {
    edits.iter().fold(TAKE.to_owned(), |app, (from, to)| {
        assert!(app.contains(from), "{from}");
        app.replace(from, to)
    })
}

const BUTTON: &str = "      button \"Keep\" press=keep disabled=uploading\n";

#[test]
fn an_upload_that_only_an_answer_ends_is_named_once_with_each_request() {
    let said = "nothing reads the failure of `begun`, `sent`. `then` runs only after a good answer, so after a lost connection the person who pressed hears nothing, and any state set for the request stays set. Add `on failed(e):` that says what happened and sets the state back, or show `failed(begun)`";
    let keep = "component Keep(busy: bool, go: action):\n  view:\n    button \"Keep\" press=go disabled=busy\n";
    let one = format!("      Keep(busy=uploading, go=keep)\n{keep}");
    // The checker may leave a plain component with eight uses unexpanded.
    let plain =
        "component Keep(go: action):\n  view:\n    button \"Keep\" press=go appearance=\"none\"\n";
    let many = format!("{}{plain}", "      Keep(go=keep)\n".repeat(8));
    let field = "      input value=note change=type submit=keep aria-label=\"Take\"\n";
    for button in [BUTTON, &one, &many, field] {
        let app = take(&[(BUTTON, button)]);
        assert_eq!(named(&app), [said], "{app}");
    }
}

#[test]
fn only_the_requests_whose_failure_is_not_read_are_named() {
    let on_failed = "then sendPart\n    on failed(e):\n      uploading = false\n";
    let shown = |line: &str| take(&[(BUTTON, &format!("{line}{BUTTON}"))]);
    for (app, left) in [
        (take(&[("then sendPart\n", on_failed)]), "`sent`"),
        (shown("      if failed(sent):\n        text \"Not sent\"\n"), "`begun`"),
        (shown("      if sent is Failed:\n        text \"Not sent\"\n"), "`begun`"),
        (shown("      text (match failure(begun) { case some(f) => f.message, case none => \"\" })\n"), "`sent`"),
        (shown("      match begun:\n        case Failed(e):\n          text e.message\n        case Pending:\n          text \"Sending\"\n        case Ok(v):\n          text v.id\n        case Idle:\n          text \"\"\n"), "`sent`"),
        (shown("      text (match sent { case Failed(e) => e.message, case Pending => \"\", case Ok(v) => \"\", case Idle => \"\" })\n"), "`begun`"),
        (shown("      if !pending(sent) && uploading:\n        text \"Not confirmed\"\n"), "`begun`"),
        (shown("      if !pending(sent):\n        text \"Ready\"\n"), "`begun`, `sent`"),
        // Neither waiting nor the answer says that it failed.
        (shown("      if begun is Pending || pending(sent):\n        text \"Sending\"\n"), "`begun`, `sent`"),
    ] {
        let named = named(&app);
        assert!(
            named.len() == 1 && named[0].starts_with(&format!("nothing reads the failure of {left}.")),
            "{named:?}\n{app}"
        );
    }
    let both = "      if failed(begun) || failed(sent):\n        text \"Not sent\"\n";
    assert_eq!(named(&shown(both)), [""; 0]);
}

#[test]
fn a_request_that_no_person_waits_for_is_quiet() {
    // A timer sends it.
    let timer = "  task turn mount:\n    every(5000, keep)\n  action keep:\n";
    let timed = take(&[("  action keep:\n", timer), (BUTTON, "")]);
    // Nothing follows from its answer.
    let forgotten = take(&[(" then sendPart", ""), (" then landed", "")]);
    // The app's own function answers it.
    let own = take(&[("begin(\"Take 1\")", "start(1)"), ("part(at)", "store(at)")]);
    for app in [timed, forgotten, own] {
        assert_eq!(named(&app), [""; 0], "{app}");
    }
}
