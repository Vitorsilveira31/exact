//! What a plan needs and its product does not link.
use super::*;
use exact_core::layout_seam::LayoutRefusalKey::{UnlinkedFlex, UnlinkedGrid};

/// A flex or grid container whose solver is left out.
#[inline]
pub(super) fn solvers<const SELECT: u32>(
    p: &Plan,
    links: Links,
    host: AdmissionHost,
    a: &mut Admission,
) {
    let styled = SELECT & STYLE_MASK != 0;
    if let Some(product) = links.product.filter(|g| !g.flex || !g.grid) {
        let (flex, grid) = if !styled {
            (false, !product.grid && computed::has_table(p))
        } else if SELECT & links.property_mask & LISTS != 0 {
            computed::solvers::<SELECT>(p)
        } else {
            computed::declared_solvers::<SELECT>(p)
        };
        let flex = flex || (styled && !product.flex && links.sheet_headers(p, host).is_some());
        a.count_str(UnlinkedFlex.key(), usize::from(flex && !product.flex), true);
        a.count_str(UnlinkedGrid.key(), usize::from(grid && !product.grid), true);
    }
}

/// A component's slot that a virtualized list fills.
#[inline]
pub(super) fn window_slots<const SELECT: u32>(
    p: &Plan,
    links: Links,
    a: &mut Admission,
    site: &mut impl FnMut(AdmissionSite, &str),
) {
    // Mount selects windows from SELECT even when a controls host masks them.
    if const { SELECT & WINDOWS != 0 && SELECT & COMPONENTS != 0 } && !p.component_slots.is_empty()
    {
        let mut filled = alloc::collections::BTreeSet::new();
        let windows = lists::window_arms(p, &links, &mut filled);
        for slot in &p.component_slots {
            if let Some(list) = slot
                .arm
                .and_then(|a| windows.get(a.0 as usize).copied().flatten())
                .filter(|_| filled.contains(&slot.def))
            {
                site(AdmissionSite::Node(list), "list.window-slot");
                a.count_str("list.window-slot", 1, false);
            }
        }
    }
}

/// A plan that keeps state or evaluates code, in a product without the evaluator or without one of
/// the bodies.
#[inline]
pub(super) fn evaluator<'a, const SELECT: u32>(
    p: &Plan,
    links: Links,
    code_counts: &exact_core::vm::KeyTable<usize>,
    code_at: impl Fn(exact_plan::Code) -> exact_plan::CodeSlice<'a>,
    a: &mut Admission,
) {
    if (SELECT & STATEFUL == 0 || links.product.is_some())
        && needs_session(p, &a.used, links.opcodes)
    {
        if SELECT & STATEFUL == 0 {
            a.count_str("evaluator.unlinked", 1, false);
        } else if let Some(admits) = links.body.admits.filter(|_| a.missing.is_empty()) {
            for (offset, len, count) in code_counts.iter_pairs() {
                if len != 0 && !admits(&code_at(exact_plan::Code { offset, len })) {
                    a.count_str("evaluator.body-unlinked", count, false);
                }
            }
        }
    }
}
