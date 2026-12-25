//! Plans decoded from static bytes: what they lend and what they refuse.

use super::*;

/// A plan linked into the program decodes to the same plan, its pools and
/// its lent tables left in the program's bytes until a row is edited.
#[test]
fn a_static_plan_lends_pools_and_rows_until_mutated() {
    let mut plan = sample();
    let mut binding = plan.binding(exact_plan::BindingsId(0));
    binding.id = 0x1234;
    binding.kind = BindingKind::Style;
    binding.written = false;
    plan.bindings.to_mut().push(binding);
    plan.nodes.to_mut()[1].bindings.len = 2;
    plan.nodes.to_mut()[1].order = 0x1234_5678;
    plan.nodes.to_mut()[1].node_type = 0xab;
    plan.validate().unwrap();
    let bytes: &'static [u8] = plan.encode().leak();
    let decoded = Plan::decode_static(bytes).unwrap();
    let owned = Plan::decode(bytes).unwrap();
    assert_eq!(decoded, plan);
    assert_eq!(decoded, owned);
    assert_eq!(decoded.encode(), bytes);
    assert_eq!(decoded.structure(), owned.structure());
    assert!(decoded.bindings.is_lent());
    assert!(decoded.nodes.is_lent());
    assert!(!owned.bindings.is_lent());
    assert!(!owned.nodes.is_lent());
    assert!(!plan.bindings.is_lent());
    assert!(!plan.nodes.is_lent());
    assert!(!decoded.data.is_empty());
    assert!(matches!(decoded.data, std::borrow::Cow::Borrowed(_)));
    assert!(bytes.as_ptr_range().contains(&decoded.data.as_ptr()));
    assert!(matches!(owned.data, std::borrow::Cow::Owned(_)));
    assert_eq!(decoded.code_owned_bytes(), 0);
    assert!(bytes.as_ptr_range().contains(&decoded.code.as_ptr()));
    assert!(!decoded.bindings.is_empty());
    assert!(!decoded.nodes.is_empty());
    assert_eq!(decoded.bindings.iter().len(), owned.bindings.len());
    assert_eq!(decoded.nodes.iter().len(), owned.nodes.len());
    for (i, row) in owned.bindings.iter().enumerate() {
        assert_eq!(decoded.binding(exact_plan::BindingsId(i as u32)), row);
    }
    for (i, row) in owned.nodes.iter().enumerate() {
        assert_eq!(decoded.node(exact_plan::NodesId(i as u32)), row);
    }
    for i in [decoded.bindings.len(), usize::MAX] {
        assert_eq!(decoded.bindings.get(i), None);
    }
    for i in [decoded.nodes.len(), usize::MAX] {
        assert_eq!(decoded.nodes.get(i), None);
    }
    let mut edited = decoded.clone();
    assert!(edited.bindings.is_lent());
    assert!(edited.nodes.is_lent());
    edited.bindings.to_mut()[0].written = false;
    assert!(!edited.bindings.is_lent());
    assert!(edited.nodes.is_lent());
    edited.nodes.to_mut()[0].order = 7;
    assert!(!edited.nodes.is_lent());
    assert!(decoded.binding(exact_plan::BindingsId(0)).written);
    assert_eq!(decoded.node(exact_plan::NodesId(0)).order, 0);
    assert_ne!(edited, decoded);
    edited.validate().unwrap();
    assert_eq!(Plan::decode(&edited.encode()).unwrap(), edited);
    let pointer = edited.bindings.to_mut().as_ptr();
    assert_eq!(edited.bindings.to_mut().as_ptr(), pointer);
    let mut builder = PlanBuilder::from_plan(decoded.clone());
    builder.node(
        0,
        None,
        None,
        9,
        &[decoded.binding(exact_plan::BindingsId(0))],
        &[],
        None,
    );
    let built = builder.finish().unwrap();
    assert!(!built.bindings.is_lent());
    assert!(!built.nodes.is_lent());
    assert_eq!(built.nodes.len(), decoded.nodes.len() + 1);
    assert_eq!(built.bindings.len(), decoded.bindings.len() + 1);

    let empty = PlanBuilder::new(0, 0).finish().unwrap().encode().leak();
    let empty = Plan::decode_static(empty).unwrap();
    assert!(empty.bindings.is_lent() && empty.bindings.is_empty());
    assert!(empty.nodes.is_lent() && empty.nodes.is_empty());
    assert_eq!(empty.bindings.get(0), None);
    assert_eq!(empty.nodes.iter().next(), None);
}

#[test]
fn static_decode_refuses_truncation_corrupt_rows_and_bad_references() {
    let plan = sample();
    let bytes: &'static [u8] = plan.encode().leak();
    for end in 0..bytes.len() {
        let owned = Plan::decode(&bytes[..end]).unwrap_err();
        assert_eq!(
            Plan::decode_static(&bytes[..end]).unwrap_err(),
            owned,
            "end {end}"
        );
    }
    let mut other = plan.clone();
    other.bindings.to_mut()[0].kind = BindingKind::Style;
    other.bindings.to_mut()[0].written = false;
    other.nodes.to_mut()[0].parent = Some(exact_plan::NodesId(1));
    other.nodes.to_mut()[0].bindings.len = 1;
    let other = other.encode();
    for at in (0..bytes.len()).filter(|&i| bytes[i] != other[i]) {
        let mut bad = bytes.to_vec();
        bad[at] = 0xfe;
        let owned = Plan::decode(&bad).unwrap_err();
        assert_eq!(
            Plan::decode_static(bad.leak()).unwrap_err(),
            owned,
            "byte {at}"
        );
    }
    let mut cycle = plan;
    cycle.nodes.to_mut()[0].parent = Some(exact_plan::NodesId(1));
    assert!(matches!(
        Plan::decode_static(cycle.encode().leak()),
        Err(PlanError::SiteTooDeep { .. })
    ));
}
