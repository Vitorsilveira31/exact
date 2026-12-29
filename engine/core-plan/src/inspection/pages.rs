//! The heights of a page whose sheet takes the size of its content.
use super::*;
use exact_plan::{BindingsId, NodesRow};
use vocab::StyleId;

/// The style that keeps such a page from its content's height: a `height` other than `auto` and
/// `fit-content`, or a `min-height` of at least the whole page.
pub(super) fn fixed_height(p: &Plan, n: &NodesRow) -> Option<BindingsId> {
    let last = |style| {
        n.bindings
            .iter()
            .filter(|&id| p.binding(id).is_style(style))
            .last()
    };
    let height = last(StyleId::Height)
        .filter(|&id| !matches!(p.binding(id).direct_text(p), Some("auto" | "fit-content")));
    let full_min = last(StyleId::MinHeight).filter(|&id| {
        p.binding(id)
            .direct_text(p)
            .and_then(|s| {
                ["%", "dvh", "svh", "lvh", "vh"]
                    .iter()
                    .find_map(|unit| s.strip_suffix(unit))
            })
            .and_then(exact_core::style_ir::literal::basis_points)
            .is_some_and(|n| n >= 10_000)
    });
    height.or(full_min)
}
