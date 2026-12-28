//! Android's Back leaves a routed picker without a result (LLP 1212 D2).

use super::*;

#[test]
fn system_back_cancels_a_routed_picker() {
    let source = include_str!("../../../../apple/tool/tests/navigation/visit_picker.contract");
    let viewport = exact_engine_api::DEFAULT_VIEWPORT;
    let insets = SafeAreaInsets::default();
    let plan = compile_plan(source);
    let mut session = Session::boot(&plan, 1, viewport, insets, FixedMeasure).unwrap();
    let mut scene = wire::Mirror::default();
    while let Some(delta) = session.take_and_acknowledge_delta() {
        scene.apply(&delta);
    }
    let mut now = 0;
    // The picked deck after each step. Android's Back button, gesture and key all arrive at `back`.
    let mut step = |id: Option<&str>| {
        now += 1;
        let done = match id {
            Some(id) => {
                let node = scene.by_test_id(id).unwrap();
                let generation = scene.nodes[&node].generation;
                session.press(scene.revision, node, generation, now)
            }
            None => session.back(now),
        };
        assert!(done, "{id:?}");
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        let draft = scene.any_by_test_id("draft-0")[0];
        scene.texts_under(draft).concat()
    };
    step(Some("show-0"));
    assert_eq!(step(None), "Draft / Inbox");
    step(Some("show-0"));
    assert_eq!(step(Some("select-2")), "Draft / Travel");
}
