//! What the drag of a scroller does to the software keyboard, on Android's wire.
#![cfg(exact_native)]

mod wire;

use exact_android::{
    FixedMeasure, Session, FLAG_KEYBOARD_FOLLOWS as FOLLOWS, FLAG_KEYBOARD_ON_DRAG as ON_DRAG,
};
use exact_engine_api::{SafeAreaInsets, DEFAULT_VIEWPORT};

const CHAT: &str = r#"component App:
  state mode = "none"
  action choose(next: string):
    mode = next
  view:
    column:
      list keyboardDismissMode=mode height=200 testId="messages":
        text "Hello" height=400
      list keyboardDismissMode=mode height=200 testId="fits":
        text "Hello"
      scroll height=200 testId="plain":
        text "Hello" height=400
      button "drag" press=choose("on-drag") testId="on-drag"
      button "follow" press=choose("interactive") testId="interactive"
      button "both" press=choose("interactive-with-accessory") testId="interactive-with-accessory"
      button "accessory" press=choose("on-drag-with-accessory") testId="on-drag-with-accessory"
      button "none" press=choose("none") testId="none"
"#;

#[test]
fn a_scroller_carries_its_dismissal_through_edits() {
    let plan = contract::compile(CHAT).unwrap();
    let mut session = Session::boot(
        &plan.encode(),
        1,
        DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let mode = |scene: &wire::Mirror, name: &str| {
        scene.nodes[&scene.by_test_id(name).unwrap()].flags & (ON_DRAG | FOLLOWS)
    };
    assert_eq!(mode(&scene, "messages"), 0);
    assert_eq!(mode(&scene, "plain"), 0);

    for (now, (name, expected)) in [
        ("on-drag", ON_DRAG),
        ("interactive", FOLLOWS),
        ("none", 0),
        ("interactive-with-accessory", FOLLOWS),
        ("on-drag-with-accessory", ON_DRAG),
    ]
    .into_iter()
    .enumerate()
    {
        let button = scene.by_test_id(name).unwrap();
        let generation = scene.nodes[&button].generation;
        assert!(session.press(scene.revision, button, generation, now as u64));
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
        assert_eq!(mode(&scene, "messages"), expected, "{name}");
        assert_eq!(mode(&scene, "fits"), expected, "{name}, no scrolling");
        assert_eq!(mode(&scene, "plain"), 0, "{name}");
    }
}
