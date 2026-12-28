//! A modal route that declares sheet heights opens in the window that a dialog sheet uses.
//! The router stays in charge: the sheet follows the entries of the scene, and dismissing it is
//! a navigation that a guard can refuse (LLP 1212 D3).

use crate::dialogs::{DialogHostState, DialogTailRow};
use exact_engine_api::Verdict;
use exact_scene::{Chrome, Covered, Entry, Presentation, Revision, Snapshot, VideoMedia};
use std::collections::BTreeSet;

/// Only a plan with such a route links the rest.
const ENABLED: bool = cfg!(any(exact_route_sheets, not(exact_core_product)));

/// One modal group, and the window that shows it.
#[derive(Clone, Debug, PartialEq, Eq)]
pub(crate) struct RouteSheet {
    /// The visit that opened the group.
    visit: u64,
    group: u32,
    /// The first page of the group. It outlives a push, which changes only the page shown.
    root: u32,
    page: u32,
    generation: u32,
    /// The declared heights, or nothing for a group that fills the main window.
    stops: String,
    /// Whether the first page shows the grabber (1), hides it (2) or leaves it to the window (0).
    grabber: u8,
    /// Whether the first page lets the sheet reach the top of the screen.
    #[cfg(any(exact_full_size_sheets, not(exact_core_product)))]
    full_size: bool,
    /// The height that the first page asks for, counted from one as the route lists them, and a
    /// number that changes to ask again. Zero asks for none.
    asked: [u32; 2],
    /// The stops that the first page leaves available, a bit for each as the route lists them.
    /// Zero is all of them.
    #[cfg(any(exact_sheet_stops, not(exact_core_product)))]
    offered: u32,
}

/// Everything around a video. Its surface lies behind the canvas of the main window, so a sheet
/// would leave it blank.
fn around_videos(snapshot: &Snapshot) -> BTreeSet<u32> {
    let mut around = BTreeSet::new();
    if cfg!(exact_video) {
        for &video in snapshot.rows::<VideoMedia>().keys() {
            let mut node = video as u32;
            while node != 0 && around.insert(node) {
                node = snapshot.parent(node).unwrap_or(0);
            }
        }
    }
    around
}

/// The sheets from the lowest to the topmost, and the group that fills the main window. That group
/// hides the sheets under it until it is dismissed.
fn sheets(plan: &exact_plan::Plan, snapshot: &Snapshot) -> (Vec<RouteSheet>, Option<u32>) {
    let rows = snapshot.entries();
    let tabbed = rows.iter().any(|(e, _)| e.stack().is_some());
    let mut stack: Vec<&Entry> = rows
        .iter()
        .map(|(e, _)| e)
        .filter(|e| e.node != 0 && (!tabbed || e.stack().is_some()))
        .collect();
    // The order of a tab's entries starts again in each group.
    stack.sort_unstable_by_key(|e| (e.modal_group, e.stack_order(), e.visit));
    let videos = around_videos(snapshot);
    let mut sheets: Vec<RouteSheet> = Vec::new();
    for (depth, entry) in stack.into_iter().enumerate() {
        let Some(item) = snapshot.item(entry.node) else {
            continue;
        };
        if entry.modal_group == 0 {
            continue;
        }
        if sheets.last().is_none_or(|s| s.group != entry.modal_group) {
            let route = entry.route.checked_sub(1);
            let stops = route
                .and_then(|i| plan.routes.get(i as usize))
                // The first page of a window has nothing behind it.
                .filter(|_| depth > 0 && entry.presentation == Presentation::Sheet as u32)
                .map(|route| plan.sheet_stops(route).collect::<Vec<_>>().join(" "));
            let chrome = snapshot.row::<Chrome>(entry.node).map(|(row, _)| row);
            sheets.push(RouteSheet {
                visit: entry.visit,
                group: entry.modal_group,
                root: entry.node,
                page: 0,
                generation: 0,
                stops: stops.unwrap_or_default(),
                grabber: chrome.map_or(0, |c| c.sheet_grabber as u8 & 3),
                #[cfg(any(exact_full_size_sheets, not(exact_core_product)))]
                full_size: chrome.is_some_and(|c| c.sheet_grabber & 4 != 0),
                asked: chrome.map_or([0; 2], |c| [c.selected_detent, c.detent_request]),
                #[cfg(any(exact_sheet_stops, not(exact_core_product)))]
                offered: chrome.map_or(0, |c| c.sheet_stops),
            });
        }
        if let Some(sheet) = sheets.last_mut() {
            sheet.page = entry.node;
            sheet.generation = item.node.generation;
            if videos.contains(&entry.node) {
                sheet.stops.clear();
            }
        }
    }
    let full = sheets.iter().rposition(|s| s.stops.is_empty());
    let filling = sheets.drain(..full.map_or(0, |i| i + 1)).next_back();
    (sheets, filling.map(|s| s.group))
}

