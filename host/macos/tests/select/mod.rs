use super::{exercise_window, workspace_root};

#[test]
#[ignore = "builds Pickup and exercises its native pop-up button offscreen"]
fn choosing_a_pickup_location() {
    let ws = workspace_root();
    exercise_window(
        &ws.join("host/macos/tests/select"),
        &ws.join("target/macos-pickup-window"),
        "Pickup",
        include_str!("PickupWindow.swift"),
        false,
    );
}

#[test]
#[ignore = "changes the options of a native pop-up button offscreen"]
fn choices_follow_a_list_that_changes() {
    exercise_types("target/macos-types-window", false, "");
}

#[test]
#[ignore = "changes the options of a native pop-up button with Core on a worker"]
fn choices_follow_a_list_that_changes_on_a_worker() {
    exercise_types("target/macos-worker-types", true, ROWS);
}

fn exercise_types(out: &str, worker: bool, rows: &str) {
    let app = tempfile::tempdir().unwrap();
    let manifest = serde_json::json!({
        "app": {"name": "Types", "id": "org.example.types"},
        "host": {"macos": {"workerEngine": worker}},
    });
    std::fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    let source = [include_str!("types.contract"), rows].concat();
    std::fs::write(app.path().join("app.contract"), source).unwrap();
    exercise_window(
        app.path(),
        &workspace_root().join(out),
        "Types",
        include_str!("TypesWindow.swift"),
        false,
    );
}

/// A virtualized list puts Core on a worker.
const ROWS: &str = r#"      list virtualized=true height=100:
        for i in range(8) key=`r${i}`:
          row height=40:
            text `Row ${i}`
"#;

#[test]
#[ignore = "exercises the native pop-up with Core on a worker"]
fn controlled_selection_on_a_worker() {
    let app = tempfile::tempdir().unwrap();
    std::fs::write(app.path().join("app.json"), include_str!("app.json")).unwrap();
    let source = [include_str!("app.contract"), ROWS].concat();
    std::fs::write(app.path().join("app.contract"), source).unwrap();
    exercise_window(
        app.path(),
        &workspace_root().join("target/macos-worker-pickup"),
        "Pickup",
        include_str!("PickupWindow.swift"),
        false,
    );
}

#[test]
#[ignore = "builds a range control and exercises native actions offscreen"]
fn range_actions_follow_the_authored_step() {
    let app = tempfile::tempdir().unwrap();
    std::fs::write(
        app.path().join("app.json"),
        r#"{"app":{"name":"Level","id":"org.example.level"},"host":{"macos":{"workerEngine":false}}}"#,
    )
    .unwrap();
    std::fs::write(
        app.path().join("app.contract"),
        r#"component Level:
  state level = 100
  state stride = "5"
  state locked = false
  state normal = "100"
  state inputs = 0
  state changes = 0
  state saved = 100
  action preview(next: number):
    level = next
    inputs = inputs + 1
  action commit(next: number):
    saved = next
    changes = changes + 1
  action setStep(next: string):
    stride = next
  action setNormal(next: string):
    normal = next
  action lock:
    locked = !locked
  view:
    column:
      input type="range" min=50 max=200 step=stride value=level input=preview change=commit disabled=locked -exact-neutral-value=normal aria-label="Level" width=240 height=28
      button "Refine" press=setStep("0.25") aria-label="Refine"
      button "Any step" press=setStep("any") aria-label="Any step"
      button "Lock" press=lock aria-label="Lock"
      button "Plain" press=setNormal("") aria-label="Plain"
      text `${level}/${saved} ${inputs}/${changes}`
"#,
    )
    .unwrap();
    exercise_window(
        app.path(),
        &workspace_root().join("target/macos-range-window"),
        "Level",
        include_str!("RangeWindow.swift"),
        false,
    );
}

#[test]
#[ignore = "builds a stepper and exercises native actions offscreen"]
fn stepper_holds_at_its_last_step() {
    let app = tempfile::tempdir().unwrap();
    std::fs::write(
        app.path().join("app.json"),
        r#"{"app":{"name":"Deck","id":"org.example.deck"},"host":{"macos":{"workerEngine":false}}}"#,
    )
    .unwrap();
    std::fs::write(
        app.path().join("app.contract"),
        r#"component Deck:
  state perDay = 10
  state locked = false
  state log = ""
  action choose(n: number):
    perDay = n
  action commit(n: number):
    log = `${log}${n} `
  action lock:
    locked = !locked
  view:
    column align-items="flex-start":
      input type="range" appearance="-exact-stepper" min=5 max=32 step=5 value=perDay input=choose change=commit disabled=locked aria-label="New cards"
      button "Lock" press=lock aria-label="Lock"
      text `${perDay}: ${log}`
"#,
    )
    .unwrap();
    exercise_window(
        app.path(),
        &workspace_root().join("target/macos-stepper-window"),
        "Deck",
        include_str!("StepperWindow.swift"),
        false,
    );
}

