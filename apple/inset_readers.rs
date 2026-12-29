//! One selection for a fixed plan at build time and a reusable host at load time.
use exact_core_plan::{node_bindings, BindingKey, ComponentCache, Mounts};
use exact_kernel_style::style::sides::is_padding;
use exact_plan::bytecode::instructions_of;
use exact_schema::{NodeType, PropId, StyleId};
use std::collections::BTreeSet;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct InsetReaders {
    pub routed: bool,
    pub controller: bool,
    pub regions: bool,
    pub padding: bool,
    pub scroll_credit: bool,
    pub dynamic_padding: bool,
    pub reserved: bool,
    pub keyboard: bool,
    /// The document and the pages of its stack stay in the safe area, below the navigation bar.
    pub below_bar: bool,
}

pub(crate) fn grouped_section_top(value: &str) -> bool {
    matches!(
        value,
        "-exact-grouped-section-top-first"
            | "-exact-grouped-section-top"
            | "-exact-grouped-compact-list-top"
            | "-exact-grouped-compact-padding-top"
    )
}

pub fn inset_readers(plan: &exact_plan::Plan) -> InsetReaders {
    let geometry = exact_core_plan::geometry_insets(plan);
    let mut result = InsetReaders {
        reserved: geometry.reserved,
        controller: geometry.reserved || geometry.observations,
        regions: geometry.regions,
        keyboard: exact_core_plan::reads_resource(plan, "exactViewport", &["keyboardHeight"]),
        ..Default::default()
    };
    let mut transparent_scroll = false;
    for node in plan.nodes.iter() {
        let mut clear = false;
        let mut scroll = false;
        for b in node_bindings(plan, &node).filter(|b| b.kind == exact_plan::BindingKind::Prop) {
            result.routed |= b.is_prop(PropId::NavigationBack);
            result.controller |= exact_schema::safe_area::SCROLL_PROPERTIES
                .iter()
                .any(|&key| b.is_prop(key));
            result.scroll_credit |= b.is_prop(PropId::ScrollContentInset);
            if b.is_prop(PropId::NavigationBar) {
                clear = b.direct_text(plan).is_none_or(|s| s == "transparent");
            }
            scroll |= b.is_prop(PropId::NavigationScroll);
        }
        // A transparent bar clears only its own named scroller, even without CSS padding.
        transparent_scroll |= clear && scroll;
    }
    result.routed &= plan.router.is_some();
    result.scroll_credit |= result.routed && transparent_scroll;
    result.controller |= result.scroll_credit;
    style_reads(plan, |id, code, text| {
        let region = exact_kernel_style::style::env::reads_local_region(text)
            || text.contains(exact_kernel_style::style::env::CONTAINER_PREFIX);
        let local =
            region || reads_local_safe_area(text) || text.contains("--exact-keyboard-inset-bottom");
        result.regions |= region;
        result.controller |= local
            || result.routed && (grouped_section_top(text) || text == "-exact-grouped-card-inset");
        if local || reads_window_safe_area(text) {
            result.padding = true;
            if StyleId::from_bit(id.into()).is_some_and(is_padding) {
                result.scroll_credit = true;
                result.dynamic_padding |=
                    exact_core_plan::native_tables::literal_string(plan, code).is_none();
            }
        }
        result.regions && result.dynamic_padding
    });
    result.below_bar = result.routed
        && result.controller
        && !(result.regions || transparent_scroll)
        && stands_beside_pages(plan);
    result
}

/// Whether a box in the flow of the navigation root stands beside the pages. The bar belongs to
/// the page, so a root as large as the window would put the box behind it. A box that reads an
/// inset or holds the tabs, itself or in its content, makes its own room.
fn stands_beside_pages(plan: &exact_plan::Plan) -> bool {
    let mut cache = ComponentCache::default();
    let mounts = Mounts::new(plan, &mut cache);
    let mut free = BTreeSet::new();
    for (i, node) in plan.nodes.iter().enumerate() {
        let mut outside = node.node_type == NodeType::Head as u8;
        let mut within = false;
        for b in node_bindings(plan, &node) {
            let word = |words: &[&str]| b.direct_text(plan).is_none_or(|w| words.contains(&w));
            outside |= b.is_prop(PropId::Popover)
                || b.is_prop(PropId::SemanticTag) && word(&["dialog"])
                || b.is_style(StyleId::PositionType) && word(&["absolute", "fixed"])
                || b.is_style(StyleId::Display) && b.direct_text(plan) == Some("none");
            within |= b.is_prop(PropId::NavigationKey)
                || b.is_prop(PropId::AccessibilityRole) && word(&["tablist"])
                || b.kind == exact_plan::BindingKind::Style
                    && binding_reads(plan, &b, &mut |_, _, text| {
                        reads_local_safe_area(text) || reads_window_safe_area(text)
                    });
        }
        if outside || within {
            free.insert(exact_plan::NodesId(i as u32));
        }
        if within {
            free.extend(mounts.ancestors(&node));
        }
    }
    let has = |id, prop| node_bindings(plan, &plan.node(id)).any(|b| b.is_prop(prop));
    let (mut boxes, mut pages) = (BTreeSet::new(), BTreeSet::new());
    mounts.visit_child_sites(|id, parent, _| {
        if has(parent, PropId::NavigationBack) {
            if has(id, PropId::NavigationKey) {
                pages.insert(parent);
            } else if !free.contains(&id) {
                boxes.insert(parent);
            }
        }
    });
    !boxes.is_disjoint(&pages)
}

pub(crate) fn reads_local_safe_area(text: &str) -> bool {
    text.contains(exact_kernel_style::style::env::LOCAL_PREFIX)
}

pub(crate) fn reads_window_safe_area(text: &str) -> bool {
    text.split("env(").skip(1).any(|body| {
        let name = body.trim_start();
        name.starts_with("safe-area-inset-")
            || exact_kernel_style::style::env::Region::ALL
                .iter()
                .any(|region| name.starts_with(region.prefix()))
    })
}

pub(crate) fn style_reads(
    plan: &exact_plan::Plan,
    mut reads: impl FnMut(u16, exact_plan::Code, &str) -> bool,
) -> bool {
    plan.bindings
        .iter()
        .filter(|b| b.kind == exact_plan::BindingKind::Style)
        .any(|b| binding_reads(plan, &b, &mut reads))
}

fn binding_reads(
    plan: &exact_plan::Plan,
    b: &exact_plan::BindingsRow,
    reads: &mut impl FnMut(u16, exact_plan::Code, &str) -> bool,
) -> bool {
    use exact_plan::{Operand, StrId};
    instructions_of(plan.code_at(b.expr)).flatten().any(|i| {
        i.op.operands().iter().zip(i.args).any(|(kind, arg)| {
            matches!(kind, Operand::Str) && reads(b.id, b.expr, plan.str(StrId(arg as u32)))
        })
    })
}
