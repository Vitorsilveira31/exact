//! Which of the elements that a change removes play `-exact-exit-animation` (LLP 1063).
use super::*;
use exact_scene::motion::decode_base64_wire;

const EXITS: &str = r##"
routes nav:
  home "/"
  photo "/photo"

keyframes leave:
  to opacity=0 translate="0px 50%"

component App:
  state step = 0
  action next:
    step = step + 1
  action open:
    nav = push(nav, "/photo")
  view:
    column width="100%" height="100%" navigationBack="back":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` position="absolute" inset=0 -exact-exit-animation="leave 1s":
          if e.name == "home":
            button "Next" testId="next" press=next
            button "Open" testId="open" press=open
            if step < 1:
              box testId="outer" height=40 -exact-exit-animation="leave 300ms linear":
                box height=20 -exact-exit-animation="leave 1s"
            if step < 2:
              box height=40:
                box height=20 -exact-exit-animation="leave 1s"
            list height=100 virtualized=true estimated-item-height=20:
              for n in [1, 2, 3].filter(n => step < 3 || n != 2) key=n:
                row testId=`row-${n}` height=20 -exact-exit-animation="leave 1s"
            if step < 4:
              box height=40 -exact-exit-animation=(step < 9 ? "none" : "leave 1s")
              box role="listitem" testId="item" height=40 -exact-exit-animation="leave 300ms":
                box height=20 -exact-exit-animation="leave 1s"
          else:
            text "Photo" -exact-exit-animation="leave 1s"
"##;

#[test]
fn only_the_outermost_element_of_a_page_that_stays_plays_its_exit() {
    let mut session = boot_session(EXITS);
    let mut mirror = Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let row = mirror.by_test_id("row-2").unwrap();
    let mut left = Vec::new();
    for (now, step) in ["next", "next", "next", "next", "open", "back"]
        .into_iter()
        .enumerate()
    {
        let now = now as u64 * 10;
        if step == "back" {
            assert!(session.back(now));
        } else {
            let id = mirror.by_test_id(step).unwrap();
            let generation = mirror.nodes[&id].generation;
            assert!(session.press(mirror.revision, id, generation, now));
        }
        let delta = session.take_and_acknowledge_delta().expect(step);
        assert_eq!(session.last_error(), "", "{step}");
        mirror.apply(&delta);
        left.push(std::mem::take(&mut mirror.leaving));
    }
    assert_eq!(
        left.iter().map(Vec::len).collect::<Vec<_>>(),
        [1, 0, 1, 1, 0, 0]
    );
    let (outer, wire) = &left[0][0];
    assert_eq!(outer.test_id, "outer");
    let exit = decode_base64_wire(wire).unwrap().exit;
    let last = exit[0].stops.last().unwrap();
    assert_eq!((exit.len(), exit[0].duration_ms), (1, 300.));
    assert_eq!(
        (last.opacity, last.translate),
        (Some(0.), Some([0., 0., 0., 50.]))
    );
    // The list's own item goes with the row.
    assert_eq!(left[2][0].0.children, [row]);
    assert_eq!(left[3][0].0.test_id, "item");
}
