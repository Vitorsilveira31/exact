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

#[test]
#[ignore = "chooses under the headings of a native pop-up button offscreen"]
fn options_stand_under_headings_with_a_line_under_their_titles() {
    for (out, rows) in [
        ("target/macos-groups-window", ""),
        ("target/macos-worker-groups", ROWS),
    ] {
        let app = tempfile::tempdir().unwrap();
        let manifest = r#"{"app": {"name": "Groups", "id": "org.example.groups"}}"#;
        std::fs::write(app.path().join("app.json"), manifest).unwrap();
        let source = [include_str!("groups.contract"), rows].concat();
        std::fs::write(app.path().join("app.contract"), source).unwrap();
        exercise_window(
            app.path(),
            &workspace_root().join(out),
            "Groups",
            include_str!("GroupsWindow.swift"),
            false,
        );
    }
}

/// A virtualized list puts Core on a worker.
const ROWS: &str = r#"      list virtualized=true height=100:
        for i in range(8) key=`r${i}`:
          row height=40:
            text `Row ${i}`
"#;

#[test]
#[ignore = "changes controls under a pushed page in an offscreen AppKit window"]
fn controls_changed_under_a_page_work_when_it_goes() {
    exercise_covered("target/macos-covered-window", "");
}

#[test]
#[ignore = "changes controls under a pushed page, with Core on a worker"]
fn controls_changed_under_a_page_work_when_it_goes_on_a_worker() {
    exercise_covered("target/macos-worker-covered", ROWS);
}

