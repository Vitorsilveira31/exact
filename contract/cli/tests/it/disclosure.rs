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
    let tv = check("tvos");
    let terminal = contract::compile_terminal(NOTE).unwrap_err();
    for refusal in [&tv.diagnostics[0].error, &terminal] {
        let instead = "a `button` with `aria-expanded=open`";
        assert_eq!(refusal.id, "lower-details");
        assert!(refusal.message.contains(instead), "{}", refusal.message);
    }
    for host in ["web", "linux", "android", "windows"] {
        assert!(check(host).ok, "{host}");
    }
}

/// The symbols that `source` draws for `host`, before and after a press on its summary.
fn symbols(source: &str, host: &str) -> Result<[Option<String>; 2], String> {
    let dir = std::env::temp_dir().join(format!("exact3-disclosure-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("app.contract");
    std::fs::write(&path, source).unwrap();
    let compiled = contract::compile_path_ported_for_target(&path, host);
    std::fs::remove_dir_all(dir).unwrap();
    let plan = match compiled {
        Ok(contract::PortCompiled::Ordinary(plan, _)) => plan,
        Ok(_) => panic!("expected an ordinary plan"),
        Err(e) => return Err(format!("{} {}", e[0].id, e[0].message)),
    };
    let kernel = Kernel::with_monospace();
    let mut r = Runner::boot(plan, NoData, kernel, Default::default(), "/").unwrap();
    let label = id(&r, "label");
    let shown = |r: &Runner<NoData>| {
        let children = r.kernel().node(label).unwrap().children().to_vec();
        // These draw it at the far edge.
        let at = if matches!(host, "ios" | "android" | "windows") {
            children.last()
        } else {
            children.first()
        };
        let image = r.kernel().node(*at?).unwrap();
        image.props.str(PropId::ImageSource).map(str::to_owned)
    };
    let closed = shown(&r);
    r.dispatch(label, Event::Press).unwrap();
    Ok([closed, shown(&r)])
}

#[test]
fn a_native_summary_shows_the_symbol_unless_its_author_lays_it_out() {
    let chevrons = ["forward-chevron", "sf/chevron.down"];
    let arrows = [
        "sf/arrowtriangle.forward.fill",
        "sf/arrowtriangle.down.fill",
    ];
    let material = [
        "icon||0 0 24 24|M16.59 8.59 12 13.17 7.41 8.59 6 10l6 6 6-6Z|",
        "icon||0 0 24 24|M12 8l-6 6 1.41 1.41L12 10.83l4.59 4.58L18 14Z|",
    ];
    let winui = [
        "icon|chevron.down|0 0 16 16|M3.35 5.65 8 10.3l4.65-4.65.7.7L8 11.7 2.65 6.35Z|",
        "icon|chevron.up|0 0 16 16|M3.35 10.35 8 5.7l4.65 4.65.7-.7L8 4.3 2.65 9.65Z|",
    ];
    for (host, drawn) in [
        ("macos", chevrons),
        ("ios", chevrons),
        ("linux", arrows),
        ("android", material),
        ("windows", winui),
    ] {
        let drawn = drawn.map(|s| Some(format!("symbol:{s}")));
        assert_eq!(symbols(NOTE, host), Ok(drawn), "{host}");
        let laid_out = NOTE.replace("testId=\"label\"", "testId=\"label\" display=\"flex\"");
        assert_eq!(symbols(&laid_out, host), Ok([None, None]), "{host}");
        let styled = NOTE.replace("testId=\"label\"", "testId=\"label\" class=Bar");
        let styled = styled + "\nstyle Bar\n  display = \"flex\"\n";
        assert_eq!(symbols(&styled, host), Ok([None, None]), "{host}");
        // Only a browser can hold the state.
        let unheld = NOTE.replace("open=expanded toggle=changed ", "");
        let refusal = symbols(&unheld, host).unwrap_err();
        let expected = "lower-details Only a browser keeps the state of a `details`.";
        assert!(refusal.starts_with(expected), "{refusal}");
    }
    assert_eq!(symbols(NOTE, "web"), Ok([None, None]));
}

#[test]
fn a_grouped_disclosure_is_one_row_with_its_content_at_the_inset() {
    let (view, note) = NOTE.split_once("      details").unwrap();
    let note = note.split_once("      button").unwrap().0;
    let note = format!("      details{note}").replace("\n  ", "\n      ");
    let source = format!(
        "{view}      list listStyle=\"inset-grouped\":\n        section:\n          row testId=\"above\":\n            text \"Add note\"\n    {note}"
    );
    let source = source.trim_end().to_owned() + "\n";
    let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{e}\n{source}"));
    let kernel = Kernel::with_monospace();
    let mut r = Runner::boot(plan, NoData, kernel, Default::default(), "/").unwrap();
    let names = ["above", "note", "label", "field"];
    let [above, note, label, field] = names.map(|name| id(&r, name));
    let frames = |r: &mut Runner<NoData>| {
        height(r);
        let frame = |node| r.kernel().node(node).unwrap().frame;
        [above, note, label, field].map(frame)
    };
    let [above, closed, cell, _] = frames(&mut r);
    assert_eq!((closed.height, closed.width), (above.height, above.width));
    assert_eq!((cell.height, cell.width), (above.height, above.width));
    r.dispatch(label, Event::Press).unwrap();
    let [_, open, cell, field] = frames(&mut r);
    assert_eq!(cell.height, above.height, "the content is not in the cell");
    assert!(open.height > above.height + field.height, "{open:?}");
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
