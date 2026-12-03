//! @ref LLP 1123 D2, D17 — each route owner's update on the painted hosts, from the shell's own geometry. Activation
//! (stage 5) sends it in place of the routes' covers and local insets; until then only its tests call it.
//!
//! The shell owns every quantity. A route's band is the room its bars take of it and the window's unsafe sides
//! (`bars.rs`); a sheet's route's band is the sheet's drag handle, the system's bar under its foot and the window's
//! sides past its span; with no bars, the band is the window's insets, which are 0 on a desktop shell. The painted host
//! makes no native views and writes to none, and it has no native margins, layout regions, bar layout regions or chrome.
//! So an update carries no contributions, its native targets are unavailable, and those fields are absent. The
//! keyboard is the window's, which only Android's reader tells: its software keyboard's inset, docked at the window's
//! bottom, in each owner's space, or dismissed; a desktop shell, which tells no window, has no software keyboard and
//! leaves it unreported. An owner's segments are the document's, which a fold gives Android's window, clipped to the
//! owner and in its space, as D16 commonly has them: none where it lies on one segment.
use super::Presenter;
use crate::navigation::{sheet_of, Presented};
use exact_kernel::style::env::SegmentGrid;
use exact_kernel::{
    BlockAxis, BlockSpace, HostBlock, Keyboard, KeyboardReport, OwnerUpdate, PropId, Rect, ViewId,
    WindowMap,
};
use exact_runner::DataSource;
use std::hash::{DefaultHasher, Hash, Hasher};

impl<D: DataSource> Presenter<D> {
    /// The update of each route in the first navigation root's stacks as of the last commit, and of each block the
    /// active split holds (its list's, its panes' and its placeholder's) wherever its navigator is, as the shell lays
    /// them out: its band, its map into the window (a translation to where it lies), and its configuration's identity.
    /// A route that has left its stack has no update.
    pub fn owner_updates(&self) -> Vec<(ViewId, OwnerUpdate)> {
        let kernel = self.host.kernel();
        let roots = self.host.roots();
        let found = kernel.preorder_where(&roots, |_, props| {
            props.str(PropId::NavigationBack).is_some()
        });
        let Some(root) = found.first().copied() else {
            return Vec::new();
        };
        let split = self.host.navigation.split.active.as_ref();
        let (_, stacks) = crate::navigation::stacks(kernel, root);
        let mut updates = Vec::new();
        for stack in &stacks {
            let kinds: Vec<Presented> = (stack.iter())
                .map(|r| {
                    kernel
                        .node(*r)
                        .map_or(Presented::Pushed, |n| Presented::of(&n))
                })
                .collect();
            for (index, route) in stack.iter().enumerate() {
                let sheet = sheet_of(&kinds, index);
                let shown = sheet
                    .and_then(|at| kernel.node(stack[at]))
                    .and_then(|m| Some((m.key, self.sheet_origin(m.key)?)));
                // A route in a sheet the stage has not placed yet waits for its place, which its update carries
                if sheet.is_some() && shown.is_none() {
                    continue;
                }
                if let Some(update) = self.route_update(*route, split, shown) {
                    updates.push((*route, update));
                }
            }
        }
        // Each block the split holds is an owner, the placeholder's included, wherever its navigator is (LLP 1123 D2)
        for id in split
            .iter()
            .flat_map(|s| std::iter::once(s.root).chain(s.blocks()))
        {
            if !updates.iter().any(|(v, _)| *v == id) {
                updates.extend(self.route_update(id, split, None).map(|u| (id, u)));
            }
        }
        updates
    }

