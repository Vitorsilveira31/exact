//! Cards that hold a copy of a child that reads the viewport, and cards in a `dialog`.

use super::bare_actions::{shares_alike, uses};
use super::{accepted, boot, find_by_test_id, same};
use exact_runner::Event;

use super::exact_runner;

const NOTES: &str = r#"type Viewport = { width: number }
component App:
  state log = ""
  action pick(id: string):
    log = `${log}${id}`
  view:
    column:
      text log
      Card(title="a", pick=pick)
      Card(title="b", pick=pick)
      column a11y-merge=true testId="merged":
        Card(title="c", pick=pick)
component Note(note: string):
  resource viewport = exactViewport() as shape Viewport
  derive size = viewport.width > 600 ? "wide" : "narrow"
  view:
    row role="note":
      text `${note} ${size}` aria-label=`${note} is ${size}`
      if viewport.width > 600:
        text `${viewport.width}`
component Card(title: string, pick: action(string)):
  state taps = 0
  action tap:
    taps = taps + 1
    pick(title)
  view:
    column:
      button press=tap testId=title appearance="none":
        text `${title}${taps}`
      Note(note=title)
      if taps > 0:
        Note(note=`${title} again`)
"#;

#[test]
fn a_copied_child_reads_the_viewport_of_now() {
    let source = NOTES.replace(
        "      column a11y-merge=true testId=\"merged\":\n        Card(title=\"c\", pick=pick)\n",
        "      Card(title=\"c\", pick=pick)\n",
    );
    shares_alike("notes", &source, &[("Card", 3)]);
    let (shared, inline) = accepted(&source);
    assert_eq!(shared.resources.len(), 1);
    let [mut a, mut b] = [shared, inline].map(|plan| boot(plan.redecode().unwrap()).unwrap());
    for (step, width) in [601., 600., 1024., 320.].into_iter().enumerate() {
        a.set_viewport(width, 800.).unwrap();
        b.set_viewport(width, 800.).unwrap();
        same(&mut a, &mut b, &format!("at {width}")).unwrap();
        let card = ["a", "b", "a", "c"][step];
        let button = find_by_test_id(&a, card).unwrap();
        a.dispatch(button, Event::Press).unwrap();
        b.dispatch(button, Event::Press).unwrap();
        same(&mut a, &mut b, &format!("{card} pressed at {width}")).unwrap();
    }
}

/// The label of an element that merges its text belongs to the caller, which cannot see the
/// viewport of a child in a shared body.
#[test]
fn a_merged_label_with_the_viewport_of_a_child_reads_as_expanded() {
    let source = r#"type Viewport = { width: number }
component App:
  view:
    column:
      Panel(name="a")
      Panel(name="b")
      column a11y-merge=true:
        Card(name="c")
component Panel(name: string):
  view:
    column a11y-merge=true testId=name:
      text name
      Card(name=name)
component Card(name: string):
  view:
    column:
      text name
      Note()
component Note:
  resource viewport = exactViewport() as shape Viewport
  view:
    row role="note":
      text `${viewport.width}`
"#;
    let (shared, inline) = accepted(source);
    let [mut a, mut b] = [shared, inline].map(|plan| boot(plan.redecode().unwrap()).unwrap());
    for width in [601., 320.] {
        a.set_viewport(width, 800.).unwrap();
        b.set_viewport(width, 800.).unwrap();
        same(&mut a, &mut b, &format!("at {width}")).unwrap();
    }
}

const DIALOGS: &str = r#"component App:
  state log = ""
  action pick(id: string):
    log = `${log}${id}`
  view:
    column:
      text log
      button "Open" commandfor="one" command="show-modal" testId="open"
      Card(title="a", pick=pick)
      dialog id="one" aria-label="One":
        Card(title="b", pick=pick)
      dialog id="two" aria-label="Two" closedby="any":
        column:
          Card(title="c", pick=pick)
          for id in ["d", "e"] key=id:
            Card(title=id, pick=pick)
          button "Close" commandfor="two" command="close"
component Card(title: string, pick: action(string)):
  state taps = 0
  action tap:
    taps = taps + 1
    pick(title)
  view:
    column:
      button press=tap testId=title:
        text `${title}${taps}`
      if taps > 1:
        input aria-label=title testId=`${title}-field`
test "in and out of the dialogs":
  tap "a"
  tap "b"
  tap "b"
  tap "d"
  tap "e"
  tap "open"
  tap "c"
"#;

#[test]
fn a_card_in_a_dialog_shares_the_body_of_the_page() {
    shares_alike("dialogs", DIALOGS, &[("Card", 4)]);
}

