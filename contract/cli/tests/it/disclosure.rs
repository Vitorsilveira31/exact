//! `details` and `summary`: what the compiler refuses, and a compiled disclosure that runs
//! its `toggle` action from the summary and keeps its content while it is closed.

use crate::exact_runner::{DataError, DataSource, Event, Kernel, Offer, Runner, Value};
use exact_kernel_style::PropId;

struct NoData;

impl DataSource for NoData {
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }
}

const NOTE: &str = r#"component App:
  state expanded = false
  state draft = ""
  state heard = ""
  action changed(e: ToggleEvent):
    heard = heard + `${e.oldState}>${e.newState} `
    expanded = e.newState == "open"
  action flip:
    expanded = !expanded
  view:
    column testId="root":
      details open=expanded toggle=changed testId="note":
        summary (draft == "" ? "Add note" : draft) testId="label"
        textarea bind=draft aria-label="Note" testId="field"
        text "Private" testId="hint"
      button "Flip" press=flip testId="flip"
      text heard testId="heard"
"#;

fn id(r: &Runner<NoData>, name: &str) -> u32 {
    let key = r.kernel().find_by_test_id(name)[0];
    r.kernel().node_by_key(key).unwrap().id
}

/// The height of the line of text in the disclosure's content.
fn height(r: &mut Runner<NoData>) -> f32 {
    let (root, hint) = (id(r, "root"), id(r, "hint"));
    let kernel = r.kernel_mut();
    let offer = Offer::definite(300.0, 600.0);
    kernel.compute_layout(root, offer).unwrap();
    kernel.node(hint).unwrap().frame.height
}

fn refused(from: &str, to: &str) -> String {
    let source = NOTE.replace(from, to);
    assert_ne!(source, NOTE, "nothing to replace: {from}");
    match contract::compile(&source) {
        Ok(_) => panic!("compiled:\n{source}"),
        Err(e) => format!("{} {}", e.id, e.message),
    }
}

#[test]
fn a_disclosure_that_state_cannot_follow_is_refused() {
    let label = "        summary (draft == \"\" ? \"Add note\" : draft) testId=\"label\"\n";
    let field = "        textarea bind=draft aria-label=\"Note\" testId=\"field\"\n";
    let first = "lower-details A `details` starts with its `summary`";
    let together = "lower-details `open` and `toggle` of a `details` come together";
    for (from, to, expected) in [
        (label.into(), String::new(), first),
        (format!("{label}{field}"), format!("{field}{label}"), first),
        (
            field.into(),
            format!("{field}{label}"),
            "lower-details A `details` has one `summary`",
        ),
        (
            field.into(),
            format!("{field}        if expanded:\n          summary \"Two\"\n"),
            "lower-details A `details` has one `summary`",
        ),
        (
            "      button".into(),
            "      summary \"Alone\"\n      button".into(),
            "lower-details Put `summary` directly inside a `details`",
        ),
        ("open=expanded ".into(), String::new(), together),
        (" toggle=changed".into(), String::new(), together),
        (
            "open=expanded".into(),
            "open=draft".into(),
            "lower-details `open` of a `details` is true or false; this is `string`",
        ),
        (
            "testId=\"label\"".into(),
            "testId=\"label\" press=flip".into(),
            "lower-details A `summary` runs the `toggle` of its `details`",
        ),
        (
            "testId=\"label\"".into(),
            "testId=\"label\" aria-expanded=expanded".into(),
            "lower-details A `details` tells by itself whether it is open",
        ),
        (
            "testId=\"note\"".into(),
            "testId=\"note\" aria-expanded=expanded".into(),
            "lower-details A `details` tells by itself whether it is open",
        ),
    ] {
        let message = refused(&from, &to);
        assert!(message.starts_with(expected), "{to}: {message}");
    }
}

#[test]
fn a_host_without_the_element_names_what_to_write() {
    let check = |host| {
        let path = std::path::Path::new("app.contract");
        contract::CompileSession::new().check_path_source_for_target(path, NOTE, Some(host))
    };
    for host in ["ios", "macos", "linux", "android", "windows"] {
        let report = check(host);
        let refusal = &report.diagnostics[0].error;
        let instead = "a `button` with `aria-expanded=open`";
        assert_eq!(refusal.id, "lower-details", "{host}");
        assert!(refusal.message.contains(instead), "{}", refusal.message);
    }
    assert!(check("web").ok);
}

#[test]
fn the_summary_runs_toggle_and_a_closed_disclosure_keeps_its_draft() {
    let plan = contract::compile(NOTE).unwrap_or_else(|e| panic!("{e}"));
    let kernel = Kernel::with_monospace();
    let mut r = Runner::boot(plan, NoData, kernel, Default::default(), "/").unwrap();
    let heard = |r: &Runner<NoData>| r.slot("heard").unwrap().as_str().unwrap().to_owned();
    let (label, field, flip) = (id(&r, "label"), id(&r, "field"), id(&r, "flip"));
    assert_eq!(height(&mut r), 0.0, "closed content takes no room");

    r.dispatch(label, Event::Press).unwrap();
    assert_eq!(heard(&r), "closed>open ");
    assert!(height(&mut r) > 0.0, "the note opens");
    let summary = r.kernel().node(label).unwrap();
    assert_eq!(
        summary.props.bool(PropId::AccessibilityExpanded),
        Some(true)
    );

    let draft = "Milk\nBread";
    r.dispatch(field, Event::Input(draft.into())).unwrap();
    r.dispatch(label, Event::Press).unwrap();
    assert_eq!(heard(&r), "closed>open open>closed ");
    assert_eq!(height(&mut r), 0.0, "the note closes");

    // Another action opens it. The field is the same one, and `toggle` does not run.
    r.dispatch(flip, Event::Press).unwrap();
    assert_eq!(heard(&r), "closed>open open>closed ");
    assert_eq!(id(&r, "field"), field);
    let shown = r.kernel().node(field).unwrap();
    assert_eq!(shown.props.str(PropId::Value), Some(draft));
}
