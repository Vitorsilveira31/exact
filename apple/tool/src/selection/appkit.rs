//! Plan predicates for AppKit products, independent of host and archive configuration.
use super::{has_prop, node_props};
pub use exact_core_plan::inline_pills;
pub use exact_core_plan::native_tables::{
    node_has, plan_uses_menu_placement, plan_uses_window_links,
};
use exact_core_plan::BindingKey;
use exact_core_plan::{literal_value, presentation};
use exact_plan::{EventKind, NodesRow, Plan, Value};
use exact_schema::{NodeType, PropId, StyleId};

pub fn single_list_reorder(plan: &Plan) -> bool {
    super::native_property(plan, &[PropId::ReorderFor])
        && plan.nodes.iter().any(|node| {
            exact_core_plan::handles(plan, &node, exact_plan::EventKind::Reorderdrop)
                && crate::admit::last_prop(plan, &node, PropId::ReorderGroup)
                    .and_then(|b| b.direct_text(plan))
                    .is_none_or(str::is_empty)
        })
}

/// Whether text can be a link, by its address or by its role and press, or a paragraph has to find
/// the press on one of its elements.
pub fn links(plan: &Plan) -> bool {
    plan.nodes.iter().any(|node| is_link(plan, &node))
        || exact_core_link::plan_uses_inline_controls(plan)
        || hovered_runs(plan)
        || exact_core_plan::symbol_runs(plan)
}

/// Whether an element inside a paragraph hears the pointer.
pub fn hovered_runs(plan: &Plan) -> bool {
    exact_core_plan::any_run(plan, |node| {
        exact_core_plan::handles(plan, node, EventKind::Hover)
    })
}

pub fn titled_links(plan: &Plan) -> bool {
    (plan.nodes.iter()).any(|node| is_link(plan, &node) && has_prop(plan, &node, PropId::Title))
}

fn is_link(plan: &Plan, node: &NodesRow) -> bool {
    has_prop(plan, node, PropId::Href)
        || node.node_type == NodeType::Text as u8
            && exact_core_plan::handles(plan, node, EventKind::Press)
            && crate::admit::last_prop(plan, node, PropId::AccessibilityRole)
                .is_some_and(|role| super::names_role(plan, role.expr, &["link"]))
}

pub fn plan_uses_form_controls(plan: &Plan) -> bool {
    exact_core_plan::needs_color_well(plan)
        || plan.nodes.iter().any(|n| {
            n.node_type == NodeType::Control as u8
                && !matches!(
                    crate::admit::last_prop(plan, &n, PropId::Type)
                        .and_then(|b| super::literal_string(plan, b.expr)),
                    Some("button" | "progress")
                )
        })
}

pub fn motion(plan: &Plan) -> (bool, bool, bool) {
    let uses_timing = |id: StyleId| {
        plan.bindings.iter().any(|b| {
            b.is_style(id)
                && !literal_value(plan, &b)
                    .is_some_and(|v| v.as_str().is_some_and(|s| s.trim() == "none"))
        })
    };
    let layout =
        uses_timing(StyleId::LayoutTransition) || presentation::uses_height_transition(plan);
    let transitions = layout || uses_timing(StyleId::Transition);
    let transform = transitions
        || exact_core_link::plan_uses_translate(plan)
        || plan.bindings.iter().any(|b| {
            presentation::planar_rotation(plan, &b).map_or_else(
                || presentation::rotates(&b) && literal_value(plan, &b).is_none(),
                |angle| angle % 360. != 0.,
            ) || (b.is_style(StyleId::Scale)
                && !matches!(literal_value(plan, &b), Some(Value::Number(n)) if n as f32 == 1.0))
        });
    (layout, transitions, transform)
}

// An empty set requests the full range for computed weights. For literals
// include body and heading defaults, and bound the amount of work at launch.
pub fn worker_font_weights(plan: &Plan) -> Vec<u32> {
    let mut weights = std::collections::BTreeSet::from([400, 700]);
    // Levels 4 to 6 take 600 from the headline style, which binds no weight.
    weights.extend(exact_core_link::plan_uses_family_headings(plan).then_some(600));
    for b in plan
        .bindings
        .iter()
        .filter(|b| b.is_style(StyleId::FontWeight))
    {
        let_or_return!(Some(choices) = exact_core_plan::literal_numbers(plan, &b) => Vec::new());
        weights.extend(choices.into_iter().map(|n| (n as u32).clamp(100, 900)));
        return_if!(weights.len() > 9 => Vec::new());
    }
    weights.into_iter().collect()
}

pub fn uses_shared_editor(plan: &Plan) -> bool {
    super::fields::inputs(plan).any(|node| {
        !node_props(plan, &node).any(|b| {
            let literal = || super::literal_string(plan, b.expr);
            match PropId::from_wire(b.id) {
                Some(PropId::SemanticTag) => literal() == Some("textarea"),
                Some(PropId::Type) => literal() == Some("password"),
                Some(PropId::Multiple) => true,
                _ => false,
            }
        })
    })
}