impl DialogHostState {
    /// Whether a route's sheet shows or hides `page`.
    pub(crate) fn in_route_sheet(&self, page: u32) -> bool {
        ENABLED && self.route_pages.contains(&page)
    }

    pub(crate) fn has_route_sheets(&self) -> bool {
        ENABLED && !self.routes.is_empty()
    }

    fn update_route_sheets(
        &mut self,
        plan: &exact_plan::Plan,
        snapshot: &Snapshot,
        moved: &mut Vec<u32>,
    ) {
        let (next, filling) = sheets(plan, snapshot);
        let pages: BTreeSet<u32> = snapshot
            .entries()
            .iter()
            .filter(|(e, _)| e.node != 0 && next.iter().any(|s| s.group == e.modal_group))
            .map(|(e, _)| e.node)
            .collect();
        self.projection_dirty |= next != self.routes;
        #[cfg(any(exact_route_sheets, not(exact_core_product)))]
        if let Some(group) = filling.filter(|&g| self.routes.iter().any(|s| s.group == g)) {
            self.outgrown = Some(group);
        }
        #[cfg(all(exact_core_product, not(exact_route_sheets)))]
        let _ = filling;
        self.routes = next;
        moved.extend(pages.symmetric_difference(&self.route_pages));
        self.route_pages = pages;
    }

    /// A sheet leaves the page under it in view, and shows only the last page of its own group.
    fn uncover_presenters(&self, snapshot: &Snapshot, covered: &mut BTreeSet<u32>) {
        if self.routes.is_empty() {
            return;
        }
        let entries = snapshot.entries();
        let below = entries.iter().map(|&&(entry, _)| entry);
        let below =
            Snapshot::covered_entry_roots(below.filter(|e| !self.route_pages.contains(&e.node)));
        for (entry, _) in entries {
            let shown = if self.route_pages.contains(&entry.node) {
                self.routes.iter().any(|s| s.page == entry.node)
            } else {
                !below.contains(&entry.node)
            };
            let authored = snapshot.row::<Covered>(entry.node);
            if shown && authored.is_none_or(|(row, _)| row.whole == 0) {
                covered.remove(&entry.node);
            }
        }
    }

