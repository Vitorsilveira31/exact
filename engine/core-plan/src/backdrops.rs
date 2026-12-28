//! What a dialog's `::backdrop` block asks for. The compiler keeps its literals under reserved keys
//! of the dialog's dataset.
use exact_core_eval::native_props::string_property;
use exact_plan::Plan;
#[cfg(not(exact_core_no_std))]
use {
    crate::{node_bindings, vocab::PropId, BindingKey},
    exact_plan::{NodesRow, Opcode, StrId},
};

const COLOR: &str = "exact-backdrop-color";
const FILTER: &str = "exact-backdrop-filter";

/// A dialog's backdrop without any other dataset entries.
#[cfg(not(exact_core_no_std))]
pub fn only_block(plan: &Plan, node: &NodesRow) -> bool {
    crate::sites::dialog_block(plan, node)
        && crate::page_motion::only_keys(plan, node, [COLOR, FILTER])
}

/// The layer between an open dialog and the page behind it.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Backdrop {
    /// The light and the dark RGBA value, or `None` for the dimming of the host.
    pub color: Option<[u32; 2]>,
    /// The radius of the blur under the colour, in CSS pixels.
    pub blur: f32,
}

/// Whether a dialog of this plan has a `::backdrop` block.
#[cfg(not(exact_core_no_std))]
pub fn has_backdrops(plan: &Plan) -> bool {
    plan.nodes.iter().any(|node| has_backdrop(plan, &node))
}

#[cfg(not(exact_core_no_std))]
fn has_backdrop(plan: &Plan, node: &NodesRow) -> bool {
    crate::sites::dialog_block(plan, node)
        && [COLOR, FILTER]
            .iter()
            .any(|key| crate::presentation::may_have_dataset_key(plan, node, key))
}

/// The colour in a dialog's `::backdrop` block as written, inside `None` for a dialog without one.
#[cfg(not(exact_core_no_std))]
pub fn declared(plan: &Plan, node: &NodesRow) -> Option<Option<String>> {
    use exact_plan::bytecode::instructions_of;
    if !has_backdrop(plan, node) {
        return None;
    }
    let dataset = node_bindings(plan, node).find(|b| b.is_prop(PropId::Dataset))?;
    if let Some(json) = crate::native_tables::literal_string(plan, dataset.expr) {
        return Some(string_property(json, COLOR));
    }
    // The value is a literal of this code, and other keys can hold the same text.
    let mut texts = instructions_of(plan.code_at(dataset.expr))
        .flatten()
        .filter(|op| op.op == Opcode::Str)
        .map(|op| plan.str(StrId(op.args[0] as u32)));
    let color = texts.find(|text| crate::presentation::is_dataset_value(plan, node, COLOR, text));
    Some(color.map(str::to_owned))
}

/// The colour as a host reads it: an sRGB colour, a `light-dark()` pair of them, or a token for one.
pub fn backdrop_color(plan: &Plan, text: &str) -> Option<[u32; 2]> {
    let css = if crate::theme::entry(plan, text).is_some() {
        crate::theme_colour_with(plan, text, |_| true)?
    } else {
        text
    };
    crate::colour_text(css)
}

/// The backdrop in a dialog's dataset.
pub fn backdrop(plan: &Plan, dataset: &str) -> Option<Backdrop> {
    let color = string_property(dataset, COLOR);
    let filter = string_property(dataset, FILTER);
    if color.is_none() && filter.is_none() {
        return None;
    }
    let radius = filter.as_deref().and_then(|filter| {
        let radius = filter.strip_prefix("blur(")?.strip_suffix("px)")?;
        exact_num::parse_f64(radius).ok()
    });
    Some(Backdrop {
        color: color.and_then(|text| backdrop_color(plan, &text)),
        blur: radius.unwrap_or(0.) as f32,
    })
}
