//! Pre-flush adaptive split column and modal sheet container layout constraints, plus
//! native `empty=` placeholder activation (`LLP 1212.003` D1, `P1`).
//!
//! Runs inside the same `core.turn(...)` as boot, navigation settlement, viewport resize,
//! foldable hinge updates, or modal sheet container size updates—strictly *before*
//! `layout.flush()`—so split columns, modal sheet routes, and active `empty=` placeholders
//! lay out at exact container bounds with zero second layout turn. Returns immediately in
//! O(1) with no splits, presentation requests, modal bounds or mounted owners, unless a
//! page covers another: the page below leaves the flow of its outlet here too.
use super::State;
use exact_core::SmallSort;

use alloc::boxed::Box;
use alloc::collections::BTreeMap;
use alloc::vec::Vec;
use core::cell::Cell;
use exact_core::style_ir::{Display, StyleOperand, StylePropId, StyleValue};
use exact_core::{CoreFault, SlotId, Turn};
use exact_core_eval::routes::{
    active_split_layout, project_stacks_with_presentation_requests, ColumnRect, PaneRequest,
    ProjectedVisit, Router, SplitPanes, StackPresentation, ViewportGeometry, WidthClass, PANES,
};
use exact_plan::{Plan, SlotsId, Value};

use exact_core::layout_seam::Constraints;
pub use exact_core::layout_seam::OwnerBlock;

#[derive(Clone, Copy)]
struct PaneBounds {
    left: i32,
    width: i32,
    height: Option<i32>,
    /// A sheet whose window ends at the bars.
    clear: bool,
}

fn detents(plan: &Plan, route_one_based: u32) -> impl Iterator<Item = &str> {
    let route = route_one_based.checked_sub(1);
    let route = route.and_then(|at| plan.routes.get(at as usize));
    route.into_iter().flat_map(|route| plan.sheet_stops(route))
}

fn page_fits(plan: &Plan, declaration: Option<u32>) -> bool {
    declaration
        .and_then(|id| plan.nodes.get(id as usize))
        .is_some_and(|node| crate::native_tables::page_fits(plan, &node))
}

fn route_uses_fit_content_detent(plan: &Plan, route_one_based: u32) -> bool {
    detents(plan, route_one_based).any(|stop| stop == "fit-content")
}

/// Android draws a modal route without heights in the main window, over the pages below.
fn opens_sheet(plan: &Plan, route: u32) -> bool {
    !cfg!(exact_android_canvas) || detents(plan, route).next().is_some()
}

#[derive(Clone, Default)]
pub(super) struct SavedPane {
    props: [Option<StyleOperand>; 9],
    covered: bool,
    bounds: Option<PaneBounds>,
    compact_width: Option<i32>,
    owner: Option<OwnerBlock>,
    chain: Option<super::NativeSnapshot>,
    clearance: [i32; 4],
    intrinsic_height: bool,
    policy: OwnerPolicy,
}

#[derive(Clone, Copy, Default, PartialEq)]
struct OwnerPolicy {
    dialog: bool,
    resize_content: bool,
    // Only a visible bar with a bound scroll view can release the top.
    scroll_bar: Option<bool>,
    ignored: u8,
    // The app places the end of the page in the box around it. The controller can reach
    // further, under a tab bar that the app draws below the outlet.
    boxed: bool,
    page: bool,
}

impl OwnerPolicy {
    fn reserved(self, cover: bool) -> u8 {
        let container = if cover { 0 } else { 15 };
        let top = u8::from(self.scroll_bar == Some(true));
        let keyboard = if self.resize_content { 16 } else { 0 };
        ((container & !top) | keyboard) & !self.ignored
    }
}

impl SavedPane {
    fn set_owner(&mut self, mut owner: Option<OwnerBlock>, policy: OwnerPolicy) -> bool {
        self.policy = policy;
        if let Some(block) = &mut owner {
            block.reserved = policy.reserved(block.cover);
        }
        if self.owner == owner {
            return false;
        }
        self.owner = owner;
        if owner.is_none() {
            self.chain = None;
        }
        if let Some(block) = owner {
            self.clearance = block.clearance();
        }
        true
    }

    fn changed_policy(&self, turn: &Turn<'_>, slot: SlotId) -> Option<OwnerPolicy> {
        self.owner?;
        let mut next = self.policy;
        if next.scroll_bar.is_some() {
            next.scroll_bar = turn.staged_transparent_bar(slot).or(next.scroll_bar);
        }
        if let Some(StyleOperand::Value(StyleValue::Keyword(bits))) =
            turn.inline_style_value(slot, StylePropId::SAFE_AREA)
        {
            next.ignored = bits as u8;
        }
        (next != self.policy).then_some(next)
    }

    /// The mounted controller, or a sheet that no bar reaches.
    fn holder(&self) -> Option<OwnerBlock> {
        let clear = || {
            let sheet = self.bounds.filter(|b| b.clear)?;
            Some(OwnerBlock {
                size: Constraints {
                    width: sheet.width,
                    height: sheet.height.unwrap_or_default(),
                },
                ..Default::default()
            })
        };
        self.owner.or_else(clear)
    }

    /// A mounted controller supersedes the route projection until it withdraws its report.
    fn allocation(&self) -> Option<(i32, i32, i32, Option<i32>)> {
        if let Some(owner) = self.owner {
            let [top, right, bottom, left] = self.clearance;
            Some((
                left,
                top,
                owner.size.width - left - right,
                (!self.intrinsic_height).then_some(owner.size.height - top - bottom),
            ))
        } else {
            self.bounds.map(|b| {
                (
                    b.left,
                    0,
                    b.width,
                    b.height.filter(|_| !self.intrinsic_height),
                )
            })
        }
    }

