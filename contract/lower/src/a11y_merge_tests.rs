use super::*;

#[test]
fn display_expression_wraps_the_merged_label_in_a_visibility_ternary() {
    let src = "component App:\n  state shown = false\n  view:\n    column a11y-merge=true:\n      text \"Question\"\n      text \"Answer\" display=(shown ? \"flex\" : \"none\")\n";
    let mut file = contract_syntax::parse(src).unwrap();
    lower_a11y_merge(&mut file.components[0].view).unwrap();
    let label = Node::walk(&file.components[0].view)
        .find_map(|n| match n {
            Node::Element { attrs, .. } => attrs
                .iter()
                .find(|a| a.name == "aria-label")
                .map(|a| &a.value),
            _ => None,
        })
        .expect("synthesized aria-label");
    let printed = format!("{label:?}");
    assert!(
        printed.contains("Ternary") && printed.contains("shown"),
        "expected a conditional label keyed on `shown`, got {printed}"
    );
}