    /// The update of `route`, a route of `split` or in the sheet `shown` gives (its modal and the sheet's origin), or
    /// else in the page: its allocation is its column, the sheet's block or its parent's box, where the shell shows it,
    /// and its owner space starts at that allocation's origin, the route lying in it where the band clears.
    pub(super) fn route_update(
        &self,
        route: ViewId,
        split: Option<&super::split::Split>,
        shown: Option<(exact_kernel::NodeKey, (f32, f32))>,
    ) -> Option<OwnerUpdate> {
        let kernel = self.host.kernel();
        let node = kernel.node(route)?;
        let env = kernel.arena().env();
        let bars = self.host.bars();
        let column = split.and_then(|s| s.column(route));
        // The allocation where the window shows it: in the page, less what the boxes it lies in scroll (`shown_scroll`)
        let (x, y, w, h) = match (shown, column) {
            (Some((_, at)), _) => {
                let (w, h) = kernel
                    .host_block_size(route)
                    .unwrap_or((node.frame.width, node.frame.height));
                (at.0, at.1, w, h)
            }
            // A column moves with its split's holder, as the split places its panes (`place_split`)
            (None, Some(c)) => {
                let holder = split.map_or((0.0, 0.0), |s| self.shown_scroll(s.within));
                (
                    c.0 - self.page.0 - holder.0,
                    c.1 - self.page.1 - holder.1,
                    c.2,
                    c.3,
                )
            }
            (None, None) => {
                let parent = (node.parent).and_then(|p| kernel.node(p));
                let scrolled = parent
                    .as_ref()
                    .map_or((0.0, 0.0), |p| self.shown_scroll(p.id));
                let parent = parent.map_or(node.frame, |p| p.frame);
                (
                    parent.x - self.page.0 - scrolled.0,
                    parent.y - self.page.1 - scrolled.1,
                    parent.width,
                    parent.height,
                )
            }
        };
        let page = self.page_origin();
        let (ox, oy) = (page.0 + x, page.1 + y);
        let mut band =
            (bars.bands.get(&route).copied()).unwrap_or(crate::host::bars::covered_safe_area(env));
        // A split's block takes the window's unsafe strips only as far as its allocation, where the window shows it,
        // reaches into them, and its own bars' room besides
        if column.is_some() {
            let window = self.window().map_or(self.viewport, |w| w.size);
            // An inset's strip runs from the window's edge to the inset's inner edge; where it meets the allocation,
            // which lies `distance` in from that edge (less than 0 where a scroll moved it past), it reaches the inset
            // less that distance into it, within the allocation; an empty strip meets nothing
            let strip = |inset: f32, distance: f32, extent: f32| match inset > 0.0
                && distance < inset
                && distance + extent > 0.0
            {
                true => (inset - distance).clamp(0.0, extent),
                false => 0.0,
            };
            // A strip reaches an allocation that lies across the window on the other axis
            let across = (ox < window.0 && ox + w > 0.0, oy < window.1 && oy + h > 0.0);
            let safe = crate::host::bars::covered_safe_area(env);
            let system = [
                if across.0 { strip(safe[0], oy, h) } else { 0.0 },
                if across.1 {
                    strip(safe[1], window.0 - ox - w, w)
                } else {
                    0.0
                },
                if across.0 {
                    strip(safe[2], window.1 - oy - h, h)
                } else {
                    0.0
                },
                if across.1 { strip(safe[3], ox, w) } else { 0.0 },
            ];
            let chrome = bars.chrome.get(&route).copied().unwrap_or_default();
            band = std::array::from_fn(|e| chrome[e].max(system[e]));
        }
        let bar_route = bars.routes.iter().find(|r| r.route == route);
        let barred = bar_route.is_some();
        let subtitled = bar_route.is_some_and(|r| r.subtitle.is_some());
        let placed = match (shown, column) {
            (Some(_), _) => Placed::Sheet,
            (None, Some(c)) => Placed::Column(c),
            (None, None) => Placed::Page,
        };
        Some(OwnerUpdate {
            band: Some(band),
            keyboard: self.owner_keyboard((ox, oy)),
            segments: owner_segments(&env, (x, y, w, h)),
            window_map: Some(WindowMap([1.0, 0.0, 0.0, 1.0, ox, oy])),
            configuration: Some(self.configuration(barred, subtitled, placed)),
            ..Default::default()
        })
    }