    fn container(&self) -> Option<(i32, Option<i32>)> {
        self.allocation()
            .map(|(_, _, w, h)| (w, h))
            .or_else(|| self.compact_width.map(|w| (w, None)))
    }

    fn overrides(&self) -> [Option<StyleValue>; 9] {
        // A dialog already has a separate solver viewport. Keep its authored size.
        if self.policy.dialog {
            return [None; 9];
        }
        use StyleValue::{Auto, Keyword, Length};
        let Some((x, y, width, height)) = self.allocation() else {
            return [None; 9];
        };
        [
            Some(Keyword(2)),
            Some(Length(y)),
            Some(Length(x)),
            Some(Auto),
            // The explicit height and top already constrain a mounted sheet. Leave
            // its authored bottom live so a reactive change to auto is observable.
            (self.intrinsic_height
                || height.is_some() && !self.owner.is_some_and(|b| b.minimum_margins.is_some()))
            .then_some(Auto),
            Some(Keyword(1)),
            Some(Length(width)),
            height.map(|h| self.page_height(h)),
            height.filter(|_| self.policy.boxed).map(Length),
        ]
    }

    fn page_height(&self, available: i32) -> StyleValue {
        use StyleValue::{Auto, Length};
        if let (true, Some(StyleOperand::Value(own))) = (self.policy.page, self.props[7]) {
            match own.length(available) {
                // A filling page still ends at its outlet, above a sibling tab bar.
                Ok(Some(size)) if self.policy.boxed && size >= available => return Auto,
                Ok(Some(size)) => return Length(size.max(0).min(available)),
                // Font and environment lengths need the live layout context.
                Err(_) => return own,
                Ok(None) => {}
            }
        }
        if self.policy.boxed {
            Auto
        } else {
            Length(available)
        }
    }

    fn apply(
        &mut self,
        turn: &mut Turn<'_>,
        slot: SlotId,
        previous: [Option<StyleValue>; 9],
    ) -> Result<(), CoreFault> {
        let mut next = self.overrides();
        for (i, prop) in PANE_PROPS.into_iter().enumerate() {
            if previous[i].is_none() && next[i].is_none() {
                continue;
            }
            // Retain reactive writes made while the host controlled this property.
            let live = turn.inline_style_value(slot, prop);
            if previous[i].is_none() || live != previous[i].map(StyleOperand::Value) {
                self.props[i] = live;
                // A percentage on a page uses the content area left by the controller.
                if prop == StylePropId::HEIGHT && self.policy.page {
                    next[i] = self
                        .allocation()
                        .and_then(|a| a.3)
                        .map(|h| self.page_height(h));
                }
            }
            let value = next[i].map(StyleOperand::Value).or(self.props[i]);
            if live != value {
                turn.set_style_value(slot, prop, value)?;
            }
        }
        Ok(())
    }

    /// A covered page leaves the flow, unless its style or its container places it already.
    fn stand(&self, turn: &mut Turn<'_>, slot: SlotId) -> Result<(), CoreFault> {
        let own = turn.inline_style_value(slot, StylePropId::POSITION);
        let out = [2, 4].map(|at| Some(StyleOperand::Value(StyleValue::Keyword(at))));
        let placed = self.policy.dialog || self.allocation().is_some() || out.contains(&own);
        turn.set_aside(slot, self.covered && !placed)
    }

    fn overwritten(&self, turn: &Turn<'_>, slot: SlotId) -> bool {
        PANE_PROPS
            .into_iter()
            .zip(self.overrides())
            .any(|(prop, value)| {
                value.is_some()
                    && turn.inline_style_value(slot, prop) != value.map(StyleOperand::Value)
            })
    }
}

#[cfg(exact_confirm_leave)]
#[derive(Clone, Default)]
pub(super) struct Departure {
    pub(super) visits: Vec<u64>,
    pub(super) withheld: bool,
}

#[derive(Clone, Default)]
pub(super) struct Requests {
    #[cfg(exact_confirm_leave)]
    pub(super) departure: Option<Box<Departure>>,
    pub(super) panes: Option<PaneRequests>,
}

/// The presentation and the column width that each mounted page requests, by its visit.
#[derive(Clone, Default)]
pub(super) struct PaneRequests {
    by_visit: BTreeMap<u64, PaneRequest>,
    /// Whether `by_visit` has changed since the host's entries were projected from it.
    changed: Cell<bool>,
}

#[derive(Clone, Default)]
pub(super) struct PaneStyleState {
    pub(super) saved: BTreeMap<SlotId, SavedPane>,
    /// Allocated for page presentation, split width or departure requests.
    pub(super) requests: Option<Box<Requests>>,
    pub(super) modal_bounds: BTreeMap<u32, (i32, i32)>,
    /// Whether the router holds more than one visit, so that a page can cover another.
    deep: bool,
    /// The width for which that was judged: a page can be a sheet in a narrow window only.
    width: WidthClass,
    /// The pages that then stand in the flow. When one unmounts, the page below it is on top.
    tops: Vec<SlotId>,
    /// Where the outlet of a split was last laid out, and its width.
    #[cfg(exact_visit_visible)]
    outlet: Option<(u32, u32)>,
}

/// Whether a binding of `navigationSplit` can ask for the width of a column.
pub(super) fn asks_width(plan: &Plan) -> bool {
    use crate::sites::BindingKey;
    plan.bindings.iter().any(|b| {
        let value = || crate::native_tables::literal_string(plan, b.expr);
        b.is_prop(crate::vocab::PropId::NavigationSplit)
            && !matches!(value(), Some("none" | "placeholder"))
    })
}

