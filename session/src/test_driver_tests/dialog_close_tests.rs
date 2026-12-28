//! The `close` action of a dialog that an action closes with `close(id)`.
use super::*;

const PAGE: &str = r#"component App:
  state pending: string? = none
  state log = ""
  state again = false
  state typed = ""
  derive target = match pending { case some(id) => id, case none => "" }
  action ask(id: string):
    pending = some(id)
  action leave:
    close("remove")
  action drop:
    pending = none
  action follow:
    again = true
    close("remove")
  action finish:
    log = `${log}${target};`
    if again:
      again = false
      pending = some("C")
  action told:
    log = `${log}told;`
  action flash:
    showModal("notice")
    close("notice")
  action reopen:
    close("notice")
    showModal("notice")
  action field(v: string):
    typed = v
    close("notice")
  action loop:
    showModal("loop")
    close("loop")
  view:
    column:
      button "Ask A" press=ask("A")
      button "Notice" command="show-modal" commandfor="notice"
      button "Stray" press=leave
      button "Flash" press=flash
      button "Loop" press=loop
      dialog id="remove" bind=pending close=finish aria-label="Remove":
        text target testId="target"
        button "Leave" press=leave
        button "Other" press=ask("B")
        button "Drop" press=drop
        button "Follow" press=follow
        button "Both" press=leave command="close" commandfor="remove"
      dialog id="notice" close=told aria-label="Notice":
        button "Reopen" press=reopen
        input value=typed input=field aria-label="Name" testId="name"
      dialog id="loop" close=loop aria-label="Loop":
        text "Loop"
"#;

#[test]
fn seeded_a_close_call_runs_the_close_action_once() {
    let outcome = run_fixture(
        PAGE,
        r#"test "a bound dialog clears its item":
  tap "Ask A"
  expect text "target" == "A"
  tap "Leave"
  expect state pending == none
  expect state log == "A;"
  tap "Ask A"
  tap "Leave"
  expect state log == "A;A;"

test "the button's own close adds no second event":
  tap "Ask A"
  tap "Both"
  expect state pending == none
  expect state log == "A;"

test "the next item replaces the last without a close":
  tap "Ask A"
  tap "Other"
  expect text "target" == "B"
  expect state log == ""
  tap "Leave"
  expect state log == "B;"

test "an assignment of none runs no action":
  tap "Ask A"
  tap "Drop"
  expect state pending == none
  expect state log == ""

test "the close action opens the dialog for another item":
  tap "Ask A"
  tap "Follow"
  expect state log == "A;"
  expect text "target" == "C"
  tap "Leave"
  expect state log == "A;C;"

test "a closed dialog has nothing to report":
  tap "Stray"
  expect state log == ""

test "every close of a plain dialog counts":
  tap "Flash"
  expect state log == "told;"
  tap "Notice"
  tap "Reopen"
  expect state log == "told;told;"
  type "name" "x"
  expect state typed == "x"
  expect state log == "told;told;told;"
"#,
    );
    for (test, problems) in failures(&outcome) {
        assert!(problems.is_empty(), "{test}: {problems:?}");
    }
}

#[test]
fn close_actions_that_never_settle_fail_the_test() {
    let outcome = run_fixture(PAGE, "test \"loop\":\n  tap \"Loop\"\n");
    let ran = failures(&outcome);
    let [(_, problems)] = ran.as_slice() else {
        panic!("{ran:?}")
    };
    assert!(
        format!("{problems:?}").contains("Tap was refused"),
        "{ran:?}"
    );
}

#[test]
fn seeded_a_close_action_takes_the_value_of_the_button_that_closed_the_dialog() {
    let outcome = run_fixture(
        r#"enum Choice = *"once" | "always"
component App:
  state pending: string? = none
  state log = ""
  derive target = match pending { case some(id) => id, case none => "" }
  action ask(id: string):
    pending = some(id)
  action leave:
    close("archive")
  action finish(choice: Choice?):
    log = `${log}${target}:${choice ?? "none"};`
    if target == "A" && choice == some("always"):
      pending = some("B")
  view:
    column:
      button "Ask A" press=ask("A")
      dialog id="archive" bind=pending close=finish aria-label="Archive?":
        button "Archivieren" value="once" commandfor="archive" command="close"
        for choice in ["always"] key=choice:
          button "Immer" value=choice commandfor="archive" command="close"
        button "Cancel" commandfor="archive" command="close"
        button "Leave" press=leave
"#,
        r#"test "the next question starts without a value":
  tap "Ask A"
  tap "Immer"
  expect state log == "A:always;"
  expect state pending == some("B")
  back
  expect state log == "A:always;B:none;"
  expect state pending == none

test "every opening delivers its own value":
  tap "Ask A"
  tap "Archivieren"
  expect state log == "A:once;"
  tap "Ask A"
  tap "Cancel"
  expect state log == "A:once;A:none;"
  tap "Ask A"
  tap "Leave"
  expect state log == "A:once;A:none;A:none;"
"#,
    );
    let ran = failures(&outcome);
    assert_eq!(ran.len(), 2, "{ran:?}");
    for (test, problems) in ran {
        assert!(problems.is_empty(), "{test}: {problems:?}");
    }
}

#[test]
fn a_reusable_dialog_gives_the_value_to_its_action_prop() {
    let outcome = run_fixture(
        r#"enum Choice = *"once" | "always"
component App:
  state log = ""
  action finish(choice: Choice?):
    log = `${log}${choice ?? "none"};`
  view:
    column:
      Confirm(onClose=finish)
component Confirm(onClose: action(Choice?)):
  state pending: string? = none
  action ask:
    pending = some("A")
  view:
    column:
      button "Ask" press=ask
      dialog id="archive" bind=pending close=onClose aria-label="Archive?":
        button "Always" value="always" commandfor="archive" command="close"
        button "Cancel" commandfor="archive" command="close"
"#,
        r#"test "the parent gets each choice once":
  tap "Ask"
  tap "Always"
  expect state log == "always;"
  tap "Ask"
  tap "Cancel"
  expect state log == "always;none;"
"#,
    );
    for (test, problems) in failures(&outcome) {
        assert!(problems.is_empty(), "{test}: {problems:?}");
    }
}
