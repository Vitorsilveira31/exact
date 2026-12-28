//! `-exact-max-zoom` from the plan to the wire: a scroller carries the most that its child grows.

use super::*;

const PHOTO: &str = r#"component App:
  state most = 4
  state zooms = true
  action less:
    most = 0
  action plain:
    zooms = false
  view:
    column width=300:
      button "Less" press=less testId="less"
      button "Plain" press=plain testId="plain"
      if zooms:
        scroll height=200 -exact-max-zoom=most testId="photo":
          column width="100%" height="100%"
      else:
        scroll height=200 testId="other":
          column width="100%" height="100%"
"#;

#[test]
fn a_scroller_carries_the_most_that_its_child_grows() {
    let plan = contract::compile(PHOTO).unwrap();
    let mut session = Session::boot(
        &plan.encode(),
        1,
        exact_engine_api::DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let mut scene = wire::Mirror::default();
    let mut press = |name: Option<&str>| {
        if let Some(id) = name.map(|name| scene.by_test_id(name).unwrap()) {
            let generation = scene.nodes[&id].generation;
            assert!(session.press(scene.revision, id, generation, 1));
        }
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        let zoom = |name| Some(scene.nodes[&scene.by_test_id(name)?].max_zoom);
        (zoom("photo"), zoom("other"))
    };
    assert_eq!(press(None), (Some(Some(4.)), None));
    // A computed maximum has a floor of 1.
    assert_eq!(press(Some("less")), (Some(Some(1.)), None));
    assert_eq!(press(Some("plain")), (None, Some(None)));
}
