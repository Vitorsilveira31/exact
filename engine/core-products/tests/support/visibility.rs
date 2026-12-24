use super::*;

#[test]
fn only_the_slot_product_needs_component_support_for_hidden_text() {
    use exact_core_plan::COMPONENTS;

    const INLINE: Links = include!(concat!(env!("OUT_DIR"), "/hidden-scroll-text.with.rs"));
    const SLOT: Links = include!(concat!(env!("OUT_DIR"), "/hidden-slot-text.with.rs"));
    let mask = COMPONENTS | HIDDEN_TEXT;
    assert_eq!(INLINE.selection() & mask, HIDDEN_TEXT);
    assert_eq!(SLOT.selection() & mask, mask);

    let bytes = include_bytes!(concat!(env!("OUT_DIR"), "/hidden-slot-text.plan"));
    let plan = Plan::decode(bytes).unwrap();
    assert_eq!(plan.component_uses.len(), 2);
    assert!(plan
        .component_use_frames
        .iter()
        .any(|f| f.slot_arm.is_some()));
    let links = SLOT.in_column(StyleColumn::Web);
    let missing = links
        .admit_linked::<false, { SLOT.selection() & !COMPONENTS }>(&plan)
        .unwrap()
        .missing;
    assert_eq!(missing.get("components.unlinked"), Some(&1), "{missing:?}");
}

pub(super) fn check_fill(engine: &mut impl Engine, scene: &Snapshot, turn: usize) {
    use exact_scene::{Kind, Label, Paint, Text};

    let button = find(engine, "apply");
    let panel = scene.item(scene.parent(button).unwrap()).unwrap();
    let (last, reserved) = panel.children.split_last().unwrap();
    assert_eq!(*last, button);
    assert_eq!(reserved.len(), if turn == 1 { 0 } else { 2 });
    for &id in reserved {
        let node = scene.item(id).unwrap().node;
        assert_eq!(node.kind, Kind::Box as u32);
        assert_eq!(node.height, 24.);
        assert!(scene.inert(id));
        assert!(!scene.reading_order().contains(&id));
        assert_eq!(scene.name(id).as_deref(), Some(""));
        assert!(scene.row::<Text>(id).is_none());
        assert!(scene.row::<Label>(id).is_none());
        assert!(scene.row::<Paint>(id).is_none());
    }
    let node = scene.tables().roots[0];
    let Answered::Texts(words) = engine.sync(Question::Text { node }).unwrap() else {
        panic!("missing root text");
    };
    assert!(words.iter().any(|word| word == "Footer"));
    assert!(!words.iter().any(|word| word == "Reserved"));
}
