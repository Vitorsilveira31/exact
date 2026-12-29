use super::*;
use std::{sync::mpsc::channel, time::Duration};

#[test]
fn seeded_a_refused_edit_keeps_the_last_value_waiting_for_disk() {
    while_busy(None);
}

#[test]
fn seeded_a_later_edit_does_not_hide_the_refusal() {
    while_busy(Some(Value::from("short")));
}

fn while_busy(later: Option<Value>) {
    let source = "component App:\n  state label = \"\" persist\n  view:\n    text label\n";
    let plan = contract::compile(source).unwrap();
    let id = SlotsId(0);
    let dir = tempfile::tempdir().unwrap();
    let folder = Folder::open(dir.path().into()).unwrap().unwrap();
    let (started, busy) = channel();
    let (resume, paused) = channel();
    let (tell, told) = channel();
    let limit = Duration::from_secs(20);
    let report = move |e| tell.send(e).unwrap();
    let mut first = true;
    let settings = Settings::with_writer(&folder, report, move |path, bytes| {
        if first {
            first = false;
            started.send(()).unwrap();
            paused.recv_timeout(limit).unwrap();
        }
        write(path, bytes)
    })
    .unwrap();
    settings.save(&plan, id, &Value::from("A"));
    busy.recv_timeout(limit).unwrap();

    // A string has a one-byte tag and a four-byte length.
    let full = Value::from("b".repeat(262_139));
    settings.save(&plan, id, &Value::from("AB"));
    settings.save(&plan, id, &full);
    settings.save(&plan, id, &Value::from("b".repeat(262_140)));
    if let Some(value) = &later {
        settings.save(&plan, id, value);
    }
    let waiting = settings.load(&plan, id);
    resume.send(()).unwrap();
    drop(settings);

    let reopened = Settings::open(&folder, |_| {}).unwrap();
    assert_eq!(
        told.try_iter().collect::<Vec<_>>(),
        ["the value is larger than 256 KiB"]
    );
    let expected = later.unwrap_or(full);
    assert!(reopened.load(&plan, id).as_ref() == Some(&expected));
    assert!(waiting.as_ref() == Some(&expected));
}
