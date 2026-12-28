use super::*;

#[test]
fn seeded_transfer_withdraws_pending_authority_before_a_late_worker() {
    let expired = Permission {
        deadline: std::time::Instant::now(),
        ..Default::default()
    };
    assert!(!expired.claim());
    let before = Permission::default();
    assert!(before.cancel());
    assert!(!before.claim());
    assert!(before.cancel());
    let after = Permission::default();
    assert!(after.claim());
    assert!(!after.cancel());
    assert!(!after.claim());
}

#[test]
fn seeded_transfer_rejects_a_proposal_after_the_frame_or_visit_changes() {
    let target = Target {
        node: 1,
        generation: 1,
        visit: 3,
    };
    let proposal = Event::Preview {
        id: 1,
        frame: 4,
        target,
        path: vec![],
    };
    assert!(proposal.current(4, |t| t == target));
    assert!(!proposal.current(5, |_| true));
    assert!(!proposal.current(4, |t| t.visit == 4));
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn a_drag_source_outlives_the_timer_of_a_press() {
    let root = gtk4::Overlay::new();
    let controller = Controller::new(&root, std::sync::mpsc::channel().0, Default::default());
    let source = root
        .observe_controllers()
        .iter::<glib::Object>()
        .find_map(|c| c.unwrap().downcast::<gtk4::DragSource>().ok())
        .unwrap();
    source.emit_by_name::<()>("begin", &[&None::<gdk::EventSequence>]);
    let source = {
        let weak = source.downgrade();
        drop((source, controller, root));
        weak
    };
    let wait = |ms| {
        let time = std::time::Duration::from_millis(ms);
        glib::MainContext::default().block_on(glib::timeout_future(time));
    };
    // GTK started its timer first, so it has run when this wait ends.
    wait(100);
    assert!(source.upgrade().is_some(), "GTK wrote to a freed source");
    let end = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while source.upgrade().is_some() {
        assert!(std::time::Instant::now() < end, "the source stays");
        wait(10);
    }
}
