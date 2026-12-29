//! The visits that are not on screen (LLP 1212.000 D2).

use crate::project::{
    active_split_layout, ProjectedVisit, SplitPanes, StackPresentation, ViewportGeometry,
};
use crate::{Router, Table};
use alloc::collections::BTreeSet;
use alloc::vec::Vec;

/// The visits of `projected` that another page covers, whose pane is hidden or whose tab is not
/// selected, in stack order. A sheet leaves the page below it on screen. `outlet` is where the
/// split starts and its width.
pub fn covered_visits(
    table: &Table,
    router: &Router,
    projected: &[ProjectedVisit],
    splits: SplitPanes<'_>,
    geom: ViewportGeometry,
    (x, width): (u32, u32),
) -> Vec<u64> {
    let layout = active_split_layout(router, projected, splits, geom, x, width, false, false);
    let hidden = |visit: &ProjectedVisit| {
        visit.modal_group.is_none()
            && layout
                .columns
                .iter()
                .any(|c| c.column == visit.column && !c.visible)
    };
    let tabbed = table.routes.iter().any(|r| r.tab && r.name == router.tab);
    let mut covered = Vec::new();
    let mut pushed = BTreeSet::new();
    let mut fullscreen = false;
    let mut end = projected.len();
    for tab in router.tabs.iter().rev() {
        let start = end.saturating_sub(tab.stack.len());
        let stack = &projected[start..end];
        end = start;
        if tabbed && tab.name != router.tab {
            covered.extend(stack.iter().rev().map(|visit| visit.visit_id));
            continue;
        }
        for visit in stack.iter().rev() {
            let place = (visit.column, visit.modal_group);
            if fullscreen || hidden(visit) || pushed.contains(&place) {
                covered.push(visit.visit_id);
            }
            match visit.presentation {
                StackPresentation::FullScreen => fullscreen = true,
                StackPresentation::Push => {
                    pushed.insert(place);
                }
                _ => {}
            }
        }
    }
    covered.reverse();
    covered
}
