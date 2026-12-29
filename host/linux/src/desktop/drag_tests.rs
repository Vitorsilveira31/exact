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

#[test]
#[ignore = "requires Xvfb with xdotool and no window manager"]
fn escape_cancels_a_drag_before_the_page_can_prevent_it() {
    use layers::tests::{in_window, labelled, Hand};
    let source = include_str!("../../trials/gtk/transfer.contract")
        .replace(
            "  view:",
            "  action key(k: string):\n    trail = trail + k\n    preventDefault()\n  view:",
        )
        .replace("column width", "column keydown=key width");
    let name = "drag::tests::escape_cancels_a_drag_before_the_page_can_prevent_it";
    in_window(name, contract::compile(&source).unwrap(), async {
        let hand = Hand::opened("Peak").await;
        let label = labelled(hand.0.upcast_ref(), "Peak").unwrap();
        let [x, y, w, h] = layers::bounds(&label, &hand.0).unwrap();
        let (dx, dy) = hand.0.surface_transform();
        let x = x + w / 2 + dx as i32;
        let y = (y + h / 2 + dy as i32).to_string();
        hand.run(&["mousemove", "--window", "%1", &x.to_string(), &y])
            .await;
        hand.run(&["mousedown", "1"]).await;
        for i in 0..30 {
            let next = x + if i % 2 == 0 { 30 } else { 10 };
            hand.run(&["mousemove", "--window", "%1", &next.to_string(), &y])
                .await;
            if labelled(hand.0.upcast_ref(), "Events S").is_some() {
                break;
            }
        }
        hand.shows("Events S").await;
        hand.key("Escape").await;
        hand.shows("Events SE").await;
        hand.run(&["mouseup", "1"]).await;
        hand.key("Escape").await;
        hand.shows("Events SEEscape").await;
        hand.0.close();
    });
}
