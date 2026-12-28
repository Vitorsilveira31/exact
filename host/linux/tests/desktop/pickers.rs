use super::*;

const TRIP: &str = r#"component Trip:
  state day = "2028-02-28"
  state start = "2028-02-01"
  state hour = "23:30"
  state log = "Waiting"
  state locked = false
  action edit(v: string):
    day = v
    log = "Input " + v
    locked = v == "2028-03-05"
  action setHour(v: string):
    hour = v
  action commit(v: string):
    log = log + " change " + v
  action move:
    start = "2028-03-01"
  view:
    column:
      input type="date" value=day min=start max="2028-03-31" input=edit change=commit disabled=locked testId="day" aria-label="Date"
      input type="time" min="22:30" max="02:00" value=hour input=setHour change=commit testId="hour" aria-label="Time"
      input type="date" min="2028-02-01" max="2027-01-01" readonly=true value=day testId="locked" aria-label="Fixed"
      input type="time" min="bad" max="bad" disabled=true value=hour testId="off" aria-label="Disabled"
      button "March" press=move testId="move"
      text log
"#;

fn trip() -> Host<(), impl Http> {
    let plan = contract::compile(TRIP).unwrap();
    let mut host: Host = Host::boot(plan, "/", (), (), (420, 490)).unwrap();
    host.frame().unwrap();
    host
}

fn controls(host: &Host<(), impl Http>) -> Vec<Control> {
    project::<false>(
        &mut Vec::new(),
        &host.surface(),
        None,
        &Visits::default(),
        false,
        &HashMap::new(),
        Pictures::default(),
        #[cfg(feature = "world-trial")]
        &mut Receipt::default(),
    )
    .unwrap()
    .1
}

#[test]
fn seeded_picker_projects_the_value_and_name_without_an_editor() {
    let host = trip();
    let controls = controls(&host);
    for (id, kind, title, name) in [
        ("day", Kind::Date, "2028-02-28", "Date"),
        ("hour", Kind::Time, "23:30", "Time"),
    ] {
        let node = host.find(id).unwrap();
        let c = controls.iter().find(|c| c.target.node == node).unwrap();
        assert_eq!(c.kind, kind);
        assert_eq!(c.title, title);
        assert_eq!(c.name, name);
    }
}

use exact_core_engine::forms::Picker;
use std::sync::Arc;

fn selected(controls: &[Control], name: &str) -> (Target, Arc<Picker>) {
    let c = controls.iter().find(|c| c.name == name).unwrap();
    (c.target, c.picker.clone().unwrap())
}

#[test]
fn seeded_picker_obeys_civil_bounds_and_cannot_replay_or_retarget_a_choice() {
    let mut host = trip();
    let mut drafts = input::Pickers::default();
    let first = drafts.stage(controls(&host), 0);
    let (date, day) = selected(&first, "Date");
    let (time, hour) = selected(&first, "Time");
    let (read, locked) = selected(&first, "Fixed");
    let (disabled, off) = selected(&first, "Disabled");
    for text in ["2028-01-31", "2028-02-30", "2028-04-01", "2028-2-2"] {
        assert!(!day.accepts(text), "{text}");
    }
    assert!(day.accepts("2028-02-29") && day.accepts("") && day.accepts("2028-03-31"));
    assert!(locked.accepts("2028-02-01") && locked.max.is_none());
    assert!(off.accepts("15:00") && off.min.is_none() && off.max.is_none());
    assert!(!drafts.take(read, &locked, "", host.engine()));
    assert!(!drafts.take(disabled, &off, "", host.engine()));
    for text in ["22:30", "23:59", "00:00", "02:00"] {
        assert!(hour.accepts(text), "{text}");
    }
    for text in ["02:01", "22:29", "12:00", "24:00", "22:60", "0:05"] {
        assert!(!hour.accepts(text), "{text}");
    }
    host.press(host.find("move").unwrap()).unwrap();
    host.frame().unwrap();
    // The limit changed on the worker before the updated field reached GTK.
    assert!(!drafts.take(date, &day, "2028-03-03", host.engine()));
    let next = drafts.stage(controls(&host), 0);
    let (_, march) = selected(&next, "Date");
    assert!(!march.accepts("2028-02-29"));
    assert!(drafts.take(time, &hour, "00:01", host.engine()));
    assert!(!drafts.take(time, &hour, "00:01", host.engine()));
    drafts.stage(Vec::new(), 0);
    let again = drafts.stage(controls(&host), 0);
    assert!(!drafts.take(date, &march, "2028-03-04", host.engine()));
    let (_, current) = selected(&again, "Date");
    assert!(drafts.take(date, &current, "2028-03-04", host.engine()));
}