impl PaneStyleState {
    /// The size a page is laid out in, where a native controller reports it, and whether another
    /// page covers this one.
    pub(super) fn pane(&self, id: SlotId) -> (Option<OwnerBlock>, bool) {
        let pane = self.saved.get(&id);
        (pane.and_then(|p| p.owner), pane.is_some_and(|p| p.covered))
    }

    /// Whether this turn mounts, unmounts or presents anew a page that covers another.
    fn stack_changed(&self, turn: &Turn<'_>, geom: Option<ViewportGeometry>) -> bool {
        self.deep
            && (turn.pane_mounted()
                || geom.is_some_and(|geom| geom.width_class() != self.width)
                || self.tops.iter().any(|&page| !turn.is_live(page)))
    }

    /// Whether no page has bounds from a column, a sheet or a requested presentation.
    fn plain(&self, plan: &Plan) -> bool {
        plan.route_splits.is_empty()
            && self.modal_bounds.is_empty()
            && self.requests.as_ref().is_none_or(|r| r.panes.is_none())
            && self.saved.values().all(|pane| pane.bounds.is_none())
    }

    // A route write can replace authored styles without changing the viewport.
    pub(super) fn any_saved_pane_overwritten(&self, turn: &Turn<'_>) -> bool {
        self.saved.iter().any(|(&slot, entry)| {
            turn.layout_parent(slot).is_none()
                || entry.overwritten(turn, slot)
                || entry.changed_policy(turn, slot).is_some()
        })
    }
}

/// The geometry with each pane that the person has hidden, as the plan's slots hold it.
fn hide_panes<'v>(
    plan: &Plan,
    mut geom: ViewportGeometry,
    value: impl Fn(SlotsId) -> Option<&'v Value>,
) -> ViewportGeometry {
    if PANES {
        let hidden = plan
            .pane_slots()
            .filter(|&(row, slot)| row < 32 && value(slot) == Some(&Value::Bool(true)));
        geom.hide_panes(hidden.fold(0, |rows, (row, _)| rows | 1 << row));
    }
    geom
}

impl State {
    pub(super) fn pane_requests(&self) -> Option<&PaneRequests> {
        self.split_saved_styles.requests.as_ref()?.panes.as_ref()
    }

    #[cfg(exact_visit_visible)]
    pub(super) fn outlet(&self) -> Option<(u32, u32)> {
        self.split_saved_styles.outlet
    }

    /// The declared splits, with the widths that mounted visits ask for.
    pub(super) fn split_panes<'a>(
        &'a self,
        routes: &'a exact_core_eval::routes::Routes,
    ) -> SplitPanes<'a> {
        SplitPanes {
            specs: routes.splits(),
            requests: self.pane_requests().map(|requests| &requests.by_visit),
        }
    }

    pub(super) fn hide_panes(
        &self,
        plan: &Plan,
        geom: ViewportGeometry,
        changes: &BTreeMap<usize, Value>,
    ) -> ViewportGeometry {
        hide_panes(plan, geom, |slot| {
            let at = slot.0 as usize;
            let settled = || self.graph.slots.get(at).map(|slot| &slot.value);
            changes.get(&at).or_else(settled)
        })
    }
}

impl<const DATA: bool, const SELECT: u32> super::Session<DATA, SELECT> {
    /// The geometry with each pane that the person has hidden.
    pub fn hide_panes(&self, geom: ViewportGeometry) -> ViewportGeometry {
        hide_panes(&self.plan, geom, |slot| self.slot(slot))
    }

    /// Write the person's choice for the pane of a split row that the app names, in one turn. The
    /// result is the slot that changed.
    pub fn hide_pane(
        &mut self,
        row: usize,
        hidden: bool,
        now: Option<f64>,
    ) -> Option<Result<SlotsId, super::ActionError>> {
        let (_, slot) = self.plan.pane_slots().find(|&(split, _)| split == row)?;
        let hidden = Value::Bool(hidden);
        if self.slot(slot) == Some(&hidden) {
            return None;
        }
        Some(self.write_slot(slot, hidden, now, false).map(|()| slot))
    }

    /// Dirty visits a proposed user move would remove.
    #[cfg(exact_confirm_leave)]
    pub fn departing_visits(&self) -> &[u64] {
        self.departure().map_or(&[], |d| &d.visits)
    }

    /// Only the turn that proposed the move skips publication.
    #[cfg(exact_confirm_leave)]
    pub fn move_withheld(&self) -> bool {
        self.departure().is_some_and(|d| d.withheld)
    }

    #[cfg(exact_confirm_leave)]
    fn departure(&self) -> Option<&Departure> {
        self.state
            .as_ref()?
            .split_saved_styles
            .requests
            .as_ref()?
            .departure
            .as_deref()
    }

    pub fn presentation_request(&self, visit: u64) -> Option<StackPresentation> {
        self.requests()?.by_visit.get(&visit)?.presentation
    }

