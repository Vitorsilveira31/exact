//! An action that a control offers to assistive technology, run by its name (LLP 1114.008).
use super::*;

const STEPPER: &str = r#"component App:
  state count = 3
  state locked = false
  state shown = true
  state far = 0
  action add:
    count = count + 1
  action adjust(key: string):
    if key == "ArrowUp":
      count = count + 1
  action reset:
    count = 1
  action lock:
    locked = !locked
  action hide:
    shown = false
  action start:
    focus("qty")
  action grow:
    far = 1e308 * (count * 10)
  view:
    column:
      column role="spinbutton" tabindex=0 keydown=adjust id="qty" aria-label="Quantity" aria-valuenow=count aria-actions="more reset broken" testId="qty":
        text `${count}` testId="count"
      button "Reset quantity" id="reset" press=reset disabled=locked
      if shown:
        button "Add one" id="more" press=add
      button "Break" id="broken" press=grow
      button "Lock" press=lock testId="lock"
      button "Hide" press=hide testId="hide"
      button "Start" press=start testId="start"
      text "Plain" testId="plain"
      column aria-hidden=true:
        text "Unheard" testId="unheard"
"#;

#[test]
fn an_action_runs_by_its_name_and_leaves_the_focus() {
    let suite = r#"test "reset":
  tap "start"
  type "qty" key "ArrowUp"
  expect text "count" == "4"
  tap "qty" action "Reset quantity"
  expect text "count" == "1"
  expect focused "qty"
  tap "qty" action "Add one"
  expect text "count" == "2"
test "refused":
  tap "qty" action "Break" expect refusal
  tap "lock"
  tap "qty" action "Reset quantity" expect refusal
  expect text "count" == "3"
"#;
    let outcome = run_fixture(STEPPER, suite);
    assert_eq!(outcome.text, "2 tests, 0 failed", "{:?}", outcome.findings);
}

/// The step fails, and what it says contains `why`.
fn fails(app: &str, steps: &str, why: &str) {
    let outcome = run_fixture(app, &format!("test \"wrong\":\n  {steps}\n"));
    let found = failures(&outcome);
    assert!(
        found[0].1.first().is_some_and(|f| f.contains(why)),
        "{steps}: {found:?}"
    );
}

#[test]
fn seeded_an_action_that_is_not_offered_names_those_that_are() {
    let offers =
        r#""qty" offers no action "Reset". It offers "Add one", "Reset quantity", "Break""#;
    for (steps, why) in [
        (r#"tap "qty" action "Reset""#, offers),
        // A wrong name is no refusal.
        (r#"tap "qty" action "Reset" expect refusal"#, offers),
        (
            "tap \"hide\"\n  tap \"qty\" action \"Add one\"",
            r#"It offers "Reset quantity", "Break""#,
        ),
        (
            "tap \"lock\"\n  tap \"qty\" action \"Reset quantity\"",
            "the button of that action is disabled",
        ),
        (r#"tap "qty" action "Break""#, "was refused"),
        (
            r#"tap "qty" action "Add one" expect refusal"#,
            "it was accepted",
        ),
        (r#"tap "plain" action "Reset""#, "It offers none now"),
        (
            r#"tap "unheard" action "Reset""#,
            "no screen reader reaches",
        ),
        (r#"tap "gone" action "Reset""#, r#"no control "gone""#),
    ] {
        fails(STEPPER, steps, why);
    }
}

#[test]
fn a_row_offers_its_own_buttons_and_its_swipe_actions() {
    let app = r#"component App:
  state log = ""
  action note(what: string):
    log = `${log}${what} `
  view:
    column:
      text log testId="log"
      for name in ["a", "b"] key=name:
        row:
          text name testId=name aria-actions="play"
          button "Play" id="play" press=note(`play-${name}`)
      column:
        row delete=note("delete") testId="card" height=40:
          text "Card" testId="title"
      scroll swipeContent="content" swipeTrailing=SwipeActions(ids=["flag"]) width=200 height=60:
        row id="content" width=200 height=50 flex-shrink=0:
          text "Row" testId="swiped"
        button "Flag" id="flag" width=100 height=50 flex-shrink=0 press=note("flag")
"#;
    let suite = r#"test "rows":
  tap "b" action "Play"
  tap "a" action "Play"
  tap "title" action "Delete"
  tap "swiped" action "Flag"
  expect text "log" == "play-b play-a delete flag "
"#;
    let outcome = run_fixture(app, suite);
    assert_eq!(outcome.text, "1 tests, 0 failed", "{:?}", outcome.findings);
}
