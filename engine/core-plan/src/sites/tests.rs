use super::*;

#[test]
fn open_styles_search_the_strings_once() {
    let plan = contract::compile(
        r#"component App:
  state space = 1
  view:
    text "Probe" padding=(space+1)
"#,
    )
    .unwrap();
    let visits = core::cell::Cell::new(0);
    let test = word_test(&plan, |word| {
        visits.set(visits.get() + usize::from(word == "Probe"));
        false
    });
    let styles = plan
        .bindings
        .iter()
        .filter(|b| b.kind == BindingKind::Style);
    let open = styles.filter(|b| {
        assert!(!test(b));
        crate::binding_closed_values(&plan, b, |_| Some(())).is_none()
    });
    assert_eq!(open.count(), 4, "one for each side");
    assert_eq!(visits.get(), 1);
}

#[test]
fn a_literal_property_is_the_last_binding_of_its_own_node() {
    use exact_plan::{asm::Asm, builder::PlanBuilder};
    let mut b = PlanBuilder::new(0, 1);
    let [first, last] = ["first", "last"].map(|word| {
        let word = b.str(word);
        let mut code = Asm::new();
        code.str(word);
        b.code(code)
    });
    let mut computed = Asm::new();
    let word = b.str("computed");
    computed.str(word).str(word).simple(Opcode::Concat);
    let computed = b.code(computed);
    let role = |expr| BindingsRow {
        kind: BindingKind::Prop,
        id: PropId::AccessibilityRole as u16,
        expr,
        written: true,
    };
    let style = BindingsRow {
        kind: BindingKind::Style,
        ..role(last)
    };
    for bindings in [
        &[role(first), role(last), style][..],
        &[style],
        &[role(first), role(computed)],
        &[],
        &[role(first)],
    ] {
        b.node(0, None, None, 0, bindings, &[], None);
    }
    let plan = b.plan();
    let roles: Vec<_> = plan
        .nodes
        .iter()
        .map(|node| literal_text(plan, &node, PropId::AccessibilityRole))
        .collect();
    assert_eq!(roles, [Some("last"), None, None, None, Some("first")]);
}
