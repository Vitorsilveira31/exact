//! `details` and `summary` on Windows, without a window (LLP 1271.002).
#![cfg(feature = "standard")]
mod support;
use exact_plan::Plan;
use exact_scene::state;
use exact_windows::{
    tree::{Action, Element, Kind, Tree},
    Display, Held, Input, Program,
};
use exact_windows_api::{admit, App, Runner};
use exact_windows_app::Standard;
use exact_windows_editor::draft::Draft;
use support::*;

const PAGE: &str = r##"component App:
  state noted = false
  state draft = ""
  state saved = ""
  state more = false
  state agree = false
  state turns = 0
  action changed(e: ToggleEvent):
    turns = turns + 1
    noted = e.newState == "open"
  action unfold(e: ToggleEvent):
    more = e.newState == "open"
  action refuse:
    turns = turns + 10
  action flip:
    noted = !noted
  action write:
    noted = true
    focus("editor")
  action fold:
    more = !more
  action ask:
    showModal("ask")
  action type(value: string):
    draft = value
  action save(value: string):
    saved = value
  view:
    column width=300 gap=6 background-color="#ffffff":
      details open=noted toggle=changed:
        summary testId="note":
          text "Add note" testId="caption"
        textarea value=draft input=type change=save aria-label="Note" id="editor" testId="field" height=60 width="100%"
      details open=more toggle=unfold direction="rtl":
        summary testId="terms":
          text "Terms"
          input type="checkbox" bind=agree aria-label="Agree" testId="agree"
        details open=more toggle=unfold:
          summary "Inner" testId="inner"
          input aria-label="Deep" testId="deep"
      details open=false toggle=refuse:
        summary "Shut" testId="shut"
        input aria-label="Never" autofocus=true testId="never"
      input aria-label="Other" testId="other"
      button "Flip" press=flip testId="flip"
      button "Write" press=write testId="write"
      button "Ask" press=ask testId="open"
      button "Fold" press=fold aria-pressed=more testId="fold"
      column display=(more ? "none" : "flex"):
        input aria-label="Plain" testId="plain"
      column display="none":
        input aria-label="Unseen" autofocus=true testId="unseen"
      dialog id="ask" aria-label="Ask" testId="ask":
        details open=more toggle=unfold:
          summary "Why" disabled=agree testId="why"
          input aria-label="Reason" autofocus=true testId="reason"
        button "Send" press=fold testId="send"
      text `${turns} turns, ${agree}, ${saved}` testId="facts"
"##;

/// A page whose section has no field and no arrow, which the smallest program shows.
const PLAIN: &str = r##"component App:
  state open = false
  action changed(e: ToggleEvent):
    open = e.newState == "open"
  action flip:
    open = !open
  view:
    column width=300:
      details open=open toggle=changed:
        summary display="flex" testId="more":
          text "More"
        button "Done" press=flip testId="done"
"##;

fn compiled(page: &str) -> (std::path::PathBuf, App, Plan) {
    let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../../apps/apple-images");
    let app = exact_windows_api::describe(&root, false).unwrap();
    let folder = tempfile::tempdir().unwrap();
    let path = folder.path().join("app.contract");
    std::fs::write(&path, page).unwrap();
    let plan = match contract::compile_path_ported_for_target(&path, "windows") {
        Ok(contract::PortCompiled::Ordinary(plan, _)) => plan,
        Ok(_) => panic!("the page has no collection"),
        Err(errors) => panic!("{}", contract::format_compile_errors(&errors)),
    };
    (root, app, plan)
}

fn page() -> Display<Standard> {
    let (root, app, plan) = compiled(PAGE);
    launch(&root, app, plan, None, || {})
}

fn on(display: &Display<Standard>) -> Option<&str> {
    let focus = display.host.focus()?;
    let names = [
        "note", "field", "terms", "agree", "inner", "deep", "shut", "never", "other", "flip",
        "fold", "plain", "unseen", "ask", "why", "reason", "send",
    ];
    let found = names.iter().find(|n| display.host.find(n) == Some(focus));
    Some(found.unwrap_or_else(|| panic!("the focus is on node {focus}")))
}

fn focus(display: &mut Display<Standard>, name: &str) {
    let node = display.host.find(name);
    display.host.set_focus(node);
    show(display);
}

fn key(display: &mut Display<Standard>, name: &'static str, repeat: bool) {
    send(display, Input::Stroke(name, Held::default(), repeat));
}

