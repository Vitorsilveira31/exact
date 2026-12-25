//! A component whose root is an `if` keeps one body, and each use shows the arm of its props.

use super::bare_actions::{shares_alike, uses};
use super::{accepted, assert_both_refused, compile_both_source};

const CARDS: &str = r#"component App:
  state on = true
  state wide = 1
  state items = ["a", "b"]
  state log = ""
  action flip:
    on = !on
  action grow:
    wide = wide + 1
    items = items.concat(["c"])
  action pick(id: string):
    log = `${log}${id}`
  view:
    column:
      text log
      button "Flip" press=flip testId="flip"
      button "Grow" press=grow testId="grow"
      Card(title="A", on=on, wide=wide, pick=pick)
      Card(title="B", on=!on, wide=wide, pick=pick)
      row gap=4:
        text "before"
        Card(title="C", on=on, wide=3, pick=pick)
        text "after"
      for item in items key=item:
        Card(title=item, on=on, wide=wide, pick=pick)
      if on:
        Card(title="D", on=wide > 1, wide=wide, pick=pick)
component Card(title: string, on: bool, wide: number, pick: action(string)):
  state taps = 0
  action tap:
    taps = taps + 1
    pick(title)
  view:
    if on:
      column padding=12:
        button press=tap testId=`tap-${title}` appearance="none":
          text `${title}${taps}`
        text title aria-label=title
    elif wide > 2:
      row padding=wide:
        text `${title}${taps}`
"#;

const STEPS: &str = r#"test "each arm":
  tap "tap-A"
  tap "tap-A"
  tap "tap-b"
  tap "flip"
  tap "tap-B"
  tap "grow"
  tap "tap-B"
  tap "grow"
  tap "flip"
  tap "tap-A"
  tap "tap-D"
"#;

#[test]
fn an_if_at_the_root_shares_one_body() {
    shares_alike("cards", &format!("{CARDS}{STEPS}"), &[("Card", 5)]);
    shares_alike("every press", CARDS, &[("Card", 5)]);
}

#[test]
fn an_if_at_the_root_needs_four_calls() {
    let page = |calls: usize, nested: &str, view: &str| {
        let calls = "      Note(on=on)\n".repeat(calls);
        format!(
            "component App:\n  state on = true\n  view:\n    column:\n{calls}{nested}component Note(on: bool):\n  view:\n{view}"
        )
    };
    let plain = "    if on:\n      text \"on\"\n    else:\n      row:\n        text \"off\"\n";
    let styled = format!(
        "    with style(color=\"red\"):\n{}",
        plain.replace("    ", "      ")
    );
    let nested = "      Pair(on=on)\n      Pair(on=!on)\ncomponent Pair(on: bool):\n  view:\n    row:\n      text \"pair\"\n      Note(on=on)\n";
    for (name, view) in [("plain", plain), ("in a `with style`", &styled)] {
        shares_alike(name, &page(4, "", view), &[("Note", 4)]);
        for (calls, nested) in [(3, ""), (2, nested)] {
            let (shared, _) = accepted(&page(calls, nested, view));
            let shared = uses(&shared);
            assert!(
                !shared.iter().any(|(c, _)| *c == "Note"),
                "{name}: {shared:?}"
            );
        }
    }
}

/// A component that can be empty leaves the header after it the first content of the route.
#[test]
fn a_header_after_an_empty_arm_is_the_bar_of_its_route() {
    for arm in ["", "    else:\n      text \"ready\"\n"] {
        let source = format!(
            r#"routes nav:
  home "/":
    edit "/edit" modal
component App:
  state failed = false
  action save:
    nav = back(nav)
  view:
    main navigationKey=`${{top(nav).id}}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${{e.id}}`:
          Note(failed=failed)
          header:
            h1 "Editor"
            button "Save" press=save -exact-return-presses="default"
          Note(failed=failed)
          Note(failed=!failed)
          Note(failed=failed)
component Note(failed: bool):
  view:
    if failed:
      text "failed"
{arm}"#
        );
        if arm.is_empty() {
            shares_alike("an empty arm", &source, &[("Note", 4)]);
        } else {
            assert_both_refused(compile_both_source(&source).unwrap(), "lower-attr-tag");
        }
    }
}

/// A refusal of the argument of one call or of an arm reads as it does with the calls expanded.
#[test]
fn an_arm_is_refused_as_in_an_expanded_call() {
    for (id, size, arm) in [
        ("lower-attr-value", -3, "column padding=size"),
        ("lower-animation-name", 3, "column animation=\"missing 1s\""),
    ] {
        let source = format!(
            r#"component App:
  state on = true
  view:
    column:
      Card(on=on, size=1)
      Card(on=!on, size=2)
      Card(on=on, size=4)
      Card(on=on, size={size})
component Card(on: bool, size: number):
  view:
    if on:
      {arm}:
        text `${{size}}`
    else:
      text "off"
"#
        );
        assert_both_refused(compile_both_source(&source).unwrap(), id);
    }
}