    /// The declared splits, with the widths that mounted visits ask for.
    pub fn split_panes<'a>(
        &'a self,
        routes: &'a exact_core_eval::routes::Routes,
    ) -> SplitPanes<'a> {
        let specs = routes.splits();
        let bare = SplitPanes {
            specs,
            requests: None,
        };
        let state = self.state.as_ref();
        state.map_or(bare, |state| state.split_panes(routes))
    }

    /// Whether a turn has changed the presentation or the column width that a mounted page
    /// requests since the host last called `pane_requests_projected`.
    pub fn pane_requests_changed(&self) -> bool {
        self.requests()
            .is_some_and(|requests| requests.changed.get())
    }

    pub fn pane_requests_projected(&self) {
        if let Some(requests) = self.requests() {
            requests.changed.set(false);
        }
    }

    fn requests(&self) -> Option<&PaneRequests> {
        self.state.as_ref()?.pane_requests()
    }

    fn ignored_edges(&self, slot: SlotId) -> u8 {
        self.core
            .computed_style(slot)
            .map_or(0, |s| s.safe_area_policy().0 as u8)
    }

    /// A detached result controller may withdraw only an allocation it held.
    pub fn has_content_owner(&self, slot: SlotId) -> bool {
        self.state
            .as_ref()
            .and_then(|s| s.split_saved_styles.saved.get(&slot))
            .is_some_and(|pane| pane.owner.is_some())
    }

    /// A named scroll can mount or retire without a new controller measurement.
    /// Stage the controller changes with native headers so a refusal leaves both intact.
    pub fn set_navigation_coverage(
        &mut self,
        leaving: &[SlotId],
        entering: &[SlotId],
        bars: impl Iterator<Item = (SlotId, Option<bool>, Option<SlotId>)>,
    ) -> Result<bool, exact_core::CoreVerdict> {
        let mut updates = Vec::new();
        let mut changed = !leaving.is_empty() || !entering.is_empty();
        if let Some(state) = self.state.as_ref() {
            for (slot, bar, scroll) in bars {
                let Some(pane) = state.split_saved_styles.saved.get(&slot) else {
                    continue;
                };
                let Some(owner) = pane.owner.as_ref().filter(|o| o.minimum_margins.is_some())
                else {
                    continue;
                };
                if pane.policy.scroll_bar == bar
                    && (owner.first_section_top != 0 || owner.title_scroll == scroll)
                {
                    continue;
                }
                let mut next = pane.clone();
                let policy = OwnerPolicy {
                    scroll_bar: bar,
                    ..pane.policy
                };
                let resize = next.set_owner(Some(owner.with_title_scroll(scroll)), policy);
                changed |= resize;
                updates.push((slot, next, resize, pane.overrides()));
            }
        }
        if changed {
            self.core.turn(|turn| {
                for &id in leaving {
                    turn.set_covered(id, false)?;
                }
                for &id in entering {
                    turn.set_covered(id, true)?;
                }
                for (slot, pane, resize, previous) in &mut updates {
                    if *resize {
                        pane.apply(turn, *slot, *previous)?;
                        turn.set_owner(*slot, pane.owner, pane.container())?;
                    }
                }
                Ok(())
            })?;
        }
        if let Some(state) = self.state.as_mut() {
            for (slot, pane, _, _) in updates {
                state.split_saved_styles.saved.insert(slot, pane);
            }
        }
        Ok(changed)
    }

    /// Stage one mounted route's allocation in the same transaction as layout.
    pub fn update_owner(
        &mut self,
        slot: SlotId,
        owner: Option<OwnerBlock>,
        modal_route: Option<u32>,
        resize_content: bool,
        binding: (Option<bool>, Option<SlotId>),
        dialog: bool,
        fit_height: bool,
    ) -> Result<bool, exact_core::CoreVerdict> {
        let Some(state) = self.state.as_ref() else {
            return Ok(false);
        };
        let mut pane = state
            .split_saved_styles
            .saved
            .get(&slot)
            .cloned()
            .unwrap_or_default();
        // A fit detent measures the content. Feeding its current sheet height back
        // as a constraint would lock that measurement to the last selected stop.
        let page_fit = modal_route.is_some_and(|route| detents(&self.plan, route).next().is_none())
            && page_fits(&self.plan, self.node_site(slot).map(|id| id.0));
        let intrinsic_height = fit_height
            || page_fit
            || owner.is_some()
                && modal_route
                    .is_some_and(|route| route_uses_fit_content_detent(&self.plan, route))
                && !(owner.is_some_and(|block| block.minimum_margins.is_some())
                    && self.core.computed_style(slot).is_some_and(|style| {
                        // After the first report the controller supplies the pinned height.
                        let pinned = pane.owner.is_some() && !pane.intrinsic_height;
                        style.insets[2] == StyleValue::Length(0)
                            && (pinned || style.height == StyleValue::Auto)
                    }));
        let page = modal_route.is_none()
            && owner.is_some_and(|block| block.minimum_margins.is_some())
            && self.reader().get(slot).is_some_and(|row| {
                row.properties
                    .string(exact_core::scene_delta::StringProperty::NavigationKey)
                    .is_some()
            });
        let boxed = page
            && self.core.computed_style(slot).is_some_and(|style| {
                // An earlier report covers the position that the app wrote.
                let out = match (pane.owner, pane.props[0]) {
                    (None, _) => style.position == 2,
                    (_, Some(own)) => own == StyleOperand::Value(StyleValue::Keyword(2)),
                    (_, None) => pane.policy.boxed,
                };
                out && style.insets[2] != StyleValue::Auto
                    && pane.props[8].is_none()
                    && (pane.policy.boxed || style.limits[1][1] == StyleValue::Auto)
            });
        let policy = OwnerPolicy {
            dialog,
            resize_content,
            scroll_bar: binding.0,
            ignored: self.ignored_edges(slot),
            boxed,
            page,
        };
        let owner = owner.map(|o| o.with_title_scroll(binding.1));
        let previous = pane.overrides();
        let policy_changed = pane.policy != policy;
        let reboxed = pane.policy.boxed != boxed || pane.policy.page != page;
        let changed =
            pane.set_owner(owner, policy) || reboxed || pane.intrinsic_height != intrinsic_height;
        if changed {
            pane.intrinsic_height = intrinsic_height;
            self.core.turn(|turn| {
                pane.apply(turn, slot, previous)?;
                pane.stand(turn, slot)?;
                turn.set_owner(slot, pane.holder(), pane.container())
            })?;
        } else if !policy_changed {
            return Ok(false);
        }
        let saved = &mut self.state.as_mut().unwrap().split_saved_styles.saved;
        if pane.container().is_none() && !pane.covered {
            saved.remove(&slot);
        } else {
            saved.insert(slot, pane);
        }
        Ok(changed)
    }

    pub fn set_native_chain(&mut self, slot: SlotId, entries: super::NativeReport<'_>) -> bool {
        let Some(pane) = self
            .state
            .as_mut()
            .and_then(|state| state.split_saved_styles.saved.get_mut(&slot))
        else {
            return false;
        };
        if pane.owner.is_none()
            || pane
                .chain
                .as_ref()
                .map(super::NativeSnapshot::report)
                .unwrap_or_default()
                == entries
        {
            return false;
        }
        pane.chain = entries.snapshot();
        true
    }

    pub(super) fn native_chain<'a>(
        &'a self,
        slot: SlotId,
        document: Option<&'a super::NativeSnapshot>,
    ) -> Option<&'a super::NativeSnapshot> {
        let saved = &self.state.as_ref()?.split_saved_styles.saved;
        let mut id = slot;
        loop {
            if let Some(pane) = saved.get(&id).filter(|p| p.owner.is_some()) {
                return pane.chain.as_ref();
            }
            let Some(parent) = self.core.geometry_box(id)?.1 else {
                return document;
            };
            id = parent;
        }
    }

    /// Depth of the nearest reported band's overlap with a box, in layout units.
    pub fn local_safe_area(&self, slot: SlotId) -> Option<[i32; 4]> {
        self.owner_frame(slot, None)?.safe
    }

    /// Scroll clearance honors the port's own ignored edges. Keep physical
    /// safe-area measurements intact for env() and local_safe_area().
    pub fn port_observation(
        &self,
        slot: SlotId,
        document: Option<OwnerBlock>,
    ) -> Option<([i32; 4], [i32; 4], i64, Option<i32>)> {
        let frame = self.owner_frame(slot, document)?;
        let owner = frame.owner?;
        let ignored = self.ignored_edges(slot);
        Some(owner.port_terms(frame.rect, frame.safe?, ignored, frame.consumed))
    }

    pub(super) fn owner_frame(
        &self,
        slot: SlotId,
        document: Option<OwnerBlock>,
    ) -> Option<OwnerFrame> {
        let saved = &self.state.as_ref()?.split_saved_styles.saved;
        let mut id = slot;
        let (mut bounds, mut parent) = self.core.geometry_box(id)?;
        let (width, height) = (i64::from(bounds.width), i64::from(bounds.height));
        let (mut x, mut y) = (0i64, 0i64);
        let mut consumed = false;
        let mut path = exact_core::layout_seam::driver::PaddingPath::default();
        loop {
            x += i64::from(bounds.x);
            y += i64::from(bounds.y);
            let reported = saved.get(&id).and_then(SavedPane::holder);
            if reported.is_some() || parent.is_none() {
                let owner = reported.or(document);
                let rect = [x, y, width, height];
                return Some(OwnerFrame {
                    safe: path.observed(owner, consumed, rect),
                    owner,
                    rect,
                    consumed,
                });
            }
            id = parent?;
            (bounds, parent) = self.core.geometry_box(id)?;
            consumed |= self
                .core
                .layout_extended(id)
                .is_some_and(|e| e.scroll().is_some());
            if !consumed {
                if let Some(edges) = self
                    .core
                    .computed_style(id)
                    .and_then(|s| s.safe_area_reservation())
                {
                    path.push([x, y], bounds.width, bounds.height, edges);
                }
            }
        }
    }
}