#[test]
fn seeded_picker_shares_input_then_change_and_rechecks_after_input() {
    for (name, text, expected) in [
        ("Date", "2028-02-29", "Input 2028-02-29 change 2028-02-29"),
        ("Date", "", "Input change"),
        ("Date", "2028-03-05", "Input 2028-03-05"),
        ("Time", "00:01", "Waiting change 00:01"),
        ("Time", "12:00", "Waiting"),
        ("Fixed", "2028-02-26", "Waiting"),
    ] {
        let mut host = trip();
        let (target, picker) = selected(&controls(&host), name);
        host.input(Action::Pick(target, picker, text.to_owned()))
            .unwrap();
        host.frame().unwrap();
        let shown = controls(&host);
        assert!(
            shown.iter().any(|c| c.title == expected),
            "{name} {text} {:?}",
            shown.iter().map(|c| &c.title).collect::<Vec<_>>()
        );
    }
}

const STEPS: &str = r#"component Steps:
  state start = "09:05"
  state week = "2026-12-07"
  view:
    column:
      input type="time" bind=start min="09:05" step="900" aria-label="Quarters"
      input type="time" bind=start step="5400" aria-label="Midnight"
      input type="time" bind=start min="22:30" max="02:00" step="3600" aria-label="Night"
      input type="time" bind=start step="90" aria-label="Seconds"
      input type="time" bind=start step="any" aria-label="Any"
      input type="date" bind=week min="2026-12-07" step="7" aria-label="Mondays"
      input type="date" bind=week step="2" aria-label="Epoch"
"#;

fn steps() -> Host<(), impl Http> {
    let plan = contract::compile(STEPS).unwrap();
    let mut host: Host = Host::boot(plan, "/", (), (), (400, 500)).unwrap();
    host.frame().unwrap();
    host
}