    /// Under the owner layout (LLP 1123, stage 5): each route of the first navigation root's stacks that the shell shows
    /// in the page, neither in a sheet nor in a split's column, which give it theirs, takes a block of its parent's
    /// size, the page's area it fills, as a route a UIKit stack holds is laid out in its controller's view; so every
    /// route is an owner, and the kernel takes each one's update, whose band its content root clears (D2, D3). Whether a
    /// block or an update changed, which a layout follows here; each box's reach and each scroller's claim follow the
    /// layout (`sync_reach`).
    pub(crate) fn sync_owners(&mut self) -> bool {
        if !self.host.kernel().owner_layout() {
            return false;
        }
        let changed = self.stage_owners();
        if changed {
            if let Err(e) = self.host.layout_unauthored() {
                self.host.log(e);
            }
            self.dirty = true;
        }
        self.sync_reach();
        changed
    }

    /// Under the owner layout, each route's block and update as the shell shows the routes now (`sync_owners`), given
    /// without a layout, so a pass that lays out after staging them, a split's included, lays each route out in its
    /// allocation. Whether a layout is owed.
    pub(crate) fn stage_owners(&mut self) -> bool {
        if !self.host.kernel().owner_layout() {
            return false;
        }
        let kernel = self.host.kernel();
        let split = self.host.navigation.split.active.as_ref();
        let mut blocks = Vec::new();
        if let Some(root) = (kernel.preorder_where(&self.host.roots(), |_, props| {
            props.str(PropId::NavigationBack).is_some()
        }))
        .first()
        .copied()
        {
            for stack in &crate::navigation::stacks(kernel, root).1 {
                let kinds: Vec<Presented> = (stack.iter())
                    .map(|r| {
                        kernel
                            .node(*r)
                            .map_or(Presented::Pushed, |n| Presented::of(&n))
                    })
                    .collect();
                for (index, route) in stack.iter().enumerate() {
                    if sheet_of(&kinds, index).is_some()
                        || split.is_some_and(|s| s.column(*route).is_some())
                    {
                        continue;
                    }
                    blocks.extend(self.page_block(*route).map(|block| (*route, block)));
                }
            }
        }
        let kernel = self.host.runner_mut().kernel_mut();
        let mut changed = false;
        // The painted hosts draw one canvas: a route's block shows where the route lies in it
        for (id, block) in blocks {
            if kernel.host_block(id) != Some(block) {
                changed |= kernel.set_host_block(id, Some(block)).is_ok();
            }
            changed |= kernel
                .set_block_space(id, BlockSpace::Document)
                .unwrap_or(false);
        }
        let updates = self.owner_updates();
        changed | self.apply_owner_updates(updates)
    }

    /// `updates` applied; whether a layout is owed, as one is for an update whose change the geometry facts may read
    /// only once a layout stands (`Kernel::facts_await_layout`). The boxes their allocations lie in, a route's parent
    /// or its split's holder, are kept with how far scrolling moved them (`SafeArea::owner_anchors`).
    fn apply_owner_updates(&mut self, updates: Vec<(ViewId, OwnerUpdate)>) -> bool {
        let kernel = self.host.kernel();
        let split = self.host.navigation.split.active.as_ref();
        let anchor = |route: ViewId| match split.filter(|s| s.column(route).is_some()) {
            Some(s) => Some(s.within),
            None => kernel.node(route)?.parent,
        };
        // The box the split last offered lies in is watched too, so a scroll there decides the split again
        let offered = self.host.navigation.split.offered;
        let mut anchors: Vec<ViewId> = (updates.iter().filter_map(|(route, _)| anchor(*route)))
            .chain(offered)
            .collect();
        anchors.sort_unstable();
        anchors.dedup();
        self.host.safe_area.owner_anchors = (anchors.into_iter())
            .map(|a| (a, self.anchor_scroll(a)))
            .collect();
        let kernel = self.host.runner_mut().kernel_mut();
        let mut owed = false;
        for (id, update) in updates {
            owed |= kernel.update_owner(id, update).unwrap_or(false);
        }
        owed || kernel.facts_await_layout()
    }