/// The web finds the dialog that a button closes among the elements around the button, so the
/// button has to be in the dialog's own tree.
#[test]
fn a_button_that_closes_its_dialog_stays_in_it() {
    let page = |dialog: &str| {
        format!(
            r#"component App:
  view:
    column:
      Frame():
        text "a"
      Frame():
        text "b"
      dialog id="one" aria-label="One":
        column:
{dialog}component Frame:
  slot
  view:
    column padding=4:
      children
component Done(label: string):
  view:
    button label commandfor="one" command="close" appearance="none"
component Foot(label: string):
  view:
    row:
      Done(label=label)
"#
        )
    };
    for (dialog, frames) in [
        ("          Frame():\n            text \"c\"\n", 3),
        (
            "          Done(label=\"x\")\n          Done(label=\"y\")\n",
            2,
        ),
        (
            "          Foot(label=\"x\")\n          Foot(label=\"y\")\n",
            2,
        ),
        ("          Frame():\n            Done(label=\"x\")\n", 2),
        (
            "          Frame():\n            button \"x\" commandfor=\"one\" command=\"close\"\n",
            2,
        ),
    ] {
        shares_alike(dialog, &page(dialog), &[("Frame", frames)]);
    }
}

#[test]
fn an_alert_keeps_its_own_rows() {
    let source = r#"component App:
  state asked = 0
  action ask:
    asked = asked + 1
  view:
    column:
      Line(label="a")
      Line(label="b")
      dialog id="sure" role="alertdialog" aria-label="Sure?":
        Line(label="c")
        button "Yes" press=ask commandfor="sure" command="close"
        button "No" commandfor="sure" command="close"
component Line(label: string):
  view:
    text label
"#;
    let (shared, _) = accepted(source);
    assert_eq!(uses(&shared), [("Line", 2)]);
}

/// The web finds the element that a constant reference names in the tree of the reference, which
/// a shared body is not part of. A page that names nothing shares each of these components.
#[test]
fn a_component_with_an_id_that_the_page_names_stays_inline() {
    let page = |named: &str, id: &str, calls: &str, body: &str| {
        format!(
            r#"type Viewport = {{ width: number }}
component App:
  state log = ""
  action pick(id: string):
    log = `${{log}}${{id}}`
  view:
    column:
      text log
      column role="region" {named}="{id}":
        text "region"
{calls}{body}"#
        )
    };
    let two = "      Box(id=\"a\", pick=pick)\n      Box(id=\"b\", pick=pick)\n";
    let dialog = "      dialog id=\"d\" aria-label=\"D\":\n        Box(id=\"a\", pick=pick)\n        Box(id=\"b\", pick=pick)\n";
    for (name, calls, body) in [
        (
            "in a dialog",
            dialog,
            "component Box(id: string, pick: action(string)):\n  view:\n    column:\n      text id id=id\n      button press=pick(id) testId=id appearance=\"none\":\n        text \"go\"\n",
        ),
        (
            "a statement",
            two,
            "component Box(id: string, pick: action):\n  action go:\n    pick(id)\n  view:\n    column:\n      text id id=id\n      button press=go testId=id appearance=\"none\":\n        text \"go\"\n",
        ),
        (
            "a list",
            two,
            "component Box(id: string, pick: action(string)):\n  view:\n    list id=id height=90:\n      button press=pick(id) testId=id appearance=\"none\":\n        text id\n",
        ),
        (
            "a child that reads the viewport",
            two,
            "component Box(id: string, pick: action(string)):\n  view:\n    column id=id:\n      button press=pick(id) testId=id appearance=\"none\":\n        text id\n      Wide()\ncomponent Wide:\n  resource viewport = exactViewport() as shape Viewport\n  view:\n    row role=\"note\":\n      text `${viewport.width}`\n",
        ),
    ] {
        shares_alike(name, &page("aria-label", "x", calls, body), &[("Box", 2)]);
        let (plan, _) = accepted(&page("aria-labelledby", "b", calls, body));
        assert!(plan.component_uses.is_empty(), "{name}: {:?}", uses(&plan));
    }
}

/// A native sheet that holds one `scroll` is a flex column, also when a component draws it.
#[test]
fn a_sheet_that_a_component_scrolls_stays_a_column() {
    let arms = "    if long:\n      scroll max-height=300:\n        text title\n    else:\n      scroll max-height=90:\n        text title\n";
    for (view, uses) in [
        ("    scroll max-height=300:\n      text title\n", 4),
        (arms, 4),
        ("    column:\n      text title\n", 4),
    ] {
        let source = format!(
            r#"component App:
  state long = true
  view:
    column:
      dialog id="one" aria-label="One":
        Body(title="a", long=long)
      dialog id="two" aria-label="Two":
        if long:
          Body(title="b", long=long)
        else:
          Body(title="c", long=long)
      Body(title="d", long=long)
component Body(title: string, long: bool):
  view:
{view}"#
        );
        shares_alike(view, &source, &[("Body", uses)]);
    }
}