pub(super) struct OwnerFrame {
    pub(super) owner: Option<OwnerBlock>,
    pub(super) rect: [i64; 4],
    pub(super) consumed: bool,
    pub(super) safe: Option<[i32; 4]>,
}

// A nested split uses the nearest outlet, which need not be the primary one.
fn enclosing_outlet(turn: &Turn<'_>, mut id: SlotId, outlets: &[SlotId]) -> Option<SlotId> {
    while let Some(parent) = turn.layout_parent(id) {
        if outlets.contains(&parent) {
            return Some(parent);
        }
        id = parent;
    }
    None
}

/// Whether each page is below another. On top is the last mounted page of the selected stack in
/// each outlet and, on a host with sheets, the last page of each, whose presenter stays in
/// place below it.
fn covered_pages(
    plan: &Plan,
    router: &Router,
    projected: &[ProjectedVisit],
    pages: &[(SlotId, u64, SlotId)],
    sheets: bool,
) -> Vec<bool> {
    let others = router.tabs.iter().take_while(|tab| tab.name != router.tab);
    let start: usize = others.map(|tab| tab.stack.len()).sum();
    let selected = router.tabs.iter().find(|tab| tab.name == router.tab);
    let end = start + selected.map_or(0, |tab| tab.stack.len());
    let mut sheet = None;
    let place = |(at, page): (usize, &ProjectedVisit)| {
        sheet = match page.presentation {
            StackPresentation::Sheet if sheets && opens_sheet(plan, page.route) => page.modal_group,
            // AppKit shows it in the window of the page below, which can be a sheet.
            StackPresentation::FullScreen if cfg!(exact_host_appkit) => sheet,
            StackPresentation::Push if page.modal_group.is_some() => sheet,
            _ => None,
        };
        (page.visit_id, (at, sheet))
    };
    let places = exact_core::small_map(projected.iter().enumerate().map(place));
    let mut tops = BTreeMap::new();
    for (_, visit, outlet) in pages {
        if let Some(&(at, sheet)) = places.get(visit).filter(|p| (start..end).contains(&p.0)) {
            let top = tops.entry((outlet, sheet)).or_insert(at);
            *top = at.max(*top);
        }
    }
    let covered = |(_, visit, outlet): &(SlotId, u64, SlotId)| {
        places.get(visit).is_some_and(|(at, sheet)| {
            let top = |sheet| tops.get(&(outlet, sheet));
            // A page in the main window also covers the sheets that opened before it.
            top(*sheet) != Some(at) || top(None).is_some_and(|main| main > at)
        })
    };
    pages.iter().map(covered).collect()
}

