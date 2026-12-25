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
  view:
    input type="file" multiple accept=".zip" change=files aria-label="Upload"
"#,
    )
    .unwrap();
    for (name, entry) in [
        (
            "date-plain",
            exact_apple_tool::root().join("apps/hello/app.contract"),
        ),
        ("date-control", source),
        ("time-control", time),
        ("moment-control", moment),
        ("file-control", picker),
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
            name != "date-plain",
            "{name}"
        );
        let wheel = ["time-control", "moment-control"].as_slice();
        for (symbol, products) in [
            ("UICalendarView", ["date-control"].as_slice()),
            ("SceneDatePicker", &["date-control"]),
            ("UIDatePicker", wheel),
            ("SceneTimePicker", wheel),
            ("SceneDateTimePicker", &["moment-control"]),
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
    let date = fs::read_to_string(apple.join("swift/DatePicker.swift")).unwrap();
    let file = fs::read_to_string(apple.join("swift/FilePicker.swift")).unwrap();
    // Both pickers of a time share one file here.
    let time = ["swift/TimePicker.swift", "swift/DateTimePicker.swift"]
        .map(|path| fs::read_to_string(apple.join(path)).unwrap())
        .concat();
    let dismissed = time.replace(
        "presentedViewController === sheet",
        "presentedViewController !== sheet",
    );
    assert_ne!(time, dismissed);
    let tall = time.replace("picker.frame.height + space", "2000");
    assert_ne!(time, tall);
    let selected = date.replace("value.valid ? components : nil", "components");
    let sheet = date.replace("{ .none }", "{ .automatic }");
    let stale_date = date.replace(
        "input.target.revision = snapshot.header.revision",
        "_ = snapshot",
    );
    let retained = file.replace("superview == nil", "superview != nil");
    let stale_cancel = file
        .replace("let input = finish(request)", "finish(request) != nil")
        .replace(r#"deliver(input, "","#, r#"deliver(request.input, "","#);
    let stale_import = file.replace(
        "let input, let self, self.deliver(input, files.payload)",
        "input != nil, let self, self.deliver(request.input, files.payload)",
    );
    let recounted = file.replace(
        "controller.allowsMultipleSelection ||",
        "flags & 32 != 0 ||",
    );
    assert_ne!(date, selected);
    assert_ne!(date, sheet);
    assert_ne!(date, stale_date);
    assert_ne!(file, recounted);
    assert_ne!(file, retained);
    assert_ne!(file, stale_cancel);
    assert_ne!(file, stale_import);
    let date_path = dir.path().join("DatePicker.swift");
    let file_path = dir.path().join("FilePicker.swift");
    let time_path = dir.path().join("TimePicker.swift");
    for (calendar, documents, clock, expected) in [
        (&date, &file, &dismissed, "Dismissed time still owns input"),
        (&date, &file, &tall, "The sheet leaves space"),
        (&selected, &file, &time, "Unexpected selected day"),
        (&sheet, &file, &time, "The calendar covers the page"),
        (&stale_date, &file, &time, "Stale date revision"),
        (&date, &retained, &time, "Removed input received cancel"),
        (&date, &stale_cancel, &time, "Stale cancel revision"),
        (&date, &stale_import, &time, "Stale import revision"),
        (
            &date,
            &recounted,
            &time,
            "Lost files picked before the input turned single",
        ),
        (&date, &file, &time, "Calendar checks passed"),
    ] {
        fs::write(&time_path, clock).unwrap();
        fs::write(&date_path, calendar).unwrap();
        fs::write(&file_path, documents).unwrap();
        assert!(Command::new("xcrun")
            .args([
                "--sdk",
                "iphonesimulator",
                "swiftc",
                "-target",
                "arm64-apple-ios16.0-simulator"
            ])
            .arg(apple.join("scene/PickerValue.swift"))
            .arg(apple.join("scene/PickedFiles.swift"))
            .arg(apple.join("swift/PickerButton.swift"))
            .arg(&time_path)
            .arg(&file_path)
            .arg(&date_path)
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
        let mut launch = vec!["launch", "--console", &sim.id, &id];
        if documents != &file {
            launch.push("--files-only");
        }
        let log = simctl(&launch);
        simctl(&["uninstall", &sim.id, &id]).unwrap();
        let log = log.unwrap();
        assert!(log.lines().any(|line| line.trim() == expected), "{log}");
    }
}

#[path = "support/ui.rs"]
mod ui;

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

fn tap_release_app(name: &str, contract: &str, test: &str, swift: &str) {
    use exact_apple_tool::simulator::{simctl, Simulator};
    let dir = tempfile::tempdir().unwrap();
    let id = format!("org.exact.{name}");
    let config = serde_json::json!({ "app": { "id": id, "name": "Pickers" } });
    fs::write(dir.path().join("app.json"), config.to_string()).unwrap();
    let source = dir.path().join("app.contract");
    fs::write(&source, contract).unwrap();
    let product = build::build_simulator_app(name, &source).unwrap();
    let sim = Simulator::create().unwrap();
    simctl(&["install", &sim.id, product.bundle.to_str().unwrap()]).unwrap();
    let run = ui::run_xctest(&sim, test, &swift.replace("BUNDLE", &id));
    simctl(&["uninstall", &sim.id, &id]).unwrap();
    run.unwrap();
}