    /// Under the owner layout, after a scroll: the split decided again and each owner's update sent again where the
    /// scroll moved a box an allocation lies in (`SafeArea::owner_anchors`), as it moves what the shell shows there; a
    /// layout where one is owed, with the reach and claims it moves. Whether one was.
    pub(crate) fn refresh_owner_updates(&mut self) -> bool {
        if !self.host.kernel().owner_layout() {
            return false;
        }
        // A refresh asked for while the owners settle runs when the settlement ends, so no older snapshot of the
        // claims writes after a newer one
        if self.host.safe_area.settling {
            self.host.safe_area.settle_again = true;
            return false;
        }
        self.host.safe_area.settling = true;
        let mut owed = false;
        loop {
            self.host.safe_area.settle_again = false;
            owed |= self.refresh_owners_once();
            if !self.host.safe_area.settle_again {
                break;
            }
        }
        self.host.safe_area.settling = false;
        owed
    }

    /// `refresh_owner_updates` once: nothing where no anchor moved.
    fn refresh_owners_once(&mut self) -> bool {
        let moved = |p: &Self| {
            (p.host.safe_area.owner_anchors.iter()).any(|(a, at)| p.anchor_scroll(*a) != *at)
        };
        if !moved(self) {
            return false;
        }
        // A scroll decides the split again, as what its list was weighed with, its column's band, can move either way;
        // one it changes leaves the routes the blocks and updates the owners' pass gives them, as a commit does
        let (before, stamp) = (
            self.host.navigation.split.active.clone(),
            self.host.kernel().layout_stamp(),
        );
        self.sync_split();
        if self.host.navigation.split.active != before {
            return self.sync_owners();
        }
        let updates = self.owner_updates();
        let owed = self.apply_owner_updates(updates);
        if owed {
            if let Err(e) = self.host.layout_unauthored() {
                self.host.log(e);
            }
            self.dirty = true;
        }
        // A layout here, the split's or the updates', moved what the boxes reach and the scrollers claim
        if self.host.kernel().layout_stamp() != stamp {
            self.sync_reach();
        }
        owed
    }

    /// How far scrolling moves what lies in `anchor` in the window, the page's own scroll included (`shown_scroll`).
    fn anchor_scroll(&self, anchor: ViewId) -> (f32, f32) {
        let shown = self.shown_scroll(anchor);
        (shown.0 + self.page.0, shown.1 + self.page.1)
    }

    /// The block of `route` in the page: its parent's size, the page's area it fills.
    pub(super) fn page_block(&self, route: ViewId) -> Option<HostBlock> {
        let kernel = self.host.kernel();
        let parent = kernel.node(route)?.parent.and_then(|p| kernel.node(p))?;
        Some(HostBlock {
            tactic: Default::default(),
            width: BlockAxis::Is(parent.frame.width),
            height: BlockAxis::Is(parent.frame.height),
        })
    }

    /// The window's software keyboard in the space of an owner at `origin` in the window: shown while the window's
    /// bottom inset for it has depth, docked across the window's width at its bottom, as Android docks it; dismissed
    /// while it has none; unreported where no shell told a window (D7).
    fn owner_keyboard(&self, (ox, oy): (f32, f32)) -> KeyboardReport {
        let Some(window) = self.window() else {
            return KeyboardReport::Unreported;
        };
        // As its inset animation shows it while one runs, else as the window's inset says
        let depth = self.window.keyboard_progress.unwrap_or(window.keyboard[2]);
        let (width, height) = window.size;
        match depth > 0.0 {
            true => KeyboardReport::Shown(Keyboard {
                frame: [-ox, height - depth - oy, width, depth],
                docked: true,
            }),
            false => KeyboardReport::Dismissed,
        }
    }

