//! Dates, colours, choices and files that a collection takes from a picker.
use super::*;

#[cfg(feature = "commands")]
#[test]
fn seeded_collection_pickers_validate_ranges_and_consume_each_selection_once() {
    let saved = saved_by_controls(
        r#"  action remember(v: string):
    write notes.add(Note(title=v, updatedAt=1))"#,
        r#"input type="date" value="2028-02-01" min="2028-02-01" change=remember aria-label="Date"
        input type="time" value="22:00" min="21:00" max="02:00" change=remember aria-label="Time"
        input type="date" min="2028-02-01" change=remember aria-label="Later""#,
        |list, input| {
            for (name, value) in [
                ("Date", "2028-02-29"),
                ("Time", "01:30"),
                ("Later", "2028-01-31"),
            ] {
                let control = list.controls.iter().find(|c| c.name == name).unwrap();
                let picker = control.picker.as_ref().unwrap();
                for _ in 0..2 {
                    input
                        .send(Action::Pick(control.target, picker.clone(), value.into()))
                        .unwrap();
                }
            }
        },
    );
    assert_eq!(saved, ["01:30", "2028-02-29"]);
}

#[cfg(feature = "commands")]
#[test]
fn seeded_collection_pickers_write_only_the_choices_on_a_step() {
    let choices = [
        ("Off the quarter", "09:15"),
        ("On the quarter", "09:20"),
        ("Tuesday", "2026-12-08"),
        ("Monday", "2026-12-14"),
        ("Named color", "red"),
        ("Color", "#cc3366"),
    ];
    let time = r#"type="time" value="09:05" min="09:05" step="900""#;
    let date = r#"type="date" value="2026-12-07" min="2026-12-07" step="7""#;
    let color = r##"type="color" value="#336699""##;
    let inputs = choices.iter().zip([time, time, date, date, color, color]);
    let inputs: Vec<_> = inputs
        .map(|((name, _), kind)| format!(r#"input {kind} change=remember aria-label="{name}""#))
        .collect();
    let saved = saved_by_controls(
        r#"  action remember(v: string):
    write notes.add(Note(title=v, updatedAt=1))"#,
        &inputs.join("\n        "),
        |list, input| {
            for (name, value) in choices {
                let control = list.controls.iter().find(|c| c.name == name).unwrap();
                let picker = control.picker.clone().unwrap();
                input
                    .send(Action::Pick(control.target, picker, value.into()))
                    .unwrap();
            }
        },
    );
    assert_eq!(saved, ["#cc3366", "09:20", "2026-12-14"]);
}

#[cfg(feature = "commands")]
#[test]
fn seeded_collection_files_publish_only_accepted_selections() {
    let folder = tempfile::tempdir().unwrap();
    let one = folder.path().join("one.txt");
    let two = folder.path().join("two.txt");
    std::fs::write(&one, "1").unwrap();
    std::fs::write(&two, "22").unwrap();
    let extra = "    write notes.add(Note(title=\"Overflow\", updatedAt=1))\n".repeat(8);
    let saved = saved_by_controls(
        &format!(
            r#"  action record(files: Picked[]):
    write notes.add(Note(title=files.slice(0, 2).map(f => f.name).join("+"), updatedAt=2))
  action overflow(files: Picked[]):
{extra}"#
        ),
        r#"input type="file" multiple input=record change=overflow aria-label="Save""#,
        |frame, input| {
            let save = frame.controls.iter().find(|c| c.name == "Save").unwrap();
            let chosen = forms::files::tests::pick(input, save, vec![two, one], None);
            assert_eq!(chosen.unwrap().unwrap(), "2 files selected");
        },
    );
    assert_eq!(saved, ["two.txt+one.txt"]);
}

#[cfg(feature = "commands")]
#[test]
fn seeded_collection_files_report_a_dismissal_to_the_cancel_action_alone() {
    let saved = saved_by_controls(
        r#"  action record(files: Picked[]):
    write notes.add(Note(title="picked", updatedAt=1))
  action failedImport(message: string):
    write notes.add(Note(title=message, updatedAt=1))
  action dismissed:
    write notes.add(Note(title="dismissed", updatedAt=1))"#,
        r#"input type="file" input=record change=record error=failedImport cancel=dismissed aria-label="Save""#,
        |frame, input| {
            let save = frame.controls.iter().find(|c| c.name == "Save").unwrap();
            forms::files::tests::dismiss(input, save);
        },
    );
    assert_eq!(saved, ["dismissed"]);
}

#[cfg(feature = "commands")]
#[test]
fn seeded_collection_files_report_a_failed_copy_to_the_error_action_alone() {
    let folder = tempfile::tempdir().unwrap();
    let one = folder.path().join("one.txt");
    std::fs::write(&one, "1").unwrap();
    let saved = saved_by_controls(
        r#"  action record(files: Picked[]):
    write notes.add(Note(title="picked", updatedAt=1))
  action failedImport(message: string):
    write notes.add(Note(title=message, updatedAt=1))"#,
        r#"input type="file" multiple input=record change=record error=failedImport aria-label="Save""#,
        |frame, input| {
            let save = frame.controls.iter().find(|c| c.name == "Save").unwrap();
            let chosen = vec![one, folder.path().join("missing.txt")];
            let answer = forms::files::tests::pick(input, save, chosen, None);
            assert_eq!(answer, Ok(None));
        },
    );
    assert_eq!(saved, ["copy-failed"]);
}

#[cfg(feature = "commands")]
#[test]
fn seeded_collection_files_allow_a_caption_without_writing_a_row() {
    let file = tempfile::NamedTempFile::new().unwrap();
    let saved = saved_by_controls(
        "",
        r#"input type="file" aria-label="Display only""#,
        |frame, input| {
            let control = frame
                .controls
                .iter()
                .find(|c| c.name == "Display only")
                .unwrap();
            let name =
                forms::files::tests::pick(input, control, vec![file.path().into()], None).unwrap();
            let name = name.unwrap();
            assert_eq!(name, file.path().file_name().unwrap().to_str().unwrap());
        },
    );
    assert!(saved.is_empty());
}
