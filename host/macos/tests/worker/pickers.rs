use super::*;
use exact_macos::{admit_plan, build::preview_recipe_args};

#[test]
fn appkit_date_picker_links_with_its_bounds_reader() {
    let config = MacosAppConfig::defaults_for("Calendar");
    let reloadable = exact_macos::select::dynamic_dev_selection(&config.minimum_os);
    let (_, swift) = emit_links(&reloadable);
    assert!(swift.contains("MacTimePicker") && swift.contains("MacDatePicker"));
    let dir = tempfile::tempdir().unwrap();
    for (kind, expected) in [
        ("date", true),
        ("time", true),
        ("datetime-local", true),
        ("range", false),
        ("text", false),
    ] {
        let input = if matches!(kind, "time" | "datetime-local") {
            format!(r#"input type="{kind}" bind=reminder aria-label="Reminder""#)
        } else {
            format!(r#"input type="{kind}" aria-label="Entry""#)
        };
        let list = r#"
      list virtualized=true height=200:
        for i in range(40) key=i:
          text "Row""#;
        for suffix in ["", list] {
            let plan = contract::compile(&format!(
                "component App:\n  state reminder = \"\"\n  view:\n    column:\n      {input}{suffix}\n"
            ))
            .unwrap();
            exact_macos::admit_plan(&plan, dir.path(), false).unwrap();
            for release in [true, false] {
                let selected = select_for_plan(&plan, &config, release);
                assert_eq!(selected.archive_plan.date_picker, expected, "{kind}");
                let worker = release && !suffix.is_empty();
                assert_eq!(selected.worker_engine, worker);
                let (header, swift) = emit_links(&selected);
                let symbol = "exact_worker_picker_accepts";
                assert_eq!(header.contains(symbol), worker && expected, "{kind}");
                assert_eq!(swift.contains(symbol), worker && expected, "{kind}");
                assert_eq!(swift.contains("NSDatePicker"), expected, "{kind}");
                let combined = kind == "datetime-local";
                assert_eq!(swift.contains("MacDateTimePicker"), combined, "{kind}");
                assert_eq!(swift.contains("MacTimePicker"), expected, "{kind}");
                assert_eq!(swift.contains("MacDatePicker"), kind == "date", "{kind}");
                if expected {
                    assert!(
                        swift.contains("snapshot.acceptsTarget(nodeId, generation: generation)")
                    );
                }
            }
        }
    }
}

#[test]
fn only_an_app_with_a_file_input_links_the_mac_file_picker() {
    let app = |view: &str| {
        contract::compile(&format!(
            r#"component App:
  state log = ""
  action picked(files: Picked[]):
    log = files.map(f => f.name).join(",")
  action cancelled:
    log = "cancelled"
  action failed(message: string):
    log = message
  action received(e: DragEvent):
    log = "dropped"
  view:
    column:
      {view}
      text log
"#
        ))
        .unwrap()
    };
    let dir = tempfile::tempdir().unwrap();
    let config = MacosAppConfig::defaults_for("Files");
    let picker = r#"input type="file" change=picked aria-label="Attach""#;
    let cancel = format!("{picker} cancel=cancelled");
    let failure = format!("{picker} error=failed");
    let (mac, copies) = ("class MacFilePicker", "class MacImportedFiles");
    for (view, picks, cancels) in [
        (picker, true, false),
        (cancel.as_str(), true, true),
        (failure.as_str(), true, false),
        (r#"input type="date" aria-label="Day""#, false, false),
        (r#"input aria-label="Title""#, false, false),
        (r#"button "Attach""#, false, false),
    ] {
        let plan = app(view);
        admit_plan(&plan, dir.path(), false).unwrap();
        for release in [false, true] {
            let selected = select_for_plan(&plan, &config, release);
            let (_, swift) = emit_links(&selected);
            for part in [
                mac,
                copies,
                "struct PickedFiles",
                "kind == SceneKind.file.rawValue",
            ] {
                assert_eq!(
                    swift.matches(part).count(),
                    usize::from(picks),
                    "{view}: {part}"
                );
            }
        }
        let (_, args) = preview_recipe_args(&plan, &config, true).unwrap();
        let args = args.join(" ");
        assert_eq!(args.contains("exact_file_input"), picks, "{view}");
        assert_eq!(args.contains("exact_file_cancel"), cancels, "{view}");
        assert_eq!(args.contains("exact_file_error"), view == failure, "{view}");
    }

    let dropped = app(&format!(
        "view dropAccept=\"x-exact/file\" drop=received:\n        {picker}"
    ));
    let (_, swift) = emit_links(&select_for_plan(&dropped, &config, true));
    for part in [mac, copies, "struct PickedFiles", "class MacFileDrops"] {
        assert_eq!(swift.matches(part).count(), 1, "{part}");
    }

    let refusals = admit_plan(&app(picker), dir.path(), true).err().unwrap();
    let refusal = (refusals.iter())
        .find(|r| r.key.as_deref() == Some("host.macos.unpresented-control.file"))
        .unwrap();
    assert_eq!(refusal.sites.len(), 1);
    assert!(refusal.message.contains("Origin"), "{}", refusal.message);
}

#[cfg(target_os = "macos")]
#[test]
fn appkit_date_picker_round_trips_native_actions_after_reuse() {
    use std::process::Command;
    let dir = tempfile::tempdir().unwrap();
    let main = dir.path().join("main.swift");
    std::fs::write(&main, include_str!("../DatePickerHarness.swift")).unwrap();
    let build = |name: &str, date: &std::path::Path, time: &std::path::Path| {
        let bin = dir.path().join(name);
        let built = Command::new("xcrun")
            .args([
                "swiftc",
                "../../apple/scene/PickerValue.swift",
                "swift/MacDateTimePicker.swift",
            ])
            .args([date, time, main.as_path()])
            .arg("-o")
            .arg(&bin)
            .status()
            .unwrap();
        assert!(built.success(), "{name}");
        bin
    };
    let [date, time] =
        ["swift/MacDatePicker.swift", "swift/MacTimePicker.swift"].map(AsRef::as_ref);
    let bin = build("picker", date, time);
    let french = dir.path().join("fr.lproj");
    std::fs::create_dir(&french).unwrap();
    std::fs::create_dir(dir.path().join("en.lproj")).unwrap();
    std::fs::write(
        french.join("Localizable.strings"),
        r#""Cancel" = "Annuler"; "Done" = "Terminé";"#,
    )
    .unwrap();
    let run = |bin: &std::path::Path, zone: &str, language: &str, locale: &str| {
        Command::new(bin)
            .args(["-AppleLanguages", language, "-AppleLocale", locale])
            .env("TZ", zone)
            .output()
            .unwrap()
    };
    for (zone, language, locale) in [
        ("America/Los_Angeles", "(en)", "en_US"),
        ("Pacific/Kiritimati", "(fr)", "fr_FR"),
    ] {
        let out = run(&bin, zone, language, locale);
        assert!(
            out.status.success(),
            "{}",
            String::from_utf8_lossy(&out.stderr)
        );
    }

    let halves = "[.oneToTwelve, .zeroToEleven].contains(Locale.current.hourCycle)";
    for (name, file, find, replacement, sent) in [
        ("limits", time, ">= 86_400", "< 0", "change 3 23:00"),
        ("arrows", time, " && typed", "", "change 3 00:45"),
        ("typed", time, " && typed", " && false", "change 3 20:00"),
        ("halves", time, halves, "false", "change 3 23:00"),
        (
            "today",
            date,
            "value.valid",
            "true",
            "an empty date shows a day",
        ),
        (
            "steps",
            time,
            "rise > 0 && rise <= 60 ? .up : .down",
            ".down",
            "change 3 08:00",
        ),
    ] {
        let source = std::fs::read_to_string(file).unwrap();
        assert_eq!(source.matches(find).count(), 1, "{name}");
        let seeded = dir.path().join("Seeded.swift");
        std::fs::write(&seeded, source.replace(find, replacement)).unwrap();
        let bin = if file == date {
            build(name, &seeded, time)
        } else {
            build(name, date, &seeded)
        };
        let out = run(&bin, "UTC", "(en)", "en_US");
        let error = String::from_utf8_lossy(&out.stderr);
        assert!(
            !out.status.success() && error.contains(sent),
            "{name}: {error}"
        );
    }
}
