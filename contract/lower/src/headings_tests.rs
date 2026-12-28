use exact_kernel_style::StyleId;
use exact_plan::{BindingKind, Opcode};

fn font_weight_literals(source: &str) -> Vec<Option<String>> {
    let parsed = contract_syntax::parse(source).unwrap();
    let checked = contract_types::check(&parsed, crate::tags::style).unwrap();
    let analysis = contract_analyze::check(&checked).unwrap();
    let plan = crate::lower(&checked, &analysis, None).unwrap();
    plan.nodes
        .iter()
        .flat_map(|n| n.bindings.iter())
        .map(|id| plan.binding(id))
        .filter(|b| b.kind == BindingKind::Style && b.id == StyleId::FontWeight as u16)
        .map(|b| {
            let mut reader = exact_plan::bytes::Reader::new(plan.code(b.expr));
            let first = Opcode::from_wire(reader.u8().ok()?)?;
            match first {
                Opcode::Str => {
                    let id = reader.u32().ok()?;
                    (Opcode::from_wire(reader.u8().ok()?) == Some(Opcode::Return)
                        && reader.is_empty())
                    .then(|| plan.str(exact_plan::StrId(id)).to_owned())
                }
                _ => None,
            }
        })
        .collect()
}

#[test]
fn fixed_and_all_present_font_shorthands_omit_implied_heading_weight() {
    let fixed = "component App:\n  view:\n    h2 \"Subtitle\" font=\"-exact-headline\"\n";
    assert!(font_weight_literals(fixed).is_empty());

    let conditional = "component App:\n  state compact = false\n  view:\n    h2 \"Subtitle\" font=(compact ? \"-exact-subheadline\" : \"-exact-headline\")\n";
    assert!(font_weight_literals(conditional).is_empty());

    let optional = "style Custom:\n  font=\"-exact-headline\"\nstyle Plain:\n  color=\"#000000\"\ncomponent App:\n  state custom = false\n  view:\n    h2 \"Mixed\" class=(custom ? Custom : Plain)\n";
    assert_eq!(font_weight_literals(optional), vec![None]);

    let plain = "component App:\n  view:\n    h2 \"Fallback\"\n";
    assert_eq!(
        font_weight_literals(plain),
        vec![Some("-exact-heading-title-weight".to_owned())]
    );
}
