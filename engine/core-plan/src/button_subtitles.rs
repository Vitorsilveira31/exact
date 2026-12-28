//! Which native buttons stack two texts (LLP 1069.011.001).
use crate::sites::{any_button_child, button, enclosing_row, written_style, BindingKey};
use crate::vocab::{NodeType, StyleId};
use exact_plan::Plan;

/// Whether a native button can show a second text under the first, as its subtitle. A text
/// from a component counts twice: the button can use that component again.
pub fn button_subtitles(p: &Plan) -> bool {
    let stacks =
        |b: &_| written_style(b) == Some(StyleId::FlexDirection) && b.direct_text(p) != Some("row");
    let columns: alloc::vec::Vec<_> = p
        .nodes
        .iter()
        .map(|n| button(p, &n) && crate::node_bindings(p, &n).any(|b| stacks(&b)))
        .collect();
    if !columns.contains(&true) {
        return false;
    }
    let mut texts = alloc::vec![0u8; p.nodes.len()];
    let mut cache = Default::default();
    any_button_child(&crate::Mounts::new(p, &mut cache), |owner, child, _| {
        if columns[owner] && child.node_type == NodeType::Text as u8 {
            texts[owner] += 1 + u8::from(enclosing_row(p, child).is_none());
        }
        texts[owner] > 1
    })
}