#[test]
#[ignore = "clicks controls that call a module in an offscreen window"]
fn a_choice_starts_a_presenting_call_and_a_drag_does_not() {
    exercise_activation("target/macos-activation-window", false);
}

#[test]
#[ignore = "clicks controls that call a module, with Core on a worker"]
fn a_choice_starts_a_presenting_call_on_a_worker() {
    exercise_activation("target/macos-worker-activation", true);
}

fn exercise_activation(out: &str, worker: bool) {
    let ws = workspace_root();
    let app = tempfile::tempdir().unwrap();
    super::document::copy_dir(&ws.join("apple/tool/tests/gestures/activation"), app.path());
    let path = app.path().join("app.json");
    let mut manifest: serde_json::Value =
        serde_json::from_slice(&std::fs::read(&path).unwrap()).unwrap();
    manifest["host"]["macos"]["workerEngine"] = worker.into();
    std::fs::write(&path, manifest.to_string()).unwrap();
    exercise_window(
        app.path(),
        &ws.join(out),
        "Activation",
        include_str!("ActivationWindow.swift"),
        false,
    );
}

#[test]
#[ignore = "checks native pop-up sizing in an offscreen settings window"]
fn popup_titles_fit_the_available_row() {
    let app = tempfile::tempdir().unwrap();
    std::fs::write(
        app.path().join("app.json"),
        r#"{"app":{"name":"Frequency","id":"org.example.frequency"},"host":{"macos":{"workerEngine":false}}}"#,
    )
    .unwrap();
    std::fs::write(
        app.path().join("app.contract"),
        r#"component Frequency:
  state period = "Daily"
  state reminders = false
  state notes = ""
  state day = "2026-01-02"
  state time = "12:30"
  view:
    column width="100%" height="100%":
      list listStyle="inset-grouped" height=260:
        section:
          label:
            text testId="title":
              text "Reminders"
            input type="checkbox" bind=reminders testId="reminders"
          label:
            text "Mirror"
            input type="checkbox" switch bind=reminders testId="mirror"
          label:
            text "Frequency"
            select bind=period testId="grouped":
              option "Daily"
              option "Weekly"
              option "Monthly"
          row:
            text "Schedule"
            select value="long" aria-label="Schedule" testId="long":
              option "Every second Thursday of the month after the morning meeting" value="long"
      row:
        select bind=period aria-label="Repeat interval" testId="plain":
          option "Daily"
          option "Weekly"
          option "Monthly"
      label height=42:
        text "Day"
        input type="date" bind=day testId="day"
      label height=42:
        text "Time"
        input type="time" bind=time testId="time"
      label height=50:
        textarea bind=notes testId="notes"
        text "Notes" user-select="text"
      label height=38:
        text "Volume"
        input type="range" value=50 testId="volume" width=120
      label height=50:
        text "Example"
        textarea readonly=true placeholder="No example" testId="example"
      row width=194:
        select value="Monthly" font-size=24 flex-grow=1 min-width=0 aria-label="largeFont" testId="largeFont":
          option "Monthly"
          option "Weekly"
          option "Daily"
        select value="Monthly" flex-grow=1 min-width=0 aria-label="besideLargeFont" testId="besideLargeFont":
          option "Monthly"
          option "Weekly"
          option "Daily"
      row width=194:
        select value="Not available in this account" flex-grow=1 min-width=0 aria-label="unmatched" testId="unmatched":
          option "Monthly"
          option "Weekly"
          option "Daily"
        select value="Monthly" flex-grow=1 min-width=0 aria-label="besideUnmatched" testId="besideUnmatched":
          option "Monthly"
          option "Weekly"
          option "Daily"
"#,
    )
    .unwrap();
    exercise_window(
        app.path(),
        &workspace_root().join("target/macos-frequency-window"),
        "Frequency",
        include_str!("FrequencyWindow.swift"),
        false,
    );
}