const PANE_PROPS: [StylePropId; 9] = [
    StylePropId::POSITION,
    StylePropId::TOP,
    StylePropId::LEFT,
    StylePropId::RIGHT,
    StylePropId::BOTTOM,
    StylePropId::BOX_SIZING,
    StylePropId::WIDTH,
    StylePropId::HEIGHT,
    StylePropId::MAX_HEIGHT,
];

// A folded desktop column retains its zero width. A compact visit has no
// projected bounds and must regain its authored layout.
fn hidden(bounds: Option<PaneBounds>) -> bool {
    bounds.is_some_and(|b| b.width == 0)
}

column_layout! {

fn projected_bounds(column: &ColumnRect) -> Option<PaneBounds> {
    let units = |px: u32| i32::try_from(px.saturating_mul(64)).unwrap_or(i32::MAX);
    // AppKit and the desktop painter mount the entry directly in the outlet.
    // UIKit and Android place a column container and lay out its child locally.
    // A pane that the person has hidden keeps its bounds, and with them its scroll position.
    (column.width_px > 0 || DESKTOP).then(|| PaneBounds {
        left: if cfg!(exact_host_appkit) || DESKTOP {
            units(column.x_px)
        } else {
            0
        },
        width: units(column.width_px),
        height: None,
        clear: false,
    })
}

fn set_pane_bounds(
    page_fit: bool,
    turn: &mut Turn<'_>,
    saved: &mut BTreeMap<SlotId, SavedPane>,
    slot: SlotId,
    bounds: Option<PaneBounds>,
    compact_width: Option<i32>,
    covered: bool,
) -> Result<(), CoreFault> {
    if bounds.is_none() && compact_width.is_none() && !covered && !saved.contains_key(&slot) {
        return Ok(());
    }
    let pane = saved.entry(slot).or_default();
    let previous = pane.overrides();
    let previous_size = pane.container();
    if DESKTOP && hidden(pane.bounds) != hidden(bounds) {
        turn.set_covered(slot, hidden(bounds))?;
    }
    if pane.owner.is_none() {
        pane.intrinsic_height = page_fit;
    }
    pane.bounds = bounds;
    pane.compact_width = compact_width;
    pane.covered = covered;
    if pane.container() != previous_size {
        turn.set_owner(slot, pane.holder(), pane.container())?;
    }
    pane.apply(turn, slot, previous)?;
    pane.stand(turn, slot)?;
    if pane.container().is_none() && !pane.covered {
        saved.remove(&slot);
    }
    Ok(())
}

fn set_placeholder_bounds(
    turn: &mut Turn<'_>,
    saved: &mut BTreeMap<SlotId, SavedPane>,
    slot: SlotId,
    bounds: Option<PaneBounds>,
) -> Result<(), CoreFault> {
    let display = if bounds.is_some() {
        Display::Flex
    } else {
        Display::None
    };
    turn.set_style_value(
        slot,
        StylePropId::DISPLAY,
        Some(StyleOperand::Value(StyleValue::Display(display))),
    )?;
    set_pane_bounds(false, turn, saved, slot, placeholder_layout(bounds), None, false)
}

pub(super) fn stage_columns(
    plan: &Plan,
    state: &mut State,
    changes: &BTreeMap<usize, Value>,
    has_demands: bool,
    turn: &mut Turn<'_>,
    before: &mut Option<PaneStyleState>,
) -> Result<(), CoreFault> {
    let staged_router = plan.router.and_then(|slot| changes.get(&(slot.0 as usize)));
    let needs_pane_styles = !plan.route_splits.is_empty()
        || staged_router.is_some()
        || state.split_saved_styles.stack_changed(turn, state.split_geometry)
        || (state.split_saved_styles.requests.as_ref().is_some_and(|r| r.panes.is_some())
            && turn.pane_requests_changed(crate::vocab::PropId::NavigationPresentation as u16))
        || ((has_demands || state.split_saved_styles.any_saved_pane_overwritten(turn))
            && (!state.split_saved_styles.modal_bounds.is_empty()
                || !state.split_saved_styles.saved.is_empty()));
    if needs_pane_styles {
        if let Some(geom) = state.split_geometry {
            *before = Some(state.split_saved_styles.clone());
            let geom = state.hide_panes(plan, geom, changes);
            route_columns(plan, state, staged_router, turn, geom)?;
        }
    }
    Ok(())
}

pub(super) fn route_columns(
    plan: &Plan,
    state: &mut State,
    router_override: Option<&Value>,
    turn: &mut Turn<'_>,
    geom: ViewportGeometry,
) -> Result<(), CoreFault> {
    let has_splits = !plan.route_splits.is_empty();
    let plain = state.split_saved_styles.plain(plan);
    let changed = state.split_saved_styles.stack_changed(turn, Some(geom));
    let saved = &mut state.split_saved_styles.saved;
    saved.retain(|&slot, _| turn.layout_parent(slot).is_some());
    for (&slot, pane) in saved.iter_mut() {
        let previous = pane.overrides();
        if pane
            .changed_policy(turn, slot)
            .is_some_and(|policy| pane.set_owner(pane.owner, policy))
        {
            pane.apply(turn, slot, previous)?;
            turn.set_owner(slot, pane.owner, pane.container())?;
        } else if pane.owner.is_some() && pane.overwritten(turn, slot) {
            pane.apply(turn, slot, previous)?;
        }
    }
    if plain && router_override.is_none() && !changed {
        return Ok(());
    }
    let mut requests = state.split_saved_styles.requests.as_mut().and_then(|r| r.panes.as_mut());
    let Some((table, _)) = &state.routes else {
        return Ok(());
    };
    let routes = table.as_ref().borrow();
    let Some(router_value) = router_override.or_else(|| {
        plan.router
            .and_then(|slot| state.graph.slots.get(slot.0 as usize).map(|s| &s.value))
    }) else {
        return Ok(());
    };
    let Some(router) = routes.router(router_value) else {
        return Ok(());
    };
    let depth = router.tabs.iter().map(|tab| tab.stack.len()).sum::<usize>();
    state.split_saved_styles.deep = depth > 1;
    state.split_saved_styles.width = geom.width_class();
    state.split_saved_styles.tops.clear();
    if plain && depth < 2 && saved.values().all(|pane| !pane.covered) {
        return Ok(());
    }
    // Read the staged key and presentation together. Layout and publication
    // must agree on which visit owns each set of modal bounds.
    use crate::vocab::PropId;
    let sites = turn.split_sites(
        PropId::NavigationSplit as u16,
        PropId::NavigationPresentation as u16,
    );
    if let Some(requests) = requests.as_mut() {
        let mut next = BTreeMap::new();
        for &(slot, visit) in &sites.keyed {
            let presentation = sites.presentations.get(&slot).and_then(|text| {
                text.with_str(|s| match s {
                    "modal" => Some(StackPresentation::Sheet),
                    "push" => Some(StackPresentation::Push),
                    "fullscreen" => Some(StackPresentation::FullScreen),
                    _ => None,
                })
            });
            let request = PaneRequest {
                presentation,
                width: sites.widths.get(&slot).copied().filter(|_| has_splits),
            };
            // No host presents a page that stands outside a navigation root. The root has a
            // visit's key too, but only the panes in it are columns.
            if request != PaneRequest::default()
                && enclosing_outlet(turn, slot, &sites.outlets).is_some()
            {
                next.insert(visit, request);
            }
        }
        if requests.by_visit != next {
            requests.by_visit = next;
            requests.changed.set(true);
        }
    }
    let splits = SplitPanes {
        specs: routes.splits(),
        requests: requests.as_ref().map(|requests| &requests.by_visit),
    };
    let projected = project_stacks_with_presentation_requests(
        &routes.table,
        &router,
        routes.presentations(),
        splits,
        geom,
        |visit| requests.as_ref()?.by_visit.get(&visit)?.presentation,
    );
    // An outlet can unmount while its modal group is still on the stack.
    let modal_bounds = &mut state.split_saved_styles.modal_bounds;
    let wire_group = |group: u64| u32::try_from(group.saturating_add(1)).unwrap_or(u32::MAX);
    let groups = || {
        projected
            .iter()
            .filter_map(|item| item.modal_group.map(wire_group))
    };
    if modal_bounds.len() > 1 {
        let mut active: Vec<_> = groups().collect();
        active.small_sort();
        modal_bounds.retain(|group, _| active.binary_search(group).is_ok());
    } else {
        modal_bounds.retain(|&group, _| groups().any(|g| g == group));
    }

    if sites.outlets.is_empty() || (sites.keyed.is_empty() && sites.placeholders.is_empty()) {
        return Ok(());
    }
    // Only panes strictly nested inside an outlet (`NavigationBack`) participate in column/modal bounds layout.
    let outlet_keyed: Vec<_> = sites
        .keyed
        .iter()
        .filter_map(|&(s, v)| Some((s, v, enclosing_outlet(turn, s, &sites.outlets)?)))
        .collect();
    let outlet_placeholders: Vec<_> = sites
        .placeholders
        .iter()
        .filter_map(|&s| Some((s, enclosing_outlet(turn, s, &sites.outlets)?)))
        .collect();
    if outlet_keyed.is_empty() && outlet_placeholders.is_empty() {
        return Ok(());
    }

    let covered = covered_pages(plan, &router, &projected, &outlet_keyed, !DESKTOP);
    for (&(page, ..), &covered) in outlet_keyed.iter().zip(&covered) {
        if !covered {
            state.split_saved_styles.tops.push(page);
        } else {
            // Before a split reads its outlet below, which settles this turn's layout: the page
            // keeps the box it had until then.
            let mut pane = saved.get(&page).cloned().unwrap_or_default();
            pane.covered = covered;
            pane.stand(turn, page)?;
        }
    }
    let mut visit_bounds: Vec<(u64, Option<PaneBounds>, bool)> = Vec::new();
    for item in &projected {
        if let Some(group) = item.modal_group {
            let fit_content = item.presentation == StackPresentation::Sheet
                && route_uses_fit_content_detent(plan, item.route);
            let modal_size = modal_bounds
                .get(&wire_group(group))
                .map(|&(w, h)| PaneBounds {
                    left: 0,
                    width: w,
                    height: (!fit_content).then_some(h),
                    // UIKit reports the insets of each controller instead.
                    clear: cfg!(exact_android_canvas),
                });
            let page_stops = item.presentation == StackPresentation::Sheet
                && detents(plan, item.route).next().is_none();
            visit_bounds.push((item.visit_id, modal_size, page_stops));
        }
    }

    let mut placeholder_bounds = None;
    let mut compact = None;
    if has_splits {
        let primary_outlet = outlet_keyed
            .first()
            .map(|(_, _, o)| *o)
            .or_else(|| outlet_placeholders.first().map(|(_, o)| *o))
            .unwrap_or(sites.outlets[0]);
        let (mut outlet_x, mut outlet_w) = (0u32, geom.width_px);
        let mut outlet_units = None;
        let width = turn.inline_style_value(primary_outlet, StylePropId::WIDTH);
        let auto = matches!(
            width,
            None | Some(
                StyleOperand::Value(StyleValue::Auto) | StyleOperand::Implied(StyleValue::Auto)
            )
        );
        let fills = turn.layout_fills_root(primary_outlet)
            && (auto || width == Some(StyleOperand::Value(StyleValue::Percent(10_000))))
            && turn
                .inline_style_value(primary_outlet, StylePropId::MAX_WIDTH)
                .is_none()
            && turn
                .inline_style_value(primary_outlet, StylePropId::MIN_WIDTH)
                .is_none();
        if !fills {
            if let Ok(rect) = turn.layout_rect(primary_outlet) {
                // A fitted outlet can depend on its own readers. Only an
                // independently sized outlet supplies a compact query axis.
                // Keep subpixels and zero even though projection rounds.
                outlet_units = (!auto).then_some(rect.width.max(0));
                let w = u32::try_from((rect.width / 64).max(0)).unwrap_or(0);
                let x = u32::try_from((rect.x / 64).max(0)).unwrap_or(0);
                if w > 0 {
                    outlet_x = x;
                    outlet_w = w;
                }
            }
        }
        #[cfg(exact_visit_visible)]
        {
            state.split_saved_styles.outlet = Some((outlet_x, outlet_w));
        }
        let rtl = turn.is_rtl(primary_outlet);
        let active = active_split_layout(
            &router,
            &projected,
            splits,
            geom,
            outlet_x,
            outlet_w,
            rtl,
            !outlet_placeholders.is_empty(),
        );
        if active.columns.len() == 1 {
            // A compact pane keeps its authored layout. Only its container
            // units need the width of a constrained navigation outlet.
            compact = outlet_units.map(|w| (primary_outlet, w));
        } else if active.columns.len() > 1 {
            let col_bounds = |c: u8| {
                active
                    .columns
                    .get(usize::from(c))
                    .and_then(projected_bounds)
            };
            for item in &projected[active.active_start..active.active_end] {
                if item.modal_group.is_none() {
                    visit_bounds.push((item.visit_id, col_bounds(item.column), false));
                }
            }
            placeholder_bounds = active.placeholder.and_then(|(_, col)| col_bounds(col));
        }
    }

    let saved = &mut state.split_saved_styles.saved;
    visit_bounds.small_sort_by_key(|v| v.0);
    for (&(slot, visit, outlet), covered) in outlet_keyed.iter().zip(covered) {
        let entry = visit_bounds.binary_search_by_key(&visit, |v| v.0).ok();
        let width = compact
            .filter(|(id, _)| *id == outlet && entry.is_none())
            .map(|(_, w)| w);
        let bounds = entry.and_then(|i| visit_bounds[i].1);
        let page_fit = entry.is_some_and(|i| visit_bounds[i].2)
            && page_fits(plan, turn.declaration(slot));
        set_pane_bounds(
            page_fit,
            turn,
            saved,
            slot,
            bounds,
            width,
            covered,
        )?;
    }
    for &(slot, _) in &outlet_placeholders {
        set_placeholder_bounds(turn, saved, slot, placeholder_bounds)?;
    }
    Ok(())
}
}

