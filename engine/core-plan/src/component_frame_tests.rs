//! Component regions, display sources and frames of a plan whose components are called in place.
use super::*;

fn framed_calls() -> Plan {
    let source = include_str!("../tests/fixtures/display-length-fill.contract");
    let p = contract::compile_at_tier(source, contract::ComponentTier::Frames).unwrap();
    Plan::decode(&p.encode()).unwrap()
}

#[test]
fn component_indexes_keep_fill_regions_and_first_definition_and_call_order() {
    let mut p = framed_calls();
    let def = p.component_defs[0].clone();
    let root = p
        .nodes
        .iter()
        .find(|n| n.arm == Some(def.arm) && n.parent.is_none())
        .unwrap();
    let expected = p
        .region(p.arm(p.component_uses[0].arm.unwrap()).region)
        .parent;
    assert!(expected.is_some());
    p.component_uses[1].arm = None;
    p.component_uses[1].parent = None;
    p.validate().unwrap();
    assert_eq!(p.layout_parents()(&root), expected);
    let check = |p: &Plan| {
        let marks = p.component_regions();
        assert!(marks.iter().filter(|&&x| x).count() >= 3);
        for (i, &mark) in marks.iter().enumerate() {
            assert_eq!(mark, p.is_component_region(exact_plan::RegionsId(i as u32)));
        }
        let parent = p.layout_parents();
        for node in p.nodes.iter() {
            assert_eq!(
                parent(&node),
                exact_core_regions::template::layout_parent(p, &node)
            );
        }
    };
    check(&p);
    p.component_defs.push(def);
    for site in &mut p.component_uses {
        site.def = exact_plan::ComponentDefsId(1);
    }
    p.validate().unwrap();
    assert_eq!(p.layout_parents()(&root), None);
    check(&p);
}

#[test]
fn display_sources_follow_a_single_fill_but_refuse_ambiguous_callers() {
    let mut p = framed_calls();
    let fill = p.component_use_frames[0].slot_arm;
    let arm = p.component_uses[0].arm.unwrap();
    let source = |p: &Plan, arm| {
        display_scope::guard_payload::<true, false>(p, None, arm, 0, Opcode::LoadItem).cloned()
    };
    let expected = Some(p.region(p.arm(arm).region).clone());
    assert_eq!(source(&p, Some(arm)), expected);
    assert_eq!(source(&p, fill), expected);
    assert!(
        display_scope::guard_payload::<true, false>(&p, None, fill, 1, Opcode::LoadItem).is_none()
    );
    p.component_use_frames[1].slot_arm = fill;
    p.validate().unwrap();
    assert_eq!(source(&p, fill), None);
    assert_eq!(source(&p, Some(arm)), expected);
}

#[test]
fn component_frame_arity_uses_the_first_definition_frame() {
    let mut p = framed_calls();
    let empty = exact_plan::ComponentDefFramesRow {
        def: p.component_uses[0].def,
        slots: Default::default(),
        action_props: Default::default(),
    };
    let mut one = empty.clone();
    one.action_props.len = 1;
    p.component_def_frames = vec![empty, one];
    p.validate().unwrap();
    p.component_def_frames.reverse();
    assert!(matches!(
        p.validate(),
        Err(exact_plan::PlanError::BadReference {
            table: "component_use_frames",
            field: "action_args",
            ..
        })
    ));
}
