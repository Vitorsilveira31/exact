//! A scene the host refuses or has not acknowledged yet, and what the next one says.
use super::*;

#[test]
fn refused_change_recovers_whole_and_a_dropped_refusal_stalls() {
    for drop_refusal in [false, true] {
        let mut session = hello(81);
        let first = presented(&mut session);
        let mut held = exact_scene::Snapshot::default();
        held.apply(&first).unwrap();
        session.resize(190., 500., 17.).unwrap();
        let next = session.take().unwrap();
        let mut bad = next.clone();
        bad.header.base += 1;
        assert!(held.apply(&bad).is_err());
        assert_eq!(held.header.revision, first.header.revision);
        if !drop_refusal {
            let ack = Acknowledgement::new(
                next.header.session,
                next.header.revision,
                next.header.generation,
            );
            assert!(unsafe { exact_session_refuse((&mut session as *mut Session).cast(), &ack) });
        }
        let recovered = session.take();
        assert_eq!(
            recovered.is_some(),
            !drop_refusal,
            "dropping refusal must stall this same take path"
        );
        if let Some(recovered) = recovered {
            assert_ne!(recovered.header.whole, 0);
            held.apply(&recovered).unwrap();
            assert_eq!(
                frames(&recovered),
                frames(&hello_at(82, 190., 500., 17.).take().unwrap())
            );
        }
    }
}

#[test]
fn refused_drive_open_reports_once_then_quiet_take_has_no_apply_error() {
    let mut s = hello(90);
    presented(&mut s);
    let step = br#"{"open":"/missing"}"#;
    unsafe {
        let mut len = 0;
        let bytes = exact_session_drive(
            (&mut s as *mut Session).cast(),
            step.as_ptr(),
            step.len(),
            &mut len,
        );
        let result: serde_json::Value =
            serde_json::from_slice(slice::from_raw_parts(bytes, len)).unwrap();
        assert!(result["refusal"]
            .as_str()
            .unwrap_or_default()
            .contains("unknown location"));
    }
    assert!(s.take().is_none());
    assert!(
        s.error.is_empty(),
        "reported open refusal became an apply error: {}",
        s.error
    );
}

#[test]
fn a_reported_location_refusal_does_not_become_a_later_apply_error() {
    let mut s = hello(91);
    presented(&mut s);
    assert!(!s.open("/missing"));
    unsafe {
        let raw = (&mut s as *mut Session).cast();
        let mut len = 0;
        let error = exact_session_error(raw, &mut len);
        assert!(std::str::from_utf8(slice::from_raw_parts(error, len))
            .unwrap()
            .contains("unknown location"));
        assert!(s.take().is_none());
        exact_session_error(raw, &mut len);
        assert_eq!(len, 0, "reported refusal survived into the quiet take");
    }
}

#[test]
fn withheld_acknowledgement_keeps_the_shown_revision_during_two_updates() {
    fn accepts(early: bool, updates: usize) -> bool {
        let plan=contract::compile("component Counter\n  state count = 0\n  action increment\n    count = count + 1\n  view\n    button press=increment\n      text `${count}`\n").unwrap();
        let mut s =
            Session::boot::<true>(&plan.encode(), 91, 390., 700., 17., Box::new(Measured)).unwrap();
        let shown = s.take().unwrap();
        let mut held = exact_scene::Snapshot::default();
        held.apply(&shown).unwrap();
        let node = shown
            .nodes
            .iter()
            .find(|n| n.flags & exact_scene::flag::PRESSABLE != 0)
            .unwrap();
        let ack = Acknowledgement::new(91, shown.header.revision, shown.header.generation);
        if early {
            s.engine().unwrap().acknowledge(ack);
        }
        for _ in 0..updates {
            assert!(s.post(Event::Shown {
                revision: shown.header.revision,
                generation: node.generation,
                input: Box::new(Event::Press { node: node.node })
            }));
            assert_eq!(s.engine().unwrap().run(), Verdict::Accepted);
            if s.take().is_some() {
                return false;
            }
        }
        assert_eq!(held.header.revision, shown.header.revision);
        assert_eq!(s.engine().unwrap().acknowledge(ack), Verdict::Accepted);
        let next = s.take().unwrap();
        held.apply(&next).unwrap();
        held.tables()
            .sides
            .texts
            .values()
            .any(|(_, text)| text == &updates.to_string())
    }
    for updates in [1, 2] {
        assert!(accepts(false, updates));
        assert!(
            !accepts(true, updates),
            "early acknowledgement seed escaped"
        );
    }
}