/// Apply pre-flush column and modal container bounds to mounted/staged
/// route panes and activate or hide native `empty=` placeholder boxes in the current `turn`.
pub(super) fn apply_column_styles(
    plan: &Plan,
    state: &mut State,
    router_override: Option<&Value>,
    turn: &mut Turn<'_>,
    geom: ViewportGeometry,
) -> Result<(), CoreFault> {
    let Some((_, link)) = state.routing() else {
        return Ok(());
    };
    let columns = link.operations.columns;
    if PANES {
        let geom = state.hide_panes(plan, geom, &BTreeMap::new());
        return columns(plan, state, router_override, turn, geom);
    }
    columns(plan, state, router_override, turn, geom)
}

// Keep the native callbacks local to the plan crate. Only the Linux and Windows
// painter links the outlet callbacks, including in hostless tests on macOS.
macro_rules! column_layout {
    ($($callback:item)*) => {
        use core::convert::identity as placeholder_layout;
        const DESKTOP: bool = false;
        $($callback)*
        #[cfg(any(
            target_os = "linux",
            target_os = "windows",
            all(target_os = "macos", not(exact_host_appkit))
        ))]
        mod outlet {
            use super::super::RouteOps;
            use super::*;
            const DESKTOP: bool = true;
            $($callback)*

            // A hidden placeholder uses the same desktop cover as a folded column.
            fn placeholder_layout(bounds: Option<PaneBounds>) -> Option<PaneBounds> {
                bounds.or(Some(PaneBounds {
                    left: 0,
                    width: 0,
                    height: None,
                    clear: false,
                }))
            }

            impl<const DATA: bool, const SELECT: u32> crate::Session<DATA, SELECT> {
                /// Only direct mounts expose the roots hidden by column layout.
                pub fn inactive_panes(&self) -> impl Iterator<Item = SlotId> + '_ {
                    self.state
                        .as_ref()
                        .into_iter()
                        .flat_map(|state| &state.split_saved_styles.saved)
                        .filter_map(|(&slot, pane)| hidden(pane.bounds).then_some(slot))
                }
            }

            impl crate::Links {
                /// The Linux and Windows painter mounts entries directly in the outlet.
                pub fn in_outlet<const DATA: bool>(mut self) -> Self {
                    if let Some(routes) = &mut self.routes {
                        routes.operations = const {
                            &RouteOps {
                                columns: route_columns,
                                stage_columns: stage_columns,
                                ..*RouteOps::selected::<DATA>()
                            }
                        };
                    }
                    self
                }
            }
        }
    };
}
use column_layout;