    /// The sheets stand under every dialog: a dialog that was open when the route was pushed is
    /// inert and has closed.
    pub(crate) fn add_route_rows(
        &self,
        snapshot: &Snapshot,
        rows: &mut Vec<DialogTailRow>,
        open: &mut Vec<u32>,
    ) {
        for (i, sheet) in self.routes.iter().enumerate().filter(|_| ENABLED) {
            open.insert(i, sheet.page);
            rows.push(DialogTailRow {
                node: sheet.page,
                generation: sheet.generation,
                kind: 1,
                commanded: true,
                reopened: false,
                closedby: 2,
                open: true,
                #[cfg(any(exact_popovers, not(exact_core_product)))]
                popover: false,
                #[cfg(exact_popover_anchor)]
                place: None,
                #[cfg(exact_dialog_backdrop)]
                backdrop: None,
                grabber: sheet.grabber,
                panel_dark: crate::material::scoped_dark(snapshot, sheet.page),
                #[cfg(any(exact_route_sheets, not(exact_core_product)))]
                root: sheet.root,
                #[cfg(any(exact_route_sheets, not(exact_core_product)))]
                asked: sheet.asked,
                #[cfg(any(exact_sheet_stops, not(exact_core_product)))]
                offered: sheet.offered,
                #[cfg(any(exact_full_size_sheets, not(exact_core_product)))]
                full_size: sheet.full_size,
                title: String::new(),
                detents: sheet.stops.clone(),
                message: String::new(),
                actions: Vec::new(),
            });
        }
    }
}

impl crate::Session {
    /// Follow the dialogs and the route sheets of the scene. Return the nodes whose window changed,
    /// and take the pages that stay in view out of `covered`.
    pub(crate) fn follow_windows(
        &mut self,
        rev: Option<&Revision>,
        whole: bool,
        covered: &mut BTreeSet<u32>,
    ) -> Vec<u32> {
        let (dialogs, snapshot) = (&mut self.dialogs, &self.snapshot);
        let mut moved = dialogs.update_hidden_roots(snapshot, rev, whole);
        if ENABLED {
            dialogs.update_route_sheets(self.engine.plan(), snapshot, &mut moved);
            dialogs.uncover_presenters(snapshot, covered);
        }
        moved
    }

    /// Follow every window once more, for a delta that repeats the whole scene.
    pub(crate) fn follow_all_windows(&mut self) {
        let mut covered = std::mem::take(&mut self.cover_roots);
        self.follow_windows(None, true, &mut covered);
        self.cover_roots = covered;
    }

    /// A group that left its sheet for the main window no longer has the size of the sheet.
    #[cfg(any(exact_route_sheets, not(exact_core_product)))]
    pub(crate) fn release_route_sheets(&mut self) {
        if let Some(group) = self.dialogs.outgrown.take() {
            self.engine.set_modal_container_bounds(group, 0.0, 0.0);
        }
    }

    fn route_sheet(&self, page: u32, generation: u32) -> Option<&RouteSheet> {
        if !ENABLED {
            return None;
        }
        let mut sheets = self.dialogs.routes.iter();
        sheets.find(|s| s.page == page && s.generation == generation)
    }

    /// Lay the group out in its window. `None` when `page` is not in a sheet.
    pub(crate) fn resize_route_sheet(
        &mut self,
        page: u32,
        generation: u32,
        (width, height): (f32, f32),
    ) -> Option<bool> {
        let group = self.route_sheet(page, generation)?.group;
        let verdict = self.engine.set_modal_container_bounds(group, width, height);
        Some(verdict == Verdict::Accepted)
    }

    /// A swipe or a tap outside dismisses the whole group. Back leaves only its last page, and a
    /// page that handles Back itself is asked instead of being dismissed.
    /// `None` when `page` is not in a sheet.
    pub(crate) fn leave_route_sheet(
        &mut self,
        page: u32,
        generation: u32,
        whole: bool,
        now_ms: u64,
    ) -> Option<bool> {
        let RouteSheet { visit, group, .. } = *self.route_sheet(page, generation)?;
        if self.dialogs.routes.last().is_none_or(|s| s.page != page) || !self.no_open_dialogs() {
            return Some(false);
        }
        let entries = self.snapshot.entries();
        let mut pages = entries.iter().filter(|(e, _)| e.modal_group == group);
        let guarded = self.engine().back_top_is_guarded() || pages.any(|(e, _)| e.back_guarded());
        if !whole || guarded {
            return Some(self.back(now_ms));
        }
        let accepted = self.engine_mut().dismiss_modal(visit) == Verdict::Accepted;
        self.pump_loader(now_ms);
        Some(accepted)
    }
}