fn facts(display: &Display<Standard>) -> String {
    display.host.text("facts").unwrap()
}

/// The controls that the frame shows, which are those that a key or a press can reach.
fn shown(display: &Display<Standard>, name: &str) -> bool {
    let node = display.host.find(name).unwrap();
    let frame = display.host.presented().unwrap();
    frame.controls.iter().any(|c| c.node == node)
}

fn element(tree: &Tree, name: &str) -> Option<Element> {
    tree.items.iter().find(|e| e.name == name).cloned()
}

#[test]
fn seeded_a_summary_opens_its_section_once_for_each_press() {
    let mut display = page();
    let closed = bounds(&display, "note");
    let other = bounds(&display, "other")[1];
    assert!(!shown(&display, "field"));

    // The whole row is one control.
    press(&mut display, closed[0] + closed[2] - 3, closed[1] + 3);
    assert_eq!(facts(&display), "1 turns, false, ");
    assert!(shown(&display, "field"));
    assert!(bounds(&display, "other")[1] >= other + 60);
    assert_eq!(on(&display), Some("note"));

    // A held key presses once.
    for (name, turns) in [("Enter", "2"), (" ", "3"), ("Enter", "4")] {
        for repeat in [false, true, true] {
            key(&mut display, name, repeat);
        }
        assert!(facts(&display).starts_with(turns), "{}", facts(&display));
    }
    assert!(!shown(&display, "field"));
    assert_eq!(bounds(&display, "other")[1], other);

    // The keyboard passes over what is closed.
    let mut stops = Vec::new();
    for _ in 0..5 {
        key(&mut display, "Tab", false);
        stops.push(on(&display).unwrap().to_owned());
    }
    assert_eq!(stops, ["terms", "agree", "shut", "other", "flip"]);

    // The app decides, and another action runs no `toggle`.
    click(&mut display, "shut");
    assert!(facts(&display).starts_with("14"));
    assert!(!shown(&display, "never"));
    click(&mut display, "flip");
    assert!(facts(&display).starts_with("14"));
    assert!(shown(&display, "field"));

    // A control in the summary takes its own press.
    click(&mut display, "agree");
    assert_eq!(facts(&display), "14 turns, true, ");
    assert!(!shown(&display, "inner"));
}

#[test]
fn seeded_the_arrow_stands_at_the_far_edge_and_turns() {
    let mut display = page();
    /// The box of the arrow's ink, and whether it points down.
    fn arrow(display: &Display<Standard>, name: &str, right: bool) -> ([i32; 2], bool) {
        let [x, y, w, h] = bounds(display, name);
        assert!(h >= 32, "{name} is {h} high");
        let from = if right { x + w - 16 } else { x };
        let ink = |x: i32, y: i32| pixel(display, x, y) != 0xffffff;
        let all = (y..y + h).flat_map(|y| (from..from + 16).map(move |x| (x, y)));
        let all: Vec<_> = all.filter(|&(x, y)| ink(x, y)).collect();
        let (first, last) = (all[0], all[all.len() - 1]);
        // A chevron that points down has its two ends in its first row and its tip in the last.
        let width = |row: i32| {
            let row = all.iter().filter(|p| p.1 == row).map(|p| p.0);
            row.clone().max().unwrap() - row.min().unwrap()
        };
        (
            [last.1 - first.1, y + h - last.1],
            width(first.1) > width(last.1),
        )
    }
    let (closed, down) = arrow(&display, "note", true);
    assert!((3..=8).contains(&closed[0]), "{closed:?}");
    assert!(down);
    // The label stays at the start.
    assert_eq!(bounds(&display, "caption")[0], bounds(&display, "note")[0]);
    assert!(arrow(&display, "terms", false).1);
    click(&mut display, "flip");
    click(&mut display, "fold");
    assert!(!arrow(&display, "note", true).1);
    assert!(!arrow(&display, "terms", false).1);
}

