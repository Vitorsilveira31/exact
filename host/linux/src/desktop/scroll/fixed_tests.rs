//! `position="fixed"` in a real window.
use super::*;
use crate::desktop::layers::{
    bounds,
    tests::{in_window, labelled, Hand},
};

const PAGE: &str = r##"component App
  state picked = -1
  action pick(n: number)
    picked = n
  view
    column width="100%"
      scroll width="100%" height=200
        column width="100%"
          for n in range(40) key=n
            button press=pick(n) width="100%" height=60
              text `Row ${n}`
          if picked == 200
            button "Under" position="fixed" right=20 bottom=10 width=80 height=40 press=pick(300)
          view position="fixed" right=20 bottom=10 width=80 height=40 background-color="#aa0000"
            button "Add" press=pick(100) width=60 height=40
      text (picked == 100 ? "Added" : `Picked ${picked}`)
      view translate="0px 0px" width=180 height=100
        scroll width=180 height=60
          view width=180 height=300
          button "Local" position="fixed" right=0 bottom=0 width=80 height=40 press=pick(200)
      view width="100%" height=900 background-color="#eeeeee"
      text "End"
"##;

fn axes(window: &Window) -> [Adjustment; 2] {
    let add = labelled(window.upcast_ref(), "Row 0").unwrap();
    let port = |w: &Widget| {
        w.ancestor(ScrolledWindow::static_type())
            .and_downcast::<ScrolledWindow>()
            .unwrap()
    };
    let list = port(&add);
    let page = port(&list.parent().unwrap());
    [list, page].map(|port| port.vadjustment())
}

async fn painted(window: &Window) {
    let clock = window.frame_clock().unwrap();
    let (send, receive) = futures_channel::oneshot::channel();
    let once = Cell::new(Some(send));
    let handler = clock.connect_after_paint(move |_| {
        if let Some(send) = once.take() {
            let _ = send.send(());
        }
    });
    window.queue_draw();
    receive.await.unwrap();
    clock.disconnect(handler);
}

async fn use_a_fixed_button() {
    let hand = Hand::opened("Row 0").await;
    let place = || bounds(&labelled(hand.0.upcast_ref(), "Add").unwrap(), &hand.0).unwrap();
    painted(&hand.0).await;
    let local = || bounds(&labelled(hand.0.upcast_ref(), "Local").unwrap(), &hand.0).unwrap()[1];
    let start = place();
    let [list, page] = axes(&hand.0);
    assert!(page.upper() >= page.page_size() + 60.);
    let extent = page.upper();
    list.set_value(600.);
    painted(&hand.0).await;
    assert_eq!(list.value(), 600.);
    assert_eq!(place(), start);
    hand.click("1", "Add").await;
    hand.shows("Added").await;
    assert_eq!(place(), start);
    hand.click("1", "Row 11").await;
    hand.shows("Picked 11").await;
    // A translated ancestor holds its own fixed button and moves with the page.
    hand.click("1", "Local").await;
    hand.shows("Picked 200").await;
    let before = local();
    page.set_value(60.);
    painted(&hand.0).await;
    assert_eq!(place(), start);
    assert_eq!(page.value(), 60.);
    assert_eq!(local(), before - 60);
    // The box that Local mounted is written before Add, so Add still takes the press.
    assert!(labelled(hand.0.upcast_ref(), "Under").is_some());
    // A revision that arrives while the page is scrolled keeps it there.
    hand.click("1", "Add").await;
    hand.shows("Added").await;
    painted(&hand.0).await;
    assert_eq!((place(), page.upper()), (start, extent));
    hand.0.close();
}

#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn seeded_a_fixed_button_stays_while_its_list_and_its_page_scroll() {
    in_window(
        "scroll::fixed_tests::seeded_a_fixed_button_stays_while_its_list_and_its_page_scroll",
        contract::compile(PAGE).unwrap(),
        use_a_fixed_button(),
    );
}
