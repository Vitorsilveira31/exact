//! Shared build-time Tier-2 inline text promotion predicate (`LLP 1186.003` D1, `LLP 1236.000` D1/D4).
//!
//! Single source of truth consumed by Apple (`apple/tool`), Android (`exact-core-link --has-tier2`),
//! and Tier-2 product link emitters (`P11`, `P18`).
use crate::sites::{styles, BindingKey};
use alloc::collections::BTreeSet;
use alloc::{format, string::String, vec::Vec};
use exact_plan::{bytecode::instructions_of, BindingKind, Code, NodesRow, Operand, Plan, StrId};
use exact_schema::StyleId as S;

/// One authored plan site that promotes a build from Tier 1 (`0 B` `exact-text`)
/// to Tier 2 (`exact-text` + platform shaper + glyph-line renderer; `LLP 1186.003` D1).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Tier2Promotion {
    pub node: u32,
    pub property: &'static str,
    pub reason: &'static str,
}

fn is_inline_box_edge_style(id: u16) -> bool {
    crate::support::binding(BindingKind::Style, id)
        .and_then(|rule| rule.style())
        .is_some_and(|p| {
            p.padding_side().is_some()
                || p.margin_side().is_some()
                || p.border_width_side().is_some()
        })
}

fn pushes_str(plan: &Plan, code: Code, target: &str) -> bool {
    instructions_of(plan.code_at(code)).flatten().any(|ins| {
        ins.op
            .operands()
            .iter()
            .zip(ins.args)
            .any(|(op, arg)| matches!(op, Operand::Str) && plan.str(StrId(arg as u32)) == target)
    })
}

/// A dynamic wrap style can still select `balance` at runtime.
pub fn tier1_text_wrap(value: &str) -> bool {
    matches!(value, "auto" | "pretty")
}

/// Admission needs only the promoted sites. The build also reports why.
pub(super) fn promotions<'p>(
    p: &'p Plan,
    node: &NodesRow,
) -> impl Iterator<Item = (S, &'static str)> + 'p {
    use S::*;
    let input = node.node_type == exact_schema::NodeType::TextInput as u8;
    let inline = styles(p, node).any(|(id, b)| id == Display && pushes_str(p, b.expr, "inline"));
    styles(p, node).filter_map(move |(id, b)| {
        let reason = match id {
            OverflowWrap if !input && b.direct_text(p) == Some("anywhere") => {
                "CSS overflow-wrap: anywhere (min-content and line breaks)"
            }
            TextWrapStyle if !b.direct_text(p).is_some_and(tier1_text_wrap) => {
                "CSS text-wrap: balance"
            }
            WrapFlow => "CSS exclusions wrap-flow",
            ShapeOutside => "CSS shapes shape-outside",
            ShapeMargin => "CSS shapes shape-margin",
            TextAlign if pushes_str(p, b.expr, "justify") => "CSS text-align: justify",
            _ if inline && is_inline_box_edge_style(b.id) => "non-atomic inline box edges",
            _ => return None,
        };
        Some((id, reason))
    })
}

/// Build-time per-feature predicate (`P18`, `LLP 1186.003` D1) naming every authored
/// plan node and property that promotes a build from Tier 1 (`0 B` `exact-text`) to
/// Tier 2. Nodes in `skip_nodes` (such as vector/SVG subtrees) are excluded.
pub fn tier2_text_promotions(plan: &Plan, skip_nodes: &BTreeSet<u32>) -> Vec<Tier2Promotion> {
    let mut out = Vec::new();
    for (i, n) in plan.nodes.iter().enumerate() {
        let node = i as u32;
        if skip_nodes.contains(&node) {
            continue;
        }
        out.extend(promotions(plan, &n).map(|(id, reason)| Tier2Promotion {
            node,
            property: id.name(),
            reason,
        }));
    }
    out
}

/// Whether the authored plan promotes to Tier-2 inline text (`LLP 1186.003` D1).
pub fn needs_tier2_text(plan: &Plan) -> bool {
    plan.nodes
        .iter()
        .any(|n| promotions(plan, &n).next().is_some())
}

/// Styles additionally carried natively by the Tier-2 inline text stack.
pub fn tier2_carried_style(id: u32) -> bool {
    id == S::TextWrapStyle as u32
        || id == S::FontFamily as u32
        || id == S::OverflowWrap as u32
        || id == S::WrapFlow as u32
        || id == S::ShapeOutside as u32
        || id == S::ShapeMargin as u32
}

/// Formats a build diagnostic naming every plan node and property that promoted to Tier 2.
pub fn format_tier2_promotion_diagnostic(promotions: &[Tier2Promotion]) -> String {
    let sites: Vec<String> = promotions
        .iter()
        .map(|p| format!("{} on plan node {} ({})", p.property, p.node, p.reason))
        .collect();
    format!("Tier-2 inline text promoted by {}", sites.join(", "))
}