fn exercise_covered(out: &str, rows: &str) {
    let app = tempfile::tempdir().unwrap();
    let manifest = r#"{"app": {"name": "Covered", "id": "org.example.covered"},"host":{"macos":{"keyboardNavigation":true}}}"#;
    std::fs::write(app.path().join("app.json"), manifest).unwrap();
    let source = [include_str!("covered.contract"), rows].concat();
    std::fs::write(app.path().join("app.contract"), source).unwrap();
    exercise_window(
        app.path(),
        &workspace_root().join(out),
        "Covered",
        include_str!("CoveredWindow.swift"),
        false,
    );
}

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
  state goal = 15
  state previews = 0
  state commits = 0
  state skip = false
  action toggle:
    skip = !skip
  action move(next: number):
    goal = next
    previews = previews + 1
  action save(next: number):
    commits = commits + 1
  state available = 103
  action extend:
    available = 200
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
      input type="range" min=50 max=200 step=stride value=level input=preview change=commit disabled=locked -exact-enabled-max=available -exact-neutral-value=normal aria-label="Level" lang="fr" width=240 height=28
      input type="range" min=5 max=25 step=5 list="goals" value=goal input=move change=save aria-label="Minutes" width=300 height=40
      datalist id="goals":
        option "5" value="5"
        option value="10" disabled=skip
        option value="15"
        option value="15.0"
        option value="20" disabled=skip
        option value="25"
        option value="13"
        option value="30"
      button "Toggle" press=toggle aria-label="Toggle"
      text `${goal} minutes ${previews}/${commits}`
      input type="range" min=2 max=9 step=2 list="even" value=4 aria-label="Even" width=300 height=40
      datalist id="even":
        for value in ["2", "4", "6", "8"] key=value:
          option value=value
      button "Extend" press=extend aria-label="Extend"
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
fn stepper_previews_while_held_and_saves_on_release() {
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
  state low = 5
  state high = 32
  state stride = 5
  state locked = false
  state log = ""
  state previews = 0
  action choose(n: number):
    perDay = n
    previews = previews + 1
  action commit(n: number):
    log = `${log}${n} `
  action lock:
    locked = !locked
  action range(from: number, to: number, by: number, at: number):
    low = from
    high = to
    stride = by
    perDay = at
    log = ""
    previews = 0
  view:
    column align-items="flex-start":
      input type="range" appearance="-exact-stepper" min=low max=high step=stride value=perDay input=choose change=commit disabled=locked aria-label="New cards"
      button "Lock" press=lock aria-label="Lock"
      button "Tenths" press=range(0, 0.3, 0.1, 0.3) aria-label="Tenths"
      button "Below zero" press=range(-0.3, 0, 0.1, 0) aria-label="Below zero"
      button "Uneven" press=range(0, 19999, 10000, 10000) aria-label="Uneven"
      text `${perDay}: ${log}`
      text `Previews ${previews}`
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
#[ignore = "chooses colours in the system panel over an offscreen window"]
fn a_color_well_previews_while_open_and_saves_once() {
    exercise_color("target/macos-color-window", false, "");
}

#[test]
#[ignore = "chooses colours in the system panel, with Core on a worker"]
fn a_color_well_previews_and_saves_on_a_worker() {
    exercise_color("target/macos-worker-color", true, ROWS);
}

fn exercise_color(out: &str, worker: bool, rows: &str) {
    let app = tempfile::tempdir().unwrap();
    let manifest = serde_json::json!({
        "app": {"name": "Tint", "id": "org.example.tint"},
        "host": {"macos": {"workerEngine": worker}},
    });
    std::fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    let source = [include_str!("color.contract"), rows].concat();
    std::fs::write(app.path().join("app.contract"), source).unwrap();
    exercise_window(
        app.path(),
        &workspace_root().join(out),
        "Tint",
        include_str!("ColorWindow.swift"),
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

#[test]
#[ignore = "measures native controls beside text in an offscreen window"]
fn a_control_keeps_clear_of_the_text_beside_it() {
    exercise_beside("target/macos-beside-window", false, "");
}

#[test]
#[ignore = "measures native controls beside text, with Core on a worker"]
fn a_control_keeps_clear_of_the_text_beside_it_on_a_worker() {
    exercise_beside("target/macos-worker-beside", true, ROWS);
}

fn exercise_beside(out: &str, worker: bool, rows: &str) {
    let app = tempfile::tempdir().unwrap();
    let manifest = serde_json::json!({
        "app": {"name": "Beside", "id": "org.example.beside"},
        "host": {"macos": {"workerEngine": worker}},
    });
    std::fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    let source = [include_str!("beside.contract"), rows].concat();
    std::fs::write(app.path().join("app.contract"), source).unwrap();
    exercise_window(
        app.path(),
        &workspace_root().join(out),
        "Beside",
        include_str!("BesideWindow.swift"),
        false,
    );
}

#[test]
#[ignore = "measures native fields and text areas in an offscreen window"]
fn a_field_has_the_height_that_appkit_asks_for() {
    exercise_fields("target/macos-fields-window", false, "");
}

#[test]
#[ignore = "measures native fields and text areas, with Core on a worker"]
fn a_field_has_the_height_that_appkit_asks_for_on_a_worker() {
    exercise_fields("target/macos-worker-fields", true, ROWS);
}

fn exercise_fields(out: &str, worker: bool, rows: &str) {
    let app = tempfile::tempdir().unwrap();
    let manifest = serde_json::json!({
        "app": {"name": "Fields", "id": "org.example.fields"},
        "host": {"macos": {"workerEngine": worker}},
    });
    std::fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    let source = [include_str!("fields.contract"), rows].concat();
    std::fs::write(app.path().join("app.contract"), source).unwrap();
    exercise_window(
        app.path(),
        &workspace_root().join(out),
        "Fields",
        include_str!("FieldsWindow.swift"),
        false,
    );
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
  state step = 0
  action enlarge:
    step = 0
    setRootFontSize(24)
  action resize:
    step = step + 1
  view:
    column width="100%" height="100%":
      row align-items="center":
        input aria-label="Title" testId="editor" width=120 -exact-control-size=(step == 0 ? "mini" : step == 1 ? "small" : "regular")
        select aria-label="Status" testId="status" -exact-control-size=(step == 0 ? "mini" : step == 1 ? "small" : "regular"):
          option "Open" value="open"
        button "Save" press=resize testId="save" -exact-control-size=(step == 0 ? "mini" : step == 1 ? "small" : "regular")
        button "Root" testId="root" press=enlarge
        input aria-label="Fixed" testId="fixed" width=100 height=40 font-size=18 -exact-control-size="mini"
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