#[test]
fn seeded_picker_counts_steps_from_the_minimum() {
    let frame = controls(&steps());
    for (name, on, off) in [
        (
            "Quarters",
            &["09:05", "09:20", "23:50", ""][..],
            &["09:15", "09:21"][..],
        ),
        (
            "Midnight",
            &["00:00", "01:30", "09:00"],
            &["01:00", "09:05"],
        ),
        (
            "Night",
            &["22:30", "23:30", "00:30", "01:30"],
            &["23:00", "00:00"],
        ),
        ("Seconds", &["00:00", "00:03"], &["00:01", "00:02"]),
        ("Any", &["09:07"], &[]),
        (
            "Mondays",
            &["2026-12-07", "2026-12-14", "2027-01-04"],
            &["2026-12-08", "2027-01-01"],
        ),
        // 1970-01-01 is a step.
        (
            "Epoch",
            &["1970-01-01", "1970-01-03", "1969-12-30"],
            &["1970-01-02"],
        ),
    ] {
        let (_, picker) = selected(&frame, name);
        for text in on {
            assert!(picker.accepts(text), "{name} {text}");
        }
        for text in off {
            assert!(!picker.accepts(text), "{name} {text}");
        }
    }
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_picker_confirms_only_a_choice_on_a_step() {
    let frame = controls(&steps());
    for (name, off, on, help) in [
        ("Quarters", "09:15", "09:20", "From 09:05, every 15 minutes"),
        (
            "Mondays",
            "2026-12-08",
            "2026-12-14",
            "From 2026-12-07, every 7 days",
        ),
    ] {
        let control = frame.iter().find(|c| c.name == name).unwrap();
        let (tx, rx) = mpsc::channel();
        let field = forms::picker::Field::new(control.target, tx);
        let parent = Window::new();
        parent.set_child(Some(&field.button));
        field.update(control, control.picker.as_ref().unwrap());
        parent.present();
        let items = widgets(open(&field.button, &parent).upcast_ref());
        let label = items
            .iter()
            .find_map(|w| w.downcast_ref::<Label>())
            .unwrap();
        assert!(label.text().ends_with(help), "{}", label.text());
        let entry = items
            .iter()
            .find_map(|w| w.downcast_ref::<Entry>())
            .unwrap();
        let mut buttons = items.iter().filter_map(|w| w.downcast_ref::<Button>());
        let apply = buttons
            .find(|b| b.label().as_deref() == Some("Apply"))
            .unwrap();
        for (text, valid) in [(off, false), (on, true)] {
            if let Some(calendar) = items
                .iter()
                .find_map(|w| w.downcast_ref::<gtk4::Calendar>())
            {
                let noon = glib::DateTime::from_iso8601(&format!("{text}T12:00:00Z"), None);
                calendar.select_day(&noon.unwrap());
            } else {
                entry.set_text(text);
            }
            assert_eq!(entry.text(), text);
            assert_eq!(apply.is_sensitive(), valid, "{text}");
            apply.emit_clicked();
        }
        let sent: Vec<_> = rx.try_iter().collect();
        assert!(matches!(&sent[..], [Action::Pick(_, _, text)] if text == on));
        parent.close();
    }
}

fn open(button: &Button, parent: &Window) -> Window {
    button.emit_clicked();
    let mut dialogs = Window::list_toplevels()
        .into_iter()
        .filter_map(|w| w.downcast::<Window>().ok())
        .filter(|w| w.is_visible() && w.transient_for().as_ref() == Some(parent));
    let dialog = dialogs.next().expect("one picker");
    assert!(dialogs.next().is_none());
    dialog
}

fn widgets(root: &Widget) -> Vec<Widget> {
    let mut all = Vec::new();
    let mut next = root.first_child();
    while let Some(child) = next {
        next = child.next_sibling();
        if child.is::<gtk4::Box>() {
            all.extend(widgets(&child));
        } else {
            all.push(child);
        }
    }
    all
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_picker_keeps_civil_dates_and_retires_open_drafts_on_new_bounds() {
    let mut host = trip();
    let mut drafts = input::Pickers::default();
    let first = drafts.stage(controls(&host), 0);
    let day = first.iter().find(|c| c.name == "Date").unwrap();
    let (tx, rx) = mpsc::channel();
    let field = forms::picker::Field::new(day.target, tx);
    let parent = Window::new();
    parent.set_child(Some(&field.button));
    field.update(day, day.picker.as_ref().unwrap());
    parent.present();
    let dialog = open(&field.button, &parent);
    assert_eq!(open(&field.button, &parent), dialog);
    let items = widgets(dialog.upcast_ref());
    let entry = items
        .iter()
        .find_map(|w| w.downcast_ref::<Entry>())
        .unwrap();
    let calendar = items
        .iter()
        .find_map(|w| w.downcast_ref::<gtk4::Calendar>())
        .unwrap();
    let apply = items
        .iter()
        .filter_map(|w| w.downcast_ref::<Button>())
        .find(|b| b.label().as_deref() == Some("Apply"))
        .unwrap();
    for text in ["0001-01-01", "9999-12-31", "2011-12-30"] {
        entry.set_text(text);
        assert_eq!(
            format!(
                "{:04}-{:02}-{:02}",
                calendar.year(),
                calendar.month() + 1,
                calendar.day()
            ),
            text
        );
        assert!(!apply.is_sensitive());
    }
    calendar.select_day(&glib::DateTime::from_iso8601("2028-02-29T12:00:00Z", None).unwrap());
    assert_eq!(entry.text(), "2028-02-29");
    assert!(apply.is_sensitive());
    let refresh = |drafts: &mut input::Pickers, host: &Host<_, _>| {
        let frame = drafts.stage(controls(host), 0);
        let date = frame.iter().find(|c| c.name == "Date").unwrap();
        field.update(date, date.picker.as_ref().unwrap());
    };
    refresh(&mut drafts, &host);
    assert!(dialog.is_visible());
    host.press(host.find("move").unwrap()).unwrap();
    host.frame().unwrap();
    refresh(&mut drafts, &host);
    assert!(!dialog.is_visible());
    apply.emit_clicked();
    assert!(rx.try_recv().is_err());
    parent.close();
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_picker_discards_unmapped_drafts_and_sends_the_visible_time_once() {
    let host = trip();
    let frame = controls(&host);
    let time = frame.iter().find(|c| c.name == "Time").unwrap();
    let (tx, rx) = mpsc::channel();
    let field = forms::picker::Field::new(time.target, tx);
    let parent = Window::new();
    parent.set_child(Some(&field.button));
    field.update(time, time.picker.as_ref().unwrap());
    parent.present();
    let old = open(&field.button, &parent);
    field.button.set_visible(false);
    assert!(!old.is_visible());
    field.button.set_visible(true);
    let dialog = open(&field.button, &parent);
    let items = widgets(dialog.upcast_ref());
    let entry = items
        .iter()
        .find_map(|w| w.downcast_ref::<Entry>())
        .unwrap();
    let mut choices = items
        .iter()
        .filter_map(|w| w.downcast_ref::<gtk4::DropDown>());
    let (hours, minutes) = (choices.next().unwrap(), choices.next().unwrap());
    let apply = items
        .iter()
        .filter_map(|w| w.downcast_ref::<Button>())
        .find(|b| b.label().as_deref() == Some("Apply"))
        .unwrap();
    entry.set_text("1:");
    apply.emit_clicked();
    assert!(dialog.is_visible());
    assert_eq!((hours.selected(), minutes.selected()), (24, 60));
    hours.set_selected(1);
    assert!(!apply.is_sensitive());
    minutes.set_selected(59);
    assert_eq!(entry.text(), "01:59");
    assert!(apply.is_sensitive());
    hours.set_selected(24);
    assert!(entry.text().is_empty());
    assert!(!apply.is_sensitive());
    assert!(rx.try_recv().is_err());
    hours.set_selected(1);
    assert_eq!(entry.text(), "01:59");
    assert!(apply.is_sensitive());
    apply.emit_clicked();
    apply.emit_clicked();
    assert!(
        matches!(rx.try_recv(), Ok(Action::Pick(t, _, text)) if t==time.target && text=="01:59")
    );
    assert!(rx.try_recv().is_err());
    parent.close();
}

fn tint(value: &str) -> Control {
    let source = format!(
        r#"component App:
  view:
    input type="color" value="{value}" aria-label="Tint"
"#
    );
    let mut host =
        Host::boot(contract::compile(&source).unwrap(), "/", (), (), (200, 100)).unwrap();
    host.frame().unwrap();
    controls(&host)
        .into_iter()
        .find(|c| c.kind == Kind::Color)
        .unwrap()
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
#[allow(deprecated)]
fn a_color_button_commits_the_displayed_color_if_the_field_value_differs() {
    use gtk4::prelude::{ColorChooserExt, DialogExt};
    for (value, expected) in [
        ("", "#000000"),
        ("red", "#000000"),
        ("#FFF", "#000000"),
        ("#3366AA", "#3366aa"),
        ("#3366aa", "#3366aa"),
    ] {
        let control = tint(value);
        let picker = control.picker.as_ref().unwrap();
        assert_eq!(picker.value, value);
        let (tx, rx) = mpsc::channel();
        let field = forms::picker::Field::new(control.target, tx);
        let parent = Window::new();
        parent.set_child(Some(&field.button));
        field.update(&control, picker);
        parent.present();
        let dialog = open(&field.button, &parent)
            .downcast::<gtk4::ColorChooserDialog>()
            .unwrap();
        assert_eq!(dialog.rgba(), gtk4::gdk::RGBA::parse(expected).unwrap());
        dialog.response(gtk4::ResponseType::Ok);
        glib::MainContext::default().block_on(glib::timeout_future_with_priority(
            glib::Priority::LOW,
            Duration::ZERO,
        ));
        if value != expected {
            assert!(
                matches!(rx.try_recv(), Ok(Action::Pick(_, _, text)) if text == expected),
                "{value:?}"
            );
        }
        assert!(rx.try_recv().is_err());
        parent.close();
    }
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn a_color_button_retires_an_open_choice_on_an_app_write_or_close() {
    let before = tint("#336699");
    let after = tint("#00ff00");
    let (tx, rx) = mpsc::channel();
    let field = forms::picker::Field::new(before.target, tx);
    let parent = Window::new();
    parent.set_child(Some(&field.button));
    field.update(&before, before.picker.as_ref().unwrap());
    parent.present();
    glib::MainContext::default().block_on(async {
        let old = open(&field.button, &parent);
        field.update(&after, after.picker.as_ref().unwrap());
        glib::timeout_future_with_priority(glib::Priority::LOW, Duration::ZERO).await;
        assert!(!old.is_visible());
        let next = open(&field.button, &parent);
        native::destroy(&parent).await;
        glib::timeout_future_with_priority(glib::Priority::LOW, Duration::ZERO).await;
        assert!(!next.is_visible());
        assert!(rx.try_recv().is_err());
    });
}

const ATTACH: &str = r#"component Attach:
  state log = "Waiting"
  state photos = false
  action preview(files: Picked[]):
    let next = "Input " + files.map(f => f.name).join(",")
    log = next
    photos = next == "Input lock"
  action picked(files: Picked[]):
    log = log + " then " + files.map(f => f.path + " " + f.type + " " + f.size.toString()).join(",")
  view:
    column:
      input type="file" accept="image/*" multiple input=preview change=picked aria-label="Attach" testId="files" disabled=photos
      input type="file" change=picked aria-label="Single"
      input type="file" aria-label="Display only"
      text log
"#;

fn attach() -> Host {
    let mut host = Host::boot(contract::compile(ATTACH).unwrap(), "/", (), (), (400, 500)).unwrap();
    host.frame().unwrap();
    host
}

#[test]
fn seeded_file_input_projects_an_accessible_button() {
    let host = attach();
    let frame = controls(&host);
    let (t, field) = selected(&frame, "Attach");
    assert_eq!(field.kind, Kind::File);
    assert_eq!(t.node, host.find("files").unwrap());
    let options = |name: &str| {
        let control = frame.iter().find(|c| c.name == name).unwrap();
        let options = control.files.as_ref().unwrap();
        (options.accept.as_str(), options.multiple)
    };
    assert_eq!(options("Attach"), ("image/*", true));
    assert_eq!(options("Single"), ("", false));
}

const NARROW: &str = r#"component Narrow:
  state one = false
  state log = "Waiting"
  action picked(files: Picked[]):
    log = files.map(f => f.name).join(",")
  action narrow:
    one = true
  view:
    column:
      input type="file" accept="image/*" multiple=(!one) change=picked aria-label="Attach"
      button "One" press=narrow testId="one"
      text log
"#;

fn narrow() -> Host<(), impl Http> {
    let mut host = Host::boot(contract::compile(NARROW).unwrap(), "/", (), (), (400, 500)).unwrap();
    host.frame().unwrap();
    host
}

#[test]
fn an_open_file_dialog_keeps_the_count_that_it_was_opened_with() {
    let mut host = narrow();
    let mut staged = input::Pickers::default();
    let (t, field) = selected(&staged.stage(controls(&host), 0), "Attach");
    host.press(host.find("one").unwrap()).unwrap();
    host.frame().unwrap();
    let next = staged.stage(controls(&host), 0);
    let options = next.iter().find_map(|c| c.files.as_ref()).unwrap();
    assert!(!options.multiple);
    assert!(staged.current(t, &field));
    assert_eq!(host.engine.picker(t.node).as_ref(), Some(&*field));
    let files = |first, second| {
        [
            ["app:/tmp/picked/a/0", first, "text/plain", "3"],
            ["app:/tmp/picked/a/1", second, "text/plain", "3"],
        ]
        .concat()
        .join("\0")
    };
    assert!(host.pick_files(t, Some(&files("one", "two"))).unwrap());
    host.frame().unwrap();
    assert!(controls(&host).iter().any(|c| c.title == "one,two"));

    // An app with collections posts the same selection to its engine.
    use exact_engine_api::{Engine, Event, FieldAction, ShownInputs, Verdict};
    let identity = host.engine.shown_identity();
    let revision = host.snapshot().header.revision;
    let field = Event::Field {
        node: t.node,
        action: FieldAction::Files(Some(files("three", "four"))),
    };
    host.engine
        .post_shown(identity, revision, t.generation, field);
    assert_eq!(host.engine.run(), Verdict::Accepted);
    host.settle().unwrap();
    host.frame().unwrap();
    assert!(controls(&host).iter().any(|c| c.title == "three,four"));
}

/// A window with only the button of the `Attach` input.
fn attach_button(controls: &[Control]) -> (Window, forms::picker::Field) {
    let (parent, field, ..) = attach_button_to(controls);
    (parent, field)
}

type Worker = (mpsc::Sender<Action>, mpsc::Receiver<Action>);

/// The same with the channel to the session worker.
fn attach_button_to(controls: &[Control]) -> (Window, forms::picker::Field, Worker) {
    let attach = controls.iter().find(|c| c.files.is_some()).unwrap();
    let (tx, rx) = mpsc::channel();
    let field = forms::picker::Field::new(attach.target, tx.clone());
    let parent = Window::new();
    parent.set_child(Some(&field.button));
    field.update(attach, attach.picker.as_ref().unwrap());
    parent.present();
    (parent, field, (tx, rx))
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn new_file_options_leave_an_open_dialog_alone() {
    let mut host = narrow();
    let mut staged = input::Pickers::default();
    let (parent, field) = attach_button(&staged.stage(controls(&host), 0));
    field.button.emit_clicked();
    assert_eq!(field.button.label().as_deref(), Some("Cancel selection"));
    host.press(host.find("one").unwrap()).unwrap();
    host.frame().unwrap();
    let next = staged.stage(controls(&host), 0);
    let attach = next.iter().find(|c| c.files.is_some()).unwrap();
    field.update(attach, attach.picker.as_ref().unwrap());
    assert_eq!(field.button.label().as_deref(), Some("Cancel selection"));
    field.button.emit_clicked();
    assert_eq!(field.button.label().as_deref(), Some("Attach"));
    glib::MainContext::default().block_on(native::destroy(&parent));
}

#[gtk4::test]
#[ignore = "requires a GTK display and a session bus"]
fn seeded_a_window_can_close_while_its_file_dialog_opens() {
    let mut staged = input::Pickers::default();
    let (parent, field) = attach_button(&staged.stage(controls(&narrow()), 0));
    glib::MainContext::default().block_on(async {
        // Both in one turn, so the display has not answered when the window closes.
        field.button.emit_clicked();
        native::destroy(&parent).await;
        drop((field, parent));
        // GTK handles what the display and the bus have answered before this low priority.
        glib::timeout_future_with_priority(glib::Priority::LOW, Duration::ZERO).await;
    });
}

#[test]
fn seeded_file_input_delivers_one_ordered_list_to_the_current_field() {
    let mut host = attach();
    let mut staged = input::Pickers::default();
    let first = staged.stage(controls(&host), 0);
    let (t, field) = selected(&first, "Attach");
    let (plain, _) = selected(&first, "Display only");
    let a = ["app:/tmp/picked/a/0", "one", "text/plain", "3"];
    let b = ["app:/tmp/picked/a/1", "two", "image/png", "77"];
    let both = [a, b].concat().join("\0");
    assert!(host.pick_files(plain, Some(&a.join("\0"))).unwrap());
    assert!(!host
        .pick_files(t, Some(&both.replace("/a/", "/../")))
        .unwrap());
    assert!(host.pick_files(t, Some(&both)).unwrap());
    host.frame().unwrap();
    let next = staged.stage(controls(&host), 0);
    assert!(next.iter().any(|c| c.title
        == "Input one,two then app:/tmp/picked/a/0 text/plain 3,app:/tmp/picked/a/1 image/png 77"));
    assert!(staged.current(t, &field));
    assert!(host
        .pick_files(t, Some(&a.join("\0").replace("one", "lock")))
        .unwrap());
    host.frame().unwrap();
    let last = staged.stage(controls(&host), 0);
    assert!(last.iter().any(|c| c.title == "Input lock"));
    assert!(!host.pick_files(t, Some(&both)).unwrap());
    staged.stage(Vec::new(), 0);
    staged.stage(controls(&host), 0);
    assert!(!staged.current(t, &field));
}

#[test]
fn seeded_collection_files_recheck_the_field_before_dispatch() {
    use exact_engine_api::{Engine, Event, FieldAction, ShownInputs, Verdict};
    let mut host = attach();
    let (target, _) = selected(&controls(&host), "Attach");
    let identity = host.engine.shown_identity();
    let revision = host.snapshot().header.revision;
    let wire = ["app:/tmp/picked/key/0", "lock", "text/plain", "4"].join("\0");
    let mut deliver = |generation, files: Option<&str>| {
        let field = Event::Field {
            node: target.node,
            action: FieldAction::Files(files.map(str::to_owned)),
        };
        assert_eq!(
            host.engine
                .post_shown(identity, revision, generation, field),
            Verdict::Queued
        );
        host.engine.run()
    };
    assert_eq!(
        deliver(target.generation + 1, Some(&wire)),
        Verdict::Dropped
    );
    // No action hears of a dismissal.
    assert_eq!(deliver(target.generation, None), Verdict::Dropped);
    // The filter is advisory. Input disables the field before change.
    assert_eq!(deliver(target.generation, Some(&wire)), Verdict::Accepted);
    host.settle().unwrap();
    host.frame().unwrap();
    assert!(controls(&host).iter().any(|c| c.title == "Input lock"));
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn label_click_must_begin_and_end_outside_the_control() {
    let row = Fixed::new();
    let check = gtk4::CheckButton::new();
    row.put(&check, 100., 0.);
    forms::label_click(row.upcast_ref());
    let click = row
        .observe_controllers()
        .iter::<glib::Object>()
        .flatten()
        .find_map(|o| o.downcast::<gtk4::GestureClick>().ok())
        .unwrap();
    let window = Window::new();
    window.set_child(Some(&row));
    window.present();
    let deadline = Instant::now() + Duration::from_secs(5);
    while row.width() == 0 || !check.is_mapped() {
        assert!(Instant::now() < deadline);
        glib::MainContext::default().iteration(false);
    }
    let y = f64::from(row.height()) / 2.;
    for (start, end, active) in [(110., 98., false), (98., 110., false), (98., 98., true)] {
        click.emit_by_name::<()>("pressed", &[&1i32, &start, &y]);
        click.emit_by_name::<()>("released", &[&1i32, &end, &y]);
        assert_eq!(check.is_active(), active, "{start} to {end}");
    }
    window.close();
}

/// Runs GTK until `ready` finds something.
#[track_caller]
fn until<T>(ready: impl Fn() -> Option<T>) -> T {
    let deadline = Instant::now() + Duration::from_secs(10);
    loop {
        if let Some(found) = ready() {
            return found;
        }
        assert!(Instant::now() < deadline);
        glib::MainContext::default().iteration(false);
    }
}

/// Runs a display test of this file in a process with a data directory of its own, because GTK
/// adds what a file dialog returns to the recently used files there. Returns whether this is
/// that process.
fn keeps_recent_files_apart(test: &str) -> bool {
    const CHILD: &str = "EXACT_TEST_RECENT_FILES";
    if std::env::var_os(CHILD).is_some() {
        return true;
    }
    let name = format!("{}::{test}", module_path!());
    let name = name.split_once("::").unwrap().1;
    let home = tempfile::tempdir().unwrap();
    let status = std::process::Command::new(std::env::current_exe().unwrap())
        .args([name, "--exact", "--ignored", "--nocapture"])
        .env("XDG_DATA_HOME", home.path())
        .env(CHILD, "1")
        .status()
        .unwrap();
    assert!(status.success());
    false
}

/// `NARROW` with an action that adds each failure and each dismissal to the log.
fn listening() -> Host {
    listening_to(NARROW)
}

fn listening_to(source: &str) -> Host {
    let source = source
        .replace("change=picked", "change=picked error=failed cancel=dismissed")
        .replace(
            "  action narrow:",
            "  action failed(message: string):\n    log = log + message\n  action dismissed:\n    log = log + \" cancel\"\n  action narrow:",
        );
    let plan = contract::compile(&source).unwrap();
    let links = api::desktop_links();
    let mut host: Host = Host::boot_product(plan, "/", (), (), (400, 500), links).unwrap();
    host.frame().unwrap();
    host
}

/// The window that `GtkFileDialog` opens where no portal answers.
#[allow(deprecated)]
fn file_dialog() -> Option<gtk4::FileChooserDialog> {
    let mut windows = Window::list_toplevels().into_iter();
    windows.find_map(|w| {
        w.downcast()
            .ok()
            .filter(|d: &gtk4::FileChooserDialog| d.is_visible())
    })
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
#[allow(deprecated)]
fn a_failed_import_leaves_the_file_button_ready_for_another_try() {
    if !keeps_recent_files_apart("a_failed_import_leaves_the_file_button_ready_for_another_try") {
        return;
    }
    let mut host = listening();
    let mut staged = input::Pickers::default();
    let (parent, field, (tx, rx)) = attach_button_to(&staged.stage(controls(&host), 0));
    let folder = tempfile::tempdir().unwrap();
    let path = folder.path().join("one.txt");
    let mut store = forms::files::Store::default();
    let caption = |text: &str| (field.button.label()? == text).then_some(());
    for (title, log) in [("Attach", "Waitingcopy-failed"), ("one.txt", "one.txt")] {
        std::fs::write(&path, "1").unwrap();
        field.button.emit_clicked();
        let dialog = until(file_dialog);
        dialog.set_file(&gtk4::gio::File::for_path(&path)).unwrap();
        // The dialog reads the folder before it selects the file.
        until(|| (dialog.files().n_items() == 1).then_some(()));
        if title == "Attach" {
            std::fs::remove_file(&path).unwrap();
        }
        dialog.response(gtk4::ResponseType::Accept);
        // The worker gets the answer of the dialog and then the finished copy.
        for _ in 0..2 {
            let Action::Files(job) = until(|| rx.try_recv().ok()) else {
                panic!("missing selection")
            };
            store.handle(*job, &tx, None, &mut host).unwrap();
        }
        host.frame().unwrap();
        until(|| caption(title));
        assert!(controls(&host).iter().any(|c| c.title == log), "{log}");
    }
    glib::MainContext::default().block_on(native::destroy(&parent));
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
#[allow(deprecated)]
fn a_folder_input_opens_a_folder_dialog_and_hands_over_the_files() {
    let name = "a_folder_input_opens_a_folder_dialog_and_hands_over_the_files";
    if !keeps_recent_files_apart(name) {
        return;
    }
    let source = NARROW.replace("type=\"file\"", "type=\"file\" webkitdirectory=true");
    let mut host = listening_to(&source);
    let mut staged = input::Pickers::default();
    let (parent, field, (tx, rx)) = attach_button_to(&staged.stage(controls(&host), 0));
    let home = tempfile::tempdir().unwrap();
    let album = home.path().join("photos");
    std::fs::create_dir(&album).unwrap();
    std::fs::write(album.join("one.png"), "1").unwrap();
    field.button.emit_clicked();
    let dialog = until(file_dialog);
    assert_eq!(dialog.action(), gtk4::FileChooserAction::SelectFolder);
    dialog.set_file(&gtk4::gio::File::for_path(&album)).unwrap();
    // Until the dialog has read the disk, its answer is the folder that it opened with.
    until(|| (dialog.file()?.path()? == album).then_some(()));
    dialog.response(gtk4::ResponseType::Accept);
    let mut store = forms::files::Store::default();
    for _ in 0..2 {
        let Action::Files(job) = until(|| rx.try_recv().ok()) else {
            panic!("missing selection")
        };
        store.handle(*job, &tx, None, &mut host).unwrap();
    }
    host.frame().unwrap();
    until(|| (field.button.label()? == "photos").then_some(()));
    assert!(controls(&host).iter().any(|c| c.title == "one.png"));
    glib::MainContext::default().block_on(native::destroy(&parent));
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
#[allow(deprecated)]
fn seeded_a_dismissed_file_dialog_sends_one_cancel_and_keeps_the_selection() {
    let name = "seeded_a_dismissed_file_dialog_sends_one_cancel_and_keeps_the_selection";
    if !keeps_recent_files_apart(name) {
        return;
    }
    let mut host = listening();
    let mut staged = input::Pickers::default();
    let (parent, field, (tx, rx)) = attach_button_to(&staged.stage(controls(&host), 0));
    let folder = tempfile::tempdir().unwrap();
    let path = folder.path().join("one.txt");
    std::fs::write(&path, "1").unwrap();
    let mut store = forms::files::Store::default();
    let caption = |text: &str| (field.button.label()? == text).then_some(());
    let job = || match until(|| rx.try_recv().ok()) {
        Action::Files(job) => *job,
        _ => panic!("missing answer"),
    };
    let mut handle = |host: &mut Host, job| {
        store.handle(job, &tx, None, host).unwrap();
        host.frame().unwrap();
    };
    let log = |host: &Host, text: &str| controls(host).iter().any(|c| c.title == text);
    let closed = || file_dialog().is_none().then_some(());

    let choose = || {
        field.button.emit_clicked();
        let dialog = until(file_dialog);
        dialog.set_file(&gtk4::gio::File::for_path(&path)).unwrap();
        until(|| (dialog.files().n_items() == 1).then_some(()));
        dialog.response(gtk4::ResponseType::Accept);
        until(closed);
        // The dialog is told of a cancellation once GTK has nothing else to do.
        while glib::MainContext::default().iteration(false) {}
    };

    choose();
    handle(&mut host, job());
    handle(&mut host, job());
    until(|| caption("one.txt"));
    assert!(log(&host, "one.txt"));

    // Cancel in the dialog.
    field.button.emit_clicked();
    until(file_dialog).response(gtk4::ResponseType::Cancel);
    handle(&mut host, job());
    until(closed);
    assert!(log(&host, "one.txt cancel"));
    assert!(caption("one.txt").is_some());

    // The button that opened the dialog closes it too.
    field.button.emit_clicked();
    until(file_dialog);
    field.button.emit_clicked();
    assert!(caption("one.txt").is_some());
    handle(&mut host, job());
    until(closed);
    assert!(log(&host, "one.txt cancel cancel"));

    // The button stops an import whose copy waits for the worker.
    choose();
    handle(&mut host, job());
    let copied = job();
    field.button.emit_clicked();
    handle(&mut host, job());
    handle(&mut host, copied);
    until(|| caption("one.txt"));
    assert!(log(&host, "one.txt cancel cancel cancel"));
    while glib::MainContext::default().iteration(false) {}
    let windows = Window::list_toplevels();
    assert_eq!(windows.iter().filter(|w| w.is_visible()).count(), 1);

    // The worker gives up an import on its own thread, and the field leaves.
    let child = parent.child().unwrap();
    choose();
    forms::files::tests::cancel_on_another_thread(job());
    parent.set_child(gtk4::Widget::NONE);
    parent.set_child(Some(&child));
    until(|| child.is_mapped().then_some(()));

    // The field leaves while its dialog is open.
    field.button.emit_clicked();
    until(file_dialog);
    parent.set_child(gtk4::Widget::NONE);
    until(closed);
    glib::MainContext::default().block_on(native::destroy(&parent));
    assert!(rx.try_recv().is_err());
    assert!(log(&host, "one.txt cancel cancel cancel"));
}