    /// The identity of a route's configuration, which an `observed-max` reader keeps its largest band for (D9): the
    /// window's size, where the page lies in it and the page's size, the room the route's own bars take (including
    /// any subtitle top growth), whether the route has a top bar and the navigation bar shows, and where the shell lays it
    /// out: the page, a sheet or a split's column.
    fn configuration(&self, barred: bool, subtitled: bool, placed: Placed) -> u64 {
        let mut h = DefaultHasher::new();
        let window = self.window().map_or((0.0, 0.0), |w| w.size);
        let bars = self.host.bars();
        let (plain_above, below, foot) = bars.room.unwrap_or_default();
        let above = if subtitled {
            bars.subtitled_above
        } else {
            plain_above
        };
        let page = self.page_origin();
        for v in [
            window.0,
            window.1,
            page.0,
            page.1,
            self.viewport.0,
            self.viewport.1,
            above,
            below,
            foot,
        ] {
            v.to_bits().hash(&mut h);
        }
        (barred, bars.tabs.is_some()).hash(&mut h);
        // Where the shell lays it out: a move into or out of a pane or a sheet starts a fresh measurement
        match placed {
            Placed::Page => 0u8.hash(&mut h),
            Placed::Sheet => 1u8.hash(&mut h),
            Placed::Column((x, y, w, ht)) => {
                2u8.hash(&mut h);
                [x, y, w, ht].iter().for_each(|v| v.to_bits().hash(&mut h));
            }
        }
        h.finish()
    }
}

/// Where the shell lays a route out, which its configuration's identity holds.
#[derive(Clone, Copy)]
enum Placed {
    Page,
    Sheet,
    Column(crate::paint::Rect4),
}

/// The document's segments in `env`, in the viewport's points, clipped to an owner that lies at `(x, y)` in the page and
/// is `w` by `h`, each in the owner's space: the columns and rows it lies across, or `None` where that is one segment
/// (D16, LLP 1078).
fn owner_segments(
    env: &exact_kernel::Env,
    (x, y, w, h): (f32, f32, f32, f32),
) -> Option<SegmentGrid> {
    let (cols, rows) = (usize::from(env.cols), usize::from(env.rows));
    if env.segments.len() != cols * rows || cols * rows < 2 {
        return None;
    }
    let clip = |s: &Rect| {
        let (x0, y0) = (s.x.max(x), s.y.max(y));
        let (x1, y1) = ((s.x + s.width).min(x + w), (s.y + s.height).min(y + h));
        (x1 > x0 && y1 > y0).then(|| Rect {
            x: x0 - x,
            y: y0 - y,
            width: x1 - x0,
            height: y1 - y0,
        })
    };
    let at = |c: usize, r: usize| clip(&env.segments[r * cols + c]);
    let hit_cols: Vec<usize> = (0..cols)
        .filter(|&c| (0..rows).any(|r| at(c, r).is_some()))
        .collect();
    let hit_rows: Vec<usize> = (0..rows)
        .filter(|&r| (0..cols).any(|c| at(c, r).is_some()))
        .collect();
    if hit_cols.len() * hit_rows.len() < 2 {
        return None;
    }
    let rects = hit_rows
        .iter()
        .flat_map(|&r| hit_cols.iter().map(move |&c| (c, r)));
    let rects: Option<Vec<Rect>> = rects.map(|(c, r)| at(c, r)).collect();
    Some(SegmentGrid {
        cols: hit_cols.len() as u8,
        rows: hit_rows.len() as u8,
        rects: rects?,
    })
}

#[cfg(test)]
#[path = "owners_tests.rs"]
mod tests;