#[test]
fn seeded_a_section_that_closes_gives_the_focus_to_its_summary() {
    let mut display = page();
    // A field that nobody can see takes no focus when the page opens.
    assert_eq!(on(&display), None);
    click(&mut display, "note");
    click(&mut display, "field");
    assert_eq!(on(&display), Some("field"));
    let active = display.forms().active.unwrap();
    let mut draft = Draft::new(active.face.field, &active.published);
    let message = display.targets().draft(draft.edit(0..0, "Oat milk"));
    display.deliver(message, |frame, _| Ok(frame)).unwrap();
    show(&mut display);

    // The edit ends as it does when the focus moves, and the window keeps the editor's state.
    let flip = display.host.find("flip").unwrap();
    display.host.press(flip).unwrap();
    show(&mut display);
    assert_eq!(on(&display), Some("note"));
    assert_eq!(facts(&display), "1 turns, false, Oat milk");
    let forms = display.forms();
    assert!(forms.active.is_none());
    assert!(forms.mounted.contains(&active.face.field));

    // It comes back with its text and without the focus.
    key(&mut display, " ", false);
    assert!(shown(&display, "field"));
    assert_eq!(on(&display), Some("note"));
    let field = display.host.find("field").unwrap();
    assert_eq!(display.host.field_text(field), "Oat milk");

    // Focus elsewhere stays.
    focus(&mut display, "other");
    for _ in 0..3 {
        display.host.press(flip).unwrap();
        show(&mut display);
        assert_eq!(on(&display), Some("other"));
    }

    // An action can open a section and enter its field.
    assert!(!shown(&display, "field"));
    click(&mut display, "write");
    assert_eq!(on(&display), Some("field"));
    assert!(display.forms().active.is_some());

    // Of sections inside each other, the outermost closed one takes it.
    let fold = display.host.find("fold").unwrap();
    let [deep, terms] = ["deep", "terms"].map(|name| display.host.find(name).unwrap());
    assert_eq!(display.host.opener(deep), Some(terms));
    for inside in ["deep", "inner"] {
        display.host.press(fold).unwrap();
        show(&mut display);
        focus(&mut display, inside);
        assert_eq!(on(&display), Some(inside));
        display.host.press(fold).unwrap();
        show(&mut display);
        assert_eq!(on(&display), Some("terms"));
    }
    assert_eq!(display.host.opener(terms), None);

    // Content that hides after another button is no section of that button.
    focus(&mut display, "plain");
    display.host.press(fold).unwrap();
    show(&mut display);
    assert_ne!(on(&display), Some("fold"));
}

#[test]
fn seeded_a_page_without_fields_gives_the_focus_to_its_summary_too() {
    let (_, app, plan) = compiled(PLAIN);
    assert_eq!(admit(&plan, &app).unwrap(), Runner::Plain);
    let program = Program::admit(plan, "/").unwrap();
    let mut display = Display::open(&program, SIZE, 96, || {}).unwrap();
    let [more, done] = ["more", "done"].map(|name| display.host.find(name).unwrap());
    for (node, focus) in [(more, done), (done, more)] {
        display.host.press(node).unwrap();
        let message = display.targets().capture(Input::Expose);
        assert!(display.deliver(message, |frame, _| Ok(frame)).unwrap());
        if node == done {
            assert_eq!(display.host.focus(), Some(focus));
        }
        display.host.set_focus(Some(focus));
    }
}

#[test]
fn seeded_a_dialog_passes_over_its_closed_section() {
    let mut display = page();
    click(&mut display, "open");
    assert_eq!(on(&display), Some("why"));

    // A disabled summary takes no focus either.
    key(&mut display, "Escape", false);
    click(&mut display, "agree");
    click(&mut display, "open");
    assert_eq!(on(&display), Some("send"));

    // The dialog enters the field while the section is open.
    key(&mut display, "Escape", false);
    click(&mut display, "fold");
    click(&mut display, "open");
    assert_eq!(on(&display), Some("reason"));
    let send = display.host.find("send").unwrap();
    display.host.press(send).unwrap();
    show(&mut display);
    assert!(!shown(&display, "reason"));
    assert_eq!(on(&display), None);
}

#[test]
fn seeded_a_screen_reader_opens_and_closes_a_section() {
    let mut display = page();
    let watch = display.targets().watch();
    show(&mut display);
    let state_of = |tree: &Tree| {
        let summary = element(tree, "Add note").unwrap();
        assert_eq!(summary.kind, Kind::Button);
        summary.state & (state::EXPANDED | state::COLLAPSED)
    };
    let tree = watch.tree();
    assert_eq!(state_of(&tree), state::COLLAPSED);
    assert!(element(&tree, "Note").is_none());
    let id = element(&tree, "Add note").unwrap().id;
    let message = display.targets().act(id, Action::Press);
    display.deliver(message, |frame, _| Ok(frame)).unwrap();
    let tree = watch.tree();
    assert_eq!(state_of(&tree), state::EXPANDED);
    assert!(element(&tree, "Note").is_some());
    assert!(facts(&display).starts_with("1 turns"));
}
