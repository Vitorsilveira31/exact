//! `scrollBy` and `scrollMetrics` in a real window (LLP 1172.002 E7).
use super::super::layers::tests::{in_window, labelled, Hand};
use super::*;

async fn scroll_from_actions() {
    let hand = Hand::opened("Look outer").await;
    let press = |text: &str| {
        let label = labelled(hand.0.upcast_ref(), text).unwrap();
        let button = label.ancestor(gtk4::Button::static_type()).unwrap();
        button.downcast::<gtk4::Button>().unwrap().emit_clicked();
    };
    let looks = async |id: &str, answer: &str| {
        press(&format!("Look {id}"));
        hand.shows(&format!("Saw {answer}")).await;
    };
    looks("outer", "0,0 200x550 200x100").await;
    // The answer counts the rows of the last commit, not those of the first layout.
    press("Grow");
    looks("outer", "0,0 200x1050 200x100").await;

    press("Page");
    hand.shows("Heard 0,120 200x1050 200x100").await;
    looks("outer", "0,120 200x1050 200x100").await;
    looks("inner", "0,0 200x400 200x50").await;
    press("Down");
    hand.shows("Heard 0,320 200x1050 200x100").await;
    press("Page end");
    hand.shows("Heard 0,950 200x1050 200x100").await;
    press("Up");
    hand.shows("Heard 0,0 200x1050 200x100").await;
    looks("inner", "0,0 200x400 200x50").await;

    // No event tells when these have moved, so ask until they have.
    let settles = async |id: &str, answer: &str| {
        for _ in 0..250 {
            press(&format!("Look {id}"));
            glib::timeout_future(std::time::Duration::from_millis(20)).await;
            if labelled(hand.0.upcast_ref(), &format!("Saw {answer}")).is_some() {
                return;
            }
        }
        panic!("{id} never came to {answer}");
    };
    press("Across");
    settles("rail", "50,0 1200x40 300x40").await;
    // This one can move both ways, but its content overflows only across.
    press("Wide");
    settles("wide", "50,0 320x20 200x20").await;
    // The engine keeps the way down of a scroller that moves both ways.
    press("Both");
    settles("both", "0,70 300x400 200x50").await;
    press("Both across");
    glib::timeout_future(std::time::Duration::from_millis(200)).await;
    looks("inner", "0,0 200x400 200x50").await;
    looks("both", "0,70 300x400 200x50").await;
    hand.0.close();
}

#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn actions_move_a_scroller_and_read_where_it_is() {
    let source = include_str!("../../../tests/desktop/scroll.contract");
    in_window(
        "scroll::action_tests::actions_move_a_scroller_and_read_where_it_is",
        contract::compile(source).unwrap(),
        scroll_from_actions(),
    );
}
