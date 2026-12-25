use super::*;

const PAGE: &str = r#"component App:
  state log = ""
  state locked = false
  action note(word: string):
    log = log + word + " "
  action lock:
    locked = true
  action moved(x: number, y: number):
    log = log + "moved "
  view:
    column:
      button "Pick" command="show-modal" commandfor="picker"
      button "Mute" command="show-modal" commandfor="muted"
      button "Try" press=note("tried") command="show-modal" commandfor="muted"
      column inert=locked:
        button "Behind" press=note("behind") testId="behind"
      button "Lock" press=lock
      column inert=true:
        dialog id="picker" aria-label="Pick" close=note("closed"):
          button "Choose" press=note("chosen") testId="choose"
          column inert=true:
            button "Later" press=note("later") testId="later"
          scroll height=60 scroll=moved:
            view height=300
            text "End" testId="end"
          button "Done" command="close" commandfor="picker"
        dialog id="muted" aria-label="Muted" inert=true close=note("muted"):
          button "Hush" press=note("hush")
"#;

#[test]
fn a_button_opens_a_modal_dialog_below_an_inert_element() {
    let outcome = run_fixture(
        PAGE,
        r#"test "the dialog and its scroll box work":
  expect name "behind" == "Behind"
  tap "Pick"
  expect name "choose" == "Choose"
  tap "Choose"
  scroll "end"
  expect state log == "chosen moved "
  tap "Done"
  expect state log == "chosen moved closed "

test "an inert element in the dialog takes no press":
  tap "Pick"
  tap "Later"

test "an inert dialog stays closed":
  tap "Mute"

test "a button for an inert dialog still runs its press handler":
  tap "Try"
  expect state log == "tried "
  tap "Pick"

test "an inert element in the dialog has no name to read":
  tap "Pick"
  expect name "later" == "Later"

test "a control on an inert page has no name to read":
  tap "Lock"
  tap "Pick"
  expect name "behind" == "Behind"

test "a page control stops when its page locks":
  tap "Behind"
  tap "Lock"
  tap "Behind"
"#,
    );
    let ran = failures(&outcome);
    let [opened, later, muted, tried, later_name, behind_name, behind] = ran.as_slice() else {
        panic!("{:?}", outcome.findings)
    };
    assert!(opened.1.is_empty(), "{ran:?}");
    assert!(tried.1.is_empty(), "{ran:?}");
    for (test, refusal) in [
        (later, "found no control \"Later\""),
        (muted, "Tap was refused"),
        (later_name, "no accessible control has test ID \"later\""),
        (behind_name, "no accessible control has test ID \"behind\""),
        (behind, "found no control \"Behind\""),
    ] {
        let [only] = test.1.as_slice() else {
            panic!("{ran:?}")
        };
        assert!(only.contains(refusal), "{ran:?}");
    }
}
