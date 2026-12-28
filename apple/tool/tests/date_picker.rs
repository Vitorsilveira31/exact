#![cfg(target_os = "macos")]

use exact_apple_tool::build::{self, Options};
use std::{fs, process::Command};

#[test]
fn date_picker_release_links_only_for_date_inputs() {
    let dir = tempfile::tempdir().unwrap();
    let source = dir.path().join("app.contract");
    fs::write(&source, r#"component App:
  state day = "2024-02-29"
  action choose(v: string):
    day = v
  view:
    input type="date" value=day min="2024-01-01" max="2024-12-31" input=choose change=choose aria-label="Sample date"
"#).unwrap();
    let time = dir.path().join("time.contract");
    fs::write(
        &time,
        "component App:\n  state reminder = \"\"\n  view:\n    input type=\"time\" bind=reminder aria-label=\"Reminder\"\n",
    )
    .unwrap();
    let moment = dir.path().join("moment.contract");
    fs::write(
        &moment,
        "component App:\n  state reminder = \"\"\n  view:\n    input type=\"datetime-local\" min=\"2027-01-08T23:30\" max=\"2027-01-09T01:00\" bind=reminder aria-label=\"Reminder\"\n",
    )
    .unwrap();
    let picker = dir.path().join("pick.contract");
    fs::write(
        &picker,
        r#"component App:
  state count = 0
  action files(values: Picked[]):
    count = values.length
  action failedImport(message: string):
    count = 0
  view:
    input type="file" multiple accept=".zip" change=files error=failedImport aria-label="Upload"
"#,
    )
    .unwrap();
    let color = dir.path().join("color.contract");
    fs::write(&color, include_str!("color_well.contract")).unwrap();
    let history = dir.path().join("history.contract");
    fs::write(&history, include_str!("date_suggestions.contract")).unwrap();
    let multiple = dir.path().join("multiple.contract");
    fs::write(&multiple, include_str!("multiple_dates.contract")).unwrap();
    for (name, entry) in [
        ("date-multiple", multiple),
        (
            "date-plain",
            exact_apple_tool::root().join("apps/hello/app.contract"),
        ),
        ("date-control", source),
        ("date-history", history),
        ("time-control", time),
        ("moment-control", moment),
        ("file-control", picker),
        ("color-control", color),
    ] {
        build::compile_app_from(
            Options {
                simulator: false,
                development: false,
                reference: false,
            },
            name,
            &entry,
        )
        .unwrap();
        let obj = build::product_directory("compile-only")
            .join(format!("device-{name}-release/ExactHello.o"));
        let nm = Command::new("xcrun").arg("nm").arg(&obj).output().unwrap();
        assert!(nm.status.success());
        let symbols = String::from_utf8(nm.stdout).unwrap();
        for unused in [
            "PickerFocus",
            "ExactPickedFiles",
            "ExactAppFiles",
            "registerPickedFiles",
            "fclonefileat",
        ] {
            assert!(!symbols.contains(unused), "{name} links {unused}");
        }
        for symbol in ["UIDocumentPickerViewController", "SceneFilePicker"] {
            assert_eq!(
                symbols.contains(symbol),
                name == "file-control",
                "{name} {symbol}"
            );
        }
        assert_eq!(
            symbols.contains("ScenePickerButton"),
            !matches!(name, "date-plain" | "date-multiple"),
            "{name}"
        );
        let wheel = ["time-control", "moment-control"].as_slice();
        let calendar = ["date-control", "date-history"].as_slice();
        for (symbol, products) in [
            (
                "UICalendarView",
                &["date-control", "date-history", "date-multiple"][..],
            ),
            ("SceneMultipleDates", &["date-multiple"]),
            ("SceneDatePicker", calendar),
            ("DateSuggestions", &["date-history"]),
            ("UIDatePicker", wheel),
            ("SceneTimePicker", wheel),
            ("SceneDateTimePicker", &["moment-control"]),
            ("SceneColorWell", &["color-control"]),
            ("UIColorPickerViewController", &["color-control"]),
        ] {
            assert_eq!(
                symbols.contains(symbol),
                products.contains(&name),
                "{name} {symbol}"
            );
        }
    }
}

#[test]
fn date_picker_round_trips_iso_days_without_feedback() {
    let dir = tempfile::tempdir().unwrap();
    let source = dir.path().join("main.swift");
    fs::write(&source, include_str!("DatePickerHarness.swift")).unwrap();
    let binary = dir.path().join("date-test");
    assert!(Command::new("xcrun")
        .arg("swiftc")
        .arg(exact_apple_tool::root().join("apple/scene/PickerValue.swift"))
        .arg(&source)
        .arg("-o")
        .arg(&binary)
        .status()
        .unwrap()
        .success());
    for zone in [
        "Asia/Taipei",
        "America/Los_Angeles",
        "America/Sao_Paulo",
        "Asia/Kathmandu",
        "Pacific/Kiritimati",
        "Pacific/Pago_Pago",
        "Pacific/Apia",
    ] {
        assert!(
            Command::new(&binary)
                .env("TZ", zone)
                .status()
                .unwrap()
                .success(),
            "{zone}"
        );
    }
}

#[test]
fn file_picker_copies_all_files_or_none() {
    let dir = tempfile::tempdir().unwrap();
    let source = dir.path().join("main.swift");
    let picker =
        fs::read_to_string(exact_apple_tool::root().join("apple/swift/FilePicker.swift")).unwrap();
    let (request, _) = picker.split_once("final class SceneFilePicker").unwrap();
    fs::write(
        &source,
        request.replace(
            "import UIKit",
            include_str!("../../scene/PickedFiles.swift"),
        ) + include_str!("FilePickerHarness.swift"),
    )
    .unwrap();
    let result = Command::new("xcrun")
        .args(["swift", "-swift-version", "6", "-D", "DEVELOPMENT"])
        .arg(&source)
        .output()
        .unwrap();
    assert!(result.status.success(), "{result:?}");
    let log = String::from_utf8(result.stdout).unwrap();
    assert_eq!(log.matches("application/x-unknown-thing").count(), 1);
}

#[test]
#[ignore = "presents the native calendar, time and document pickers on an iOS Simulator"]
fn empty_day_is_unselected_until_chosen() {
    use exact_apple_tool::simulator::{simctl, Simulator};
    let sim = Simulator::create().unwrap();
    let dir = tempfile::tempdir().unwrap();
    let bundle = dir.path().join("Calendar.app");
    fs::create_dir(&bundle).unwrap();
    let id = format!("org.exact.calendar.test-{}", std::process::id());
    let info = serde_json::json!({
        "CFBundleExecutable": "Calendar",
        "CFBundleName": "Calendar",
        "CFBundleIdentifier": id,
        "CFBundleDevelopmentRegion": "en",
        "CFBundlePackageType": "APPL",
        "CFBundleShortVersionString": "1",
        "CFBundleVersion": "1",
        "UIDeviceFamily": [1,2],
        "UIApplicationSceneManifest": {"UIApplicationSupportsMultipleScenes": false},
        "UILaunchScreen": {}
    });
    let plist = bundle.join("Info.plist");
    fs::write(&plist, info.to_string()).unwrap();
    assert!(Command::new("plutil")
        .args(["-convert", "binary1"])
        .arg(&plist)
        .status()
        .unwrap()
        .success());
    let apple = exact_apple_tool::root().join("apple");
    let main = dir.path().join("main.swift");
    fs::write(&main, include_str!("CalendarProbe.swift")).unwrap();
    // Advance the clock without changing the simulator's date.
    let value = fs::read_to_string(apple.join("scene/PickerValue.swift")).unwrap();
    let clocked = value.replace(
        "local.startOfDay(for: Date())",
        r#"local.startOfDay(for: Date().addingTimeInterval(getenv("EXACT_NEXT_DAY") == nil ? 0 : 86400))"#,
    );
    assert_ne!(value, clocked);
    fs::write(dir.path().join("PickerValue.swift"), clocked).unwrap();
    let multiple = fs::read_to_string(apple.join("calendar/MultipleDates.swift")).unwrap();
    let date = fs::read_to_string(apple.join("swift/DatePicker.swift")).unwrap();
    let file = fs::read_to_string(apple.join("swift/FilePicker.swift"))
        .unwrap()
        .replace("UIAccessibility.post", "self.host!.post");
    let commands = fs::read_to_string(apple.join("controls/ShowPicker.swift"))
        .unwrap()
        .replace("UIAccessibility.post", "self.post");
    let stale_focus = commands.replace(
        "generation: generation)",
        "generation: snapshot.node(id)!.generation)",
    );
    let exposed_picker =
        commands.replace("scene.node(id)?.kind == SceneKind.file.rawValue", "false");
    let history = fs::read_to_string(apple.join("calendar/DateSuggestions.swift")).unwrap();
    // Both pickers of a time share one file here.
    let time = ["swift/TimePicker.swift", "swift/DateTimePicker.swift"]
        .map(|path| fs::read_to_string(apple.join(path)).unwrap())
        .concat();
    let dismissed = time.replace(
        "presentedViewController === sheet",
        "presentedViewController !== sheet",
    );
    let tall = time.replace("picker.frame.height + space", "2000");
    let untranslated_day = date.replace("days.locale = locale", "_ = locale");
    let untranslated_time = time.replace("picker.locale = value.locale", "picker.locale = nil");
    let unaligned_day = date.replace("alignPicker(days)", "");
    let unaligned_time = time.replace("alignPicker(picker)", "");
    let grey = date.replace("configuration = .plain()", "configuration = .gray()");
    let selected = date.replace("value.valid ? components : nil", "components");
    let sheet = date.replace("{ .none }", "{ .automatic }");
    let stale_date = date.replace(
        "input.target.revision = snapshot.header.revision",
        "_ = snapshot",
    );
    let covered = file.replace("if !isUserInteractionEnabled { retire() }", "");
    let retained = file.replace("superview == nil", "superview != nil");
    let stale_cancel = file
        .replace("let input = finish(request)", "finish(request) != nil")
        .replace(r#"deliver(input, "","#, r#"deliver(request.input, "","#);
    let stale_import = file.replace(
        "let input, let self, let host = self.host, self.deliver(input, files.payload)",
        "input != nil, let self, let host = self.host, self.deliver(request.input, files.payload)",
    );
    let silent = file.replace("linksFileError()", "false");
    let recounted = file.replace(
        "controller.allowsMultipleSelection ||",
        "flags & 32 != 0 ||",
    );
    let no_dots = history.replace("if !updates.isEmpty", "if false");
    let stale_days = history.replace("days.selectionBehavior?.updateSelectableDates()", "");
    let unrestricted = history.replace(
        "!restricted || contains(day)",
        "restricted || contains(day)",
    );
    let orphan = history.replace("delegate.days != nil", "delegate.picker != nil");
    let invalid = history.replace(
        "restricted && !updates.isEmpty",
        "restricted && before != marked",
    );
    let jump = history.replace(
        "days.setVisibleDateComponents(month, animated: false)",
        "_ = month",
    );
    let active = history.replace("scene.inert($0) ? [] : ", "");
    let reset = multiple.replace("fresh || availableDateRange != range", "true");
    let first_page = multiple.replace("page ?? chosen.first", "chosen.first");
    let kept = multiple.replace("return restore(false)", "return");
    let undimmed = multiple.replace("newValue * 0.45", "newValue");
    let exposed = multiple.replace("get { !isUserInteractionEnabled }", "get { false }");
    let empty = multiple.replace("newValue && !emptyRange", "newValue");

    let calendar = ("DatePicker.swift", date, None);
    let files = ("FilePicker.swift", file, Some("--files-only"));
    let clock = ("TimePicker.swift", time, None);
    let suggestions = ("DateSuggestions.swift", history, Some("--history-only"));
    let multiple = ("MultipleDates.swift", multiple, Some("--multiple-only"));
    let commands = ("ShowPicker.swift", commands, Some("--files-only"));
    let sources = [
        &calendar,
        &files,
        &clock,
        &suggestions,
        &multiple,
        &commands,
    ];
    for (name, source, _) in sources {
        fs::write(dir.path().join(name), source).unwrap();
    }
    let probe = |only: Option<&str>, expected: &str| {
        assert!(Command::new("xcrun")
            .args([
                "--sdk",
                "iphonesimulator",
                "swiftc",
                "-target",
                "arm64-apple-ios16.0-simulator"
            ])
            .arg(dir.path().join("PickerValue.swift"))
            .arg(apple.join("scene/PickedFiles.swift"))
            .arg(apple.join("scene/Suggestions.swift"))
            .arg(apple.join("swift/PickerButton.swift"))
            .args(sources.map(|(name, ..)| dir.path().join(name)))
            .arg(&main)
            .arg("-o")
            .arg(bundle.join("Calendar"))
            .status()
            .unwrap()
            .success());
        assert!(Command::new("codesign")
            .args(["--force", "--sign", "-"])
            .arg(&bundle)
            .status()
            .unwrap()
            .success());
        simctl(&["install", &sim.id, bundle.to_str().unwrap()]).unwrap();
        // A four-day minimum for the first week exposes UIKit's October 1582 assertion.
        let mut launch = vec!["launch", "--console", &sim.id, &id, "-AppleLocale", "en_GB"];
        launch.extend(only);
        let log = simctl(&launch);
        simctl(&["uninstall", &sim.id, &id]).unwrap();
        let log = log.unwrap();
        assert!(
            log.lines().any(|line| line.trim() == expected),
            "expected {expected}: {log}"
        );
    };
    probe(multiple.2, "Calendar checks passed");
    probe(None, "Calendar checks passed");
    for ((name, original, only), seed, expected) in [
        (&calendar, untranslated_day, "Wrong picker language"),
        (&clock, untranslated_time, "Wrong picker language"),
        (&calendar, unaligned_day, "Wrong picker direction"),
        (&clock, unaligned_time, "Wrong picker direction"),
        (&clock, dismissed, "Dismissed time still owns input"),
        (&clock, tall, "The sheet leaves space"),
        (&calendar, selected, "Unexpected selected day"),
        (&calendar, grey, "Transparent date painted its button"),
        (&calendar, sheet, "The calendar covers the page"),
        (&calendar, stale_date, "Stale date revision"),
        (&commands, stale_focus, "Focused replaced opener"),
        (&commands, exposed_picker, "Hidden picker exposed"),
        (&files, covered, "Covered picker stayed open"),
        (&files, retained, "Removed input received cancel"),
        (&files, stale_cancel, "Stale cancel revision"),
        (&files, stale_import, "Stale import revision"),
        (&files, silent, "Wrong file error delivery"),
        (
            &files,
            recounted,
            "Lost files picked before the input turned single",
        ),
        (
            &suggestions,
            orphan,
            "Refused calendar still observes changes",
        ),
        (&suggestions, invalid, "Refreshed unusable dates"),
        (&suggestions, jump, "Lost visible month"),
        (&suggestions, unrestricted, "Wrong allowed dates"),
        (&suggestions, no_dots, "Missing decoration reload"),
        (&suggestions, stale_days, "Missing availability update"),
        (&suggestions, active, "Inert list still offers a day"),
        (&multiple, reset, "Midnight reset the calendar"),
        (
            &multiple,
            first_page,
            "A time zone change moved the calendar",
        ),
        (&multiple, kept, "A refused day stayed selected"),
        (&multiple, undimmed, "Inert calendar lost its dimming"),
        (&multiple, exposed, "Inert calendar exposed its days"),
        (&multiple, empty, "Empty range stayed active"),
    ] {
        assert_ne!(&seed, original, "{expected}");
        let path = dir.path().join(name);
        fs::write(&path, seed).unwrap();
        probe(*only, expected);
        fs::write(path, original).unwrap();
    }
}

#[path = "support/ui.rs"]
mod ui;

#[test]
#[ignore = "opens the time and file pickers from presses in a release app on an iOS Simulator"]
fn show_picker_only_opens_a_live_enabled_control() {
    tap_release_app(
        "show-picker",
        r#"component App:
  state log = "Waiting"
  state visible = true
  state locked = true
  state time = "08:00"
  state soon = false
  state waiting = false
  task shortly when soon:
    after(100, choose)
  action again:
    soon = true
  task later when waiting:
    after(10000, late)
  action schedule:
    waiting = true
  action late:
    log = "Timer fired"
    showPicker("attachment")
  action choose:
    showPicker("attachment")
  action preview(files: Picked[]):
    log = files.length.toString()
  action picked(files: Picked[]):
    log = log + " " + files.slice(0, 1).map(f => f.name).join(",")
  action cancelled:
    log = "Cancelled"
  action clock:
    showPicker("time")
  action hidden:
    showPicker("hidden")
  action blocked:
    showPicker("blocked")
  action remove:
    visible = false
    showPicker("time")
  action restore:
    locked = false
    visible = true
    showPicker("time")
  view:
    column padding=60 gap=14:
      button "Choose" press=choose
      column display="none":
        input type="file" id="attachment" accept=".epub,.txt" multiple input=preview change=picked cancel=cancelled aria-label="Attachment"
      button "Again" press=again
      button "Later" press=schedule
      text log
      button "Clock" press=clock
      button "Hidden" press=hidden
      select display="none" id="hidden" aria-label="Choice":
        option "First" value="first"
        option "Second" value="second"
      button "Blocked" press=blocked
      column inert=true:
        input type="time" id="blocked" aria-label="Unavailable"
      button "Remove" press=remove
      button "Restore" press=restore
      if visible:
        input type="time" id="time" step="900" bind=time disabled=locked aria-label="Time"
      text `Time is ${time}`
"#,
        "testShowPicker",
        include_str!("ReminderPicker.swift"),
    );
}

#[test]
#[ignore = "taps the pickers of a release app on an iOS Simulator"]
fn read_only_pickers_keep_their_values() {
    tap_release_app(
        "readonly-pickers",
        include_str!("readonly_pickers.contract"),
        "testReadonly",
        include_str!("ReadonlyPickers.swift"),
    );
}

#[test]
#[ignore = "taps the picker of a release app on an iOS Simulator"]
fn a_reminder_past_midnight_stays_in_its_limits() {
    tap_release_app(
        "reminder-picker",
        "component App:\n  state reminder = \"\"\n  view:\n    column padding=80 gap=20:\n      input type=\"datetime-local\" min=\"2027-01-08T23:30\" max=\"2027-01-09T01:00\" bind=reminder aria-label=\"Reminder\"\n      text `Reminder at ${reminder}`\n",
        "testReminder",
        include_str!("ReminderPicker.swift"),
    );
}

#[test]
#[ignore = "turns the wheel of a release app on an iOS Simulator"]
fn a_time_wheel_offers_only_its_steps() {
    tap_release_app(
        "quarter-picker",
        "component App:\n  state quarter = \"08:07\"\n  view:\n    column padding=80 gap=20:\n      input type=\"time\" min=\"08:00\" max=\"18:00\" step=\"900\" bind=quarter aria-label=\"Quarter\"\n      text `Quarter at ${quarter}`\n",
        "testQuarter",
        include_str!("ReminderPicker.swift"),
    );
}

#[test]
#[ignore = "chooses colours in a release app on an iOS Simulator"]
fn a_color_well_previews_while_open_and_saves_once() {
    tap_release_app(
        "color-well",
        include_str!("color_well.contract"),
        "testColor",
        include_str!("ColorWell.swift"),
    );
}

#[test]
#[ignore = "taps the marked days of a release app on an iOS Simulator"]
fn date_picker_limits_selection_to_enabled_options() {
    tap_release_app(
        "history-picker",
        include_str!("date_suggestions.contract"),
        "testHistory",
        include_str!("DateSuggestionsTest.swift"),
    );
}

fn tap_release_app(name: &str, contract: &str, test: &str, swift: &str) {
    use exact_apple_tool::simulator::{simctl, Simulator};
    let dir = tempfile::tempdir().unwrap();
    let id = format!("org.exact.{name}");
    let config = serde_json::json!({ "app": { "id": id, "name": "Pickers" } });
    fs::write(dir.path().join("app.json"), config.to_string()).unwrap();
    let source = dir.path().join("app.contract");
    fs::write(&source, contract).unwrap();
    let product = build::build_simulator_app(name, &source).unwrap();
    // Files opens the app's Documents folder when the app shares it.
    if test == "testShowPicker" {
        for key in ["UIFileSharingEnabled", "LSSupportsOpeningDocumentsInPlace"] {
            assert!(Command::new("plutil")
                .args(["-replace", key, "-bool", "YES"])
                .arg(product.bundle.join("Info.plist"))
                .status()
                .unwrap()
                .success());
        }
    }
    let sim = Simulator::create().unwrap();
    simctl(&["install", &sim.id, product.bundle.to_str().unwrap()]).unwrap();
    if test == "testShowPicker" {
        let data = simctl(&["get_app_container", &sim.id, &id, "data"]).unwrap();
        fs::write(
            std::path::Path::new(data.trim()).join("Documents/story.txt"),
            "story",
        )
        .unwrap();
    }
    let run = ui::run_xctest(&sim, test, &swift.replace("BUNDLE", &id));
    simctl(&["uninstall", &sim.id, &id]).unwrap();
    run.unwrap();
}

#[test]
#[ignore = "adjusts a select and opens a menu in a release app on an iOS Simulator"]
fn wheel_select_tracks_the_bound_value_through_an_insertion() {
    tap_release_app(
        "wheel-select",
        include_str!("select/wheel.contract"),
        "testWheelSelect",
        include_str!("select/Wheel.swift"),
    );
}

#[test]
#[ignore = "selects and deselects days on an iOS Simulator"]
fn multiple_dates_keep_selection_across_months() {
    tap_release_app(
        "multiple-dates",
        include_str!("multiple_dates.contract"),
        "testMultipleDates",
        include_str!("MultipleDatesTest.swift"),
    );
}
