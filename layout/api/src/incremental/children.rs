//! A solver may resume the placements it proved independent in its last layout.
//! The bookmark owns no fragment. The accepted observation must still own that
//! exact answer. Independent scroll rows can follow a change of port
//! height or padding that preserves the width available to each row.
use super::AsWide;
use super::{Missed, ObservedNode};
use crate::natural::keeps_content_width;
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use crate::pages::Pages;
use crate::*;
use alloc::collections::BTreeSet;

pub(crate) struct Bookmark {
    pub fragment: FragmentId,
    pub serial: u64,
    first: usize,
    end: usize,
    pub overlays: BTreeSet<usize>,
    scroll: Option<Box<ScrollRows>>,
}

struct ScrollRows {
    content: ScrollContent,
    baselines: Baselines,
    epoch: Epoch,
}

/// A job's bookmarks by box: none until a solver keeps a finished layout.
/// The table is behind a trait object made only where one is kept, so a job
/// whose solvers keep none links none of the table's code. It is the page table every
/// job already holds for its boxes, a bookmark held apart from its slot: a job that
/// keeps bookmarks links one more instance of it and no second kind of table, and the
/// table is freed a bookmark and an overlay a step.
#[derive(Default)]
pub(crate) struct Bookmarks(Option<Box<Marked<dyn Marks>>>);

/// The table, and a bit for each box number that it has held. An edit asks for the bookmark of
/// every box above it, and few have one. A bit whose bookmark is gone costs a search of the table.
/// A bookmark without its bit is found by no one, neither to mark an edit in it nor to resume from
/// it, and is kept in vain. So a bit is cleared only with the table.
struct Marked<M: ?Sized> {
    bits: Vec<u64>,
    marks: M,
}

impl<M: Marks + ?Sized> Marked<M> {
    #[inline]
    fn may_hold(&self, node: &NodeKey) -> bool {
        let bits = self.bits.get(node.index as usize / 64);
        let held = bits.is_some_and(|bits| bits >> (node.index % 64) & 1 != 0);
        debug_assert!(held || self.marks.get(node).is_none(), "{node:?}");
        held
    }
}

/// What one call reads of a bookmark's overlays: so many of them, the first in each
/// chunk of the list, which may be the write that copies it, counting as five.
const OVERLAYS: usize = 256;

/// The placements a kept layout saved, as they are read: its fragment's list, with the
/// current layout of each retained overlay before `next` in its place.
struct Saved {
    children: ChildList,
    first: usize,
    end: usize,
    next: usize,
}

trait Marks {
    fn get(&self, node: &NodeKey) -> Option<&Bookmark>;
    fn get_mut(&mut self, node: &NodeKey) -> Option<&mut Bookmark>;
    fn insert(&mut self, node: NodeKey, mark: Bookmark) -> Option<Bookmark>;
    fn overlay(&mut self, node: &NodeKey, child: usize);
    fn remove(&mut self, node: &NodeKey) -> Option<Bookmark>;
    fn retire(&mut self, arena: &FragmentArena);
    fn is_empty(&self) -> bool;
}
impl Marks for Pages<Box<Bookmark>> {
    fn get(&self, node: &NodeKey) -> Option<&Bookmark> {
        self.find(node).map(|mark| &**mark)
    }
    fn get_mut(&mut self, node: &NodeKey) -> Option<&mut Bookmark> {
        self.find_mut(node).map(|mark| &mut **mark)
    }
    fn insert(&mut self, node: NodeKey, mark: Bookmark) -> Option<Bookmark> {
        if let Some(old) = self.find_mut(&node) {
            return Some(core::mem::replace(old, mark));
        }
        Pages::insert(self, node, Box::new(mark)).map(|old| *old)
    }
    fn overlay(&mut self, node: &NodeKey, child: usize) {
        if let Some(mark) = self.find_mut(node) {
            mark.overlays.insert(child);
        }
    }
    fn remove(&mut self, node: &NodeKey) -> Option<Bookmark> {
        Pages::remove(self, node).map(|mark| *mark)
    }
    fn retire(&mut self, arena: &FragmentArena) {
        let mut table = core::mem::take(self);
        if !Pages::is_empty(&table) {
            arena.retire_steps(
                core::iter::from_fn(move || table.pop()).flat_map(|mark| {
                    core::iter::once(()).chain(mark.overlays.into_iter().map(drop))
                }),
            );
        }
    }
    fn is_empty(&self) -> bool {
        Pages::is_empty(self)
    }
}

impl Bookmarks {
    #[inline]
    fn may_hold(&self, node: &NodeKey) -> bool {
        self.0.as_ref().is_some_and(|table| table.may_hold(node))
    }
    fn table_of(&mut self, node: &NodeKey) -> Option<&mut dyn Marks> {
        let table = self.0.as_mut().filter(|table| table.may_hold(node))?;
        Some(&mut table.marks)
    }
    pub fn get(&self, node: &NodeKey) -> Option<&Bookmark> {
        let table = self.0.as_ref().filter(|table| table.may_hold(node))?;
        table.marks.get(node)
    }
    pub fn get_mut(&mut self, node: &NodeKey) -> Option<&mut Bookmark> {
        self.table_of(node)?.get_mut(node)
    }
    /// Only a solver that keeps a layout reaches this: it makes the table.
    pub(crate) fn keep(
        &mut self,
        arena: &FragmentArena,
        node: NodeKey,
        fragment: FragmentId,
        serial: u64,
        rows: Option<Box<(ScrollContent, Baselines)>>,
    ) {
        let mut mark = Bookmark::new(fragment, serial);
        mark.scroll = rows.map(|rows| {
            Box::new(ScrollRows {
                content: rows.0,
                baselines: rows.1,
                epoch: arena.with(fragment, |f| f.key.1),
            })
        });
        self.insert(arena, node, mark);
    }
    fn insert(&mut self, arena: &FragmentArena, node: NodeKey, mark: Bookmark) {
        let table = self.0.get_or_insert_with(|| {
            Box::new(Marked {
                bits: Vec::new(),
                marks: Pages::<Box<Bookmark>>::default(),
            })
        });
        let word = node.index as usize / 64;
        if table.bits.len() <= word {
            table.bits.resize(word + 1, 0);
        }
        table.bits[word] |= 1 << (node.index % 64);
        let old = table.marks.insert(node, mark);
        if let Some(old) = old.filter(|old| !old.overlays.is_empty()) {
            arena.retire_values(old.overlays);
        }
    }
    /// The child at `child` of `node` holds a patched layout.
    pub fn overlay(&mut self, node: &NodeKey, child: usize) {
        if let Some(table) = self.table_of(node) {
            table.overlay(node, child)
        }
    }
    // Only a fixed padding edit may carry the scroll proof into a
    // new style epoch. Child edits still invalidate the saved run.
    pub fn restyle(
        &mut self,
        arena: &FragmentArena,
        tree: &SimpleTree,
        key: NodeKey,
        next: &BoxStyle,
    ) {
        let Some(mark) = self.get_mut(&key) else {
            return;
        };
        if let Some(rows) = &mut mark.scroll {
            if rows.epoch == tree.epoch(key) && only_fixed_padding(tree.style(key), next) {
                rows.epoch = tree.turn();
                return;
            }
        }
        self.remove(arena, &key);
    }
    pub fn remove(&mut self, arena: &FragmentArena, node: &NodeKey) {
        let Some(table) = self.table_of(node) else {
            return;
        };
        if let Some(mark) = table.remove(node) {
            arena.retire_values(mark.overlays);
            if table.is_empty() {
                self.0 = None;
            }
        }
    }
    pub fn clear(&mut self, arena: &FragmentArena) {
        if let Some(mut table) = self.0.take() {
            table.marks.retire(arena)
        }
    }
    pub fn is_empty(&self) -> bool {
        self.0.is_none()
    }
}

fn only_fixed_padding(old: &BoxStyle, next: &BoxStyle) -> bool {
    for edge in 0..4 {
        if (edge == 1 || edge == 3) && old.padding[edge] == next.padding[edge] {
            continue;
        }
        if !old.padding[edge].is_nonneg_finite_px() || !next.padding[edge].is_nonneg_finite_px() {
            return false;
        }
    }
    old.eq_ignoring(next, false, true)
}

impl Bookmark {
    pub fn new(fragment: FragmentId, serial: u64) -> Self {
        Self {
            fragment,
            serial,
            first: usize::MAX,
            end: 0,
            overlays: BTreeSet::new(),
            scroll: None,
        }
    }
    pub fn changed(&mut self, first: usize, end: usize) {
        self.first = self.first.min(first);
        self.end = self.end.max(end);
    }
    /// Raw `(first, end)` dirty child range recorded on this bookmark (excluding overlays).
    #[inline]
    pub fn dirty_range(&self) -> (usize, usize) {
        (self.first, self.end)
    }
}

pub struct ChildResume<'a> {
    pub tree: &'a dyn LayoutTree,
    pub arena: &'a FragmentArena,
    pub node: NodeKey,
    pub children: ChildList,
    /// The unchanged prefix, and the end of the edited range in the new list.
    pub first: usize,
    pub end: usize,
}

/// A completed child layout can be kept when its solver proved independence.
pub struct CompletedChildren<'a> {
    arena: &'a FragmentArena,
    bookmarks: &'a mut Bookmarks,
    node: NodeKey,
    fragment: FragmentId,
    serial: u64,
}
impl CompletedChildren<'_> {
    pub fn keep(self) {
        self.bookmarks
            .keep(self.arena, self.node, self.fragment, self.serial, None);
    }

    /// Publication expands the range to fit the port and clamps baselines
    /// to its height. Keep the original values for both shrink and growth.
    pub fn keep_scroll(self, content: ScrollContent, baselines: Baselines) {
        let rows = Some(Box::new((content, baselines)));
        self.bookmarks
            .keep(self.arena, self.node, self.fragment, self.serial, rows);
    }
}

impl crate::job::ActiveFrame {
    pub(crate) fn finished_children(
        &self,
        bookmarks: &mut Bookmarks,
        arena: &FragmentArena,
        fragment: FragmentId,
    ) {
        if self.run_serial != 0 {
            self.solver.finished_children(CompletedChildren {
                arena,
                bookmarks,
                node: self.node,
                fragment,
                serial: self.run_serial,
            });
        }
    }
}

pub struct ChildAnswers<'a> {
    pub(crate) serial: u64,
    pub(crate) caches: &'a crate::pages::Pages<crate::NodeCache>,
}
impl StepContext<'_> {
    /// The layout the same run accepted from this child, if its inputs still
    /// stand. The solver proves its own offer independent of the other rows.
    pub fn previous_child(&self, child: NodeKey) -> Option<FragmentId> {
        let prior = self.prior.as_ref()?;
        let obs = prior.caches.observation(&child)?;
        if obs.parent() != Some(self.node)
            || obs.parent_run != prior.serial
            || obs.held.below()
            || obs.missed != Missed::Nothing
            || obs.standing != 0
            // The run was asked in another space too, and the last answer can be for that one.
            || obs.several_layouts()
        {
            return None;
        }
        let id = obs.accepted()?;
        (self.arena.with(id, |f| f.key.1) == self.tree.epoch(child)).then_some(id)
    }

    /// Whether the layout that was last accepted of this child in a turn is one at the height of its
    /// content, or none is known. No layout by steps is in a turn.
    pub fn last_at_content_height(&self, child: NodeKey) -> bool {
        self.prior.as_ref().is_some_and(|prior| {
            let last = prior.caches.observation(&child).and_then(|o| o.accepted());
            last.is_none_or(|id| (self.arena).with_space(id, |_, space| space.fixed[1].is_none()))
        })
    }
}

/// The last independent run. Only a solver that resumes reads its placements, so a job
/// whose solvers resume nothing links none of what reads them.
pub struct SavedChildren<'a> {
    tree: &'a dyn LayoutTree,
    state: &'a crate::job::JobState,
    mark: &'a Bookmark,
    node: NodeKey,
    space: SpaceId,
    /// What earlier calls read, and what this one leaves to be read.
    read: &'a core::cell::Cell<Option<Box<dyn core::any::Any>>>,
}

impl crate::job::JobState {
    /// The rows that `mark` saved, where they answer the question `next` too.
    fn rows_at<'a>(
        &self,
        tree: &dyn LayoutTree,
        mark: &'a Bookmark,
        node: NodeKey,
        next: &ConstraintSpace,
    ) -> Option<&'a ScrollRows> {
        let rows = mark.scroll.as_deref()?;
        let obs = self.caches.observation(&node)?;
        // A parent may keep its placement while this port publishes new rows.
        // The replacement can supply the next move only if it owns this bookmark.
        let replacement = self.patched_live.get(&node);
        if obs.accepted() != Some(mark.fragment)
            || obs.run_serial != mark.serial
            || obs.held.below()
            || replacement.is_some_and(|(live, _)| *live != mark.fragment)
            || mark.first != usize::MAX
            || !mark.overlays.is_empty()
        {
            return None;
        }
        let (_, Definite(true)) = next.fixed[1]? else {
            return None;
        };
        let stand = self.arena.with(mark.fragment, |f| {
            let mut prior = self.arena.space(f.key.0);
            prior.fixed[1] = next.fixed[1];
            prior.percent_basis[1] = next.percent_basis[1];
            if matches!(
                (prior.available[1], next.available[1]),
                (Available::Definite(_), Available::Definite(_))
            ) {
                prior.available[1] = next.available[1];
            }
            rows.epoch == tree.epoch(node)
                && f.provisional.is_none()
                && f.children.len() == tree.children(node).len()
                && prior == *next
        });
        stand.then_some(rows)
    }

    /// Whether the general solver answers `space` for a scroll container with the rows it saved,
    /// at a cost that does not follow their number.
    pub(crate) fn keeps_rows(
        &self,
        tree: &dyn LayoutTree,
        (node, info): (NodeKey, &NodeInfo<'_>),
        space: &ConstraintSpace,
    ) -> bool {
        let Some(mark) = self.bookmarks.get(&node) else {
            return false;
        };
        let next = space.normalize_for(info.deps, info.hints);
        self.rows_at(tree, mark, node, &next).is_some()
    }

    /// Whether `node` is asked again at the width that it saved its rows at.
    pub(crate) fn asks_for_rows(&self, node: NodeKey, kind: &crate::job::QuestionKind) -> bool {
        let (Some(mark), crate::job::QuestionKind::Layout(next)) =
            (self.bookmarks.get(&node), kind)
        else {
            return false;
        };
        if mark.scroll.is_none() || !self.arena.contains(mark.fragment) {
            return false;
        }
        let last = (self.arena).space(self.arena.with(mark.fragment, |f| f.key.0));
        (last.fixed[0], last.available[0]) == (next.fixed[0], next.available[0])
    }
}

impl SavedChildren<'_> {
    /// Only the fixed height, its percentage basis and padding can change.
    /// The solver proved that no child depends on that basis when it saved the rows.
    pub fn resized_scroll(&self) -> Option<(ChildList, Baselines, ScrollContent)> {
        let arena = &self.state.arena;
        let next = arena.space(self.space);
        let &ScrollRows {
            mut content,
            mut baselines,
            epoch,
        } = self.state.rows_at(self.tree, self.mark, self.node, &next)?;
        let (mut children, padding, changed) = arena.with(self.mark.fragment, |f| {
            (f.children.clone(), f.padding, f.key.1 != epoch)
        });
        if changed {
            let style = self.tree.style(self.node);
            let [top, right, bottom, left] = resolve_nonneg_edges(
                &style.padding,
                next.percent_basis[0],
                self.tree.calc_table(),
            )
            .ok()?;
            // Compare resolved deltas, since adding the two sides can saturate.
            // Each row stays inside the content width. Its trailing flow edge
            // includes the opposite padding, so its horizontal range is unchanged.
            let dx = left - padding.left;
            if dx != padding.right - right {
                return None;
            }
            let dy = top - padding.top;
            content.adjust_vertical_padding(dy, bottom - padding.bottom)?;
            children.shift_from(arena, 0, LayoutPoint { x: dx, y: dy });
            baselines.first = baselines.first.map(|y| y + dy);
            baselines.last = baselines.last.map(|y| y + dy);
        }
        Some((children, baselines, content))
    }

    /// The placements the run saved, if they answer the box's question now. A call reads
    /// a bounded part of the bookmark's overlays and answers none where more are left:
    /// the frame then waits, and its solver asks again in the polls that follow.
    pub fn placements(&self) -> Option<ChildResume<'_>> {
        let mut saved = match self.read.take() {
            Some(read) => read.downcast().expect("placements being read"),
            None => self.begin()?,
        };
        if !self.read_part(&mut saved)? {
            self.read.set(Some(saved));
            return None;
        }
        Some(ChildResume {
            tree: self.tree,
            arena: &self.state.arena,
            node: self.node,
            children: core::mem::take(&mut saved.children),
            first: saved.first,
            end: saved.end,
        })
    }

    fn begin(&self) -> Option<Box<Saved>> {
        let mark = self.mark;
        if mark.scroll.is_some() {
            return None;
        }
        let arena = &self.state.arena;
        let obs = self.state.caches.observation(&self.node)?;
        if obs.accepted() != Some(mark.fragment)
            || obs.run_serial != mark.serial
            || arena.with(mark.fragment, |f| f.key.0) != self.space
            || mark.first == usize::MAX
        {
            return None;
        }
        let len = self.tree.children(self.node).len();
        let first = mark.first.min(len);
        let old_children = arena.with(mark.fragment, |old| old.children.clone());
        // With as many children as it had, a column is written over its kept list, and
        // otherwise after the children that stand before its first change.
        let children = if len == old_children.len() {
            old_children
        } else {
            old_children.prefix(arena, first.min(old_children.len()))
        };
        Some(Box::new(Saved {
            children,
            first,
            end: mark.end.min(len),
            next: 0,
        }))
    }

    /// Reads a part of the retained overlays. Whether none is left; none where one is no
    /// child the layout placed there.
    fn read_part(&self, saved: &mut Saved) -> Option<bool> {
        if self.mark.overlays.is_empty() {
            return Some(true);
        }
        let state = self.state;
        let old_children = state.arena.with(self.mark.fragment, |f| f.children.clone());
        let children = self.tree.children(self.node);
        let len = children.len();
        let suffix = if len == old_children.len() {
            saved.end
        } else {
            len
        };
        let next = saved.next;
        let overlays = &self.mark.overlays;
        let retained = overlays
            .range(next..saved.first.max(next))
            .chain(overlays.range(suffix.max(next)..len.max(next)));
        let (mut left, mut chunk) = (OVERLAYS, usize::MAX);
        for &i in retained {
            if left == 0 {
                saved.next = i;
                return Some(false);
            }
            let begun = core::mem::replace(&mut chunk, i / CHUNK_SIZE) != chunk;
            left = left.saturating_sub(if begun { 5 } else { 1 });
            let placed = *old_children.get(i)?;
            let key = children[i];
            if state.arena.with(placed.fragment, |f| f.node) != key {
                return None;
            }
            let current = state.patched_live.get(&key).map(|p| p.0).or_else(|| {
                state
                    .caches
                    .observation(&key)
                    .filter(|obs| obs.parent() == Some(self.node))
                    .filter(|obs| obs.parent_run == self.mark.serial)
                    .and_then(ObservedNode::accepted)
            });
            if let Some(fragment) = current {
                let current = PlacedChild { fragment, ..placed };
                saved.children.replace(&state.arena, i, current);
            }
        }
        Some(true)
    }
}

impl crate::job::JobState {
    /// Whether what `node` saved may answer `input`. Saved rows stand only in the space they were
    /// laid out in, but those of a scroller at other heights too.
    #[inline]
    pub(crate) fn may_resume(&self, node: NodeKey, input: crate::job::CacheInput) -> bool {
        self.bookmarks.get(&node).is_some_and(|mark| {
            matches!(input, crate::job::CacheInput::Box(CacheKind::Layout, space, _)
                if mark.scroll.is_some()
                    // Only while the box keeps it does the fragment stand.
                    || (self.caches.observation(&node)).and_then(|o| o.accepted())
                        == Some(mark.fragment)
                        && self.arena.with(mark.fragment, |f| f.key.0) == space)
        })
    }

    /// Before `node` is measured. At a new epoch that replaces the records of its children, and
    /// the next layout must not go on with the run that made the accepted one.
    fn measure_anew(&mut self, tree: &dyn LayoutTree, node: NodeKey) {
        let obs = self.caches.observation(&node);
        let made = obs.filter(|obs| obs.run_serial != 0 && !obs.mixed());
        let made = made.and_then(|obs| obs.accepted());
        let epoch = tree.epoch(node);
        if made.is_some_and(|id| self.arena.with(id, |f| f.key.1) != epoch) {
            self.save_observed_for_txn(node);
            self.caches.observation_mut(&node).unwrap().set_mixed(true);
        }
    }

    /// Enters the frame on top of the stack. The frame of a layout question in a
    /// recording layout can use saved placements. Only a resume under the
    /// same constraints keeps the child questions. A frame with more to read is
    /// entered by the poll that reads the last of it (LLP 1186 §3.3).
    pub(crate) fn enter(&mut self, tree: &dyn LayoutTree, work: &mut crate::job::Work) {
        let frame = work.stack.last_mut().expect("a frame to enter");
        let node = frame.node;
        if work.record_observations {
            frame.joins = match &frame.caller {
                Some(caller) => self.joins(node, caller),
                None => work.joins,
            };
            if let crate::job::CacheInput::Box(CacheKind::Layout, space, _) = frame.input {
                let joins = frame.joins;
                let mark = self.bookmarks.get(&node);
                let mark = mark.filter(|mark| joins.is_none_or(|run| run == mark.serial));
                let resumed = mark.filter(|mark| {
                    frame.solver.resume(&SavedChildren {
                        tree,
                        state: self,
                        mark,
                        node,
                        space,
                        read: &work.resuming,
                    })
                });
                // Old child questions can carry the previous available height.
                // A later edit must re-enter the resized port before isolation.
                if resumed.is_some_and(|mark| mark.scroll.is_some()) {
                    frame.joins = None;
                }
                let serial = resumed.filter(|m| m.scroll.is_none()).map(|m| m.serial);
                if work.resuming.get_mut().is_some() {
                    return;
                }
                frame.run_serial = serial.or(frame.joins).unwrap_or_else(|| {
                    self.assert_new_runs(node);
                    self.pass_serial = self.pass_serial.wrapping_add(1).max(1);
                    self.pass_serial
                });
            } else {
                self.measure_anew(tree, node);
            }
        }
        self.bookmarks.remove(&self.arena, &node);
    }
}
/// How many places of a parent's layout are searched for a child, back from its index in
/// the tree.
const SLOTS: usize = 16;

impl ObservedNode {
    /// Whether the box answered with another layout than the accepted one too.
    #[inline]
    pub(crate) fn several_layouts(&self) -> bool {
        self.layouts().any(|id| Some(id) != self.accepted())
    }
}
impl LayoutJob {
    /// Whether a box's recorded questions are those of the layout now accepted: each
    /// box from its parent to the root last ran when the accepted run of the box above
    /// asked it. A box answered from its cache with another fragment takes a serial no
    /// child holds, and the boxes below its children were not visited: only the walk
    /// to the root finds that their questions belong to a layout no longer accepted.
    pub(super) fn asked_by_accepted_layout<'a>(
        &'a self,
        node: NodeKey,
        obs: &'a ObservedNode,
        isolating: bool,
    ) -> bool {
        let mut at = (node, obs, obs.several_layouts());
        loop {
            match self.asked_above(at, isolating) {
                Ok(above) => at = above,
                Err(asked) => return asked,
            }
        }
    }

    /// That walk for a box a revalidation would isolate, a charge for each `LEVELS`
    /// levels of it.
    pub(super) async fn isolates(&mut self, node: NodeKey, slices: &LayoutCheckpoints) -> bool {
        let Some(obs) = self.state.caches.observation(&node) else {
            return false;
        };
        let mut at = (node, obs, obs.several_layouts());
        let mut walked = 0;
        // The nearest box whose widths were read without a record of the boxes inside.
        let mut widths_of = None;
        let asked = loop {
            match self.asked_above(at, true) {
                Ok(above) => at = above,
                Err(asked) => break asked,
            }
            if widths_of.is_none() && at.1.unrecorded_widths() {
                widths_of = Some(at.0);
            }
            walked += 1;
            if walked % super::LEVELS == 0 {
                slices.charge().await;
            }
        };
        if !asked || self.state.txn.moved && !self.contained(node, slices).await {
            return false;
        }
        let Some(above) = widths_of else {
            return true;
        };
        self.hides_widths(node, above, slices).await
            || self.keeps_widths(node)
            || self.stay_as_wide(node, above)
    }

    /// Whether the boxes from `above` up whose widths were read without a record of the boxes
    /// inside are as wide as before the turn's edit, for all that asked them. The edit then ends
    /// at a box below them that gives its own answers again, as at any other: its record names
    /// each question it was asked but those. A turn asks each box once: past one that is not as
    /// wide, it asks those further up, which may not have read that.
    fn stay_as_wide(&mut self, node: NodeKey, above: NodeKey) -> bool {
        if let AsWide::From(at) = self.state.txn.as_wide {
            let mut around = core::iter::successors(Some(at), |&at| self.tree.parent(at));
            if around.any(|at| at == node) {
                self.state.txn.as_wide = AsWide::Ask;
            }
        }
        if self.state.txn.as_wide == AsWide::Ask {
            let mut asked = above;
            let stay = self.stays_as_wide_below(node, above)
                || self.asks_as_wide(&mut asked) == Some(true);
            let next = self.state.caches.observation(&asked);
            self.state.txn.as_wide = match next.and_then(ObservedNode::parent) {
                _ if stay => AsWide::Yes,
                Some(next) => AsWide::From(next),
                None => AsWide::No,
            };
        }
        self.state.txn.as_wide == AsWide::Yes
    }

    /// Whether `parent` read the content widths of its item `node`, where the edit can end, for
    /// its own and nothing else, and those are as before the edit. Such a column gives the item
    /// its own width, whatever the item holds.
    pub(super) fn reads_only_for_its_widths(&self, node: NodeKey, parent: NodeKey) -> bool {
        // `parent` is then the first box whose widths the turn has asked for. Without a width
        // from outside, its layout may have read a width that nobody else asked for.
        let asked = |obs: &ObservedNode| {
            let given = |space: SpaceId| self.state.arena.space(space).fixed[0].is_some();
            let mut layouts = obs.questions.iter().filter_map(|q| match q {
                ObservedEntry::Box(_, _, asked, id) => Some(asked.space(&self.state.arena, *id)),
                _ => None,
            });
            obs.unrecorded_widths() && layouts.all(given)
        };
        let (s, above) = (self.tree.style(node), self.tree.style(parent));
        self.state.txn.as_wide == AsWide::Yes
            && self.state.caches.observation(&parent).is_some_and(asked)
            && above.display == Display::Flex
            && above.flex_direction.is_column()
            && above.flex_wrap == FlexWrap::Nowrap
            && s.cross_alignment(above, 0).1
            // The fast path gives no widths of a column that has one of these.
            && above.writing == Writing::default()
            && !s.has_intrinsic_bounds(0)
    }

    /// Whether a box between `node` and `above` has the content widths it had before the edit:
    /// those around it then keep theirs. Each is asked before the boxes beside it are read.
    fn stays_as_wide_below(&mut self, node: NodeKey, above: NodeKey) -> bool {
        let (turn, mut next) = (self.tree.turn(), self.tree.parent(node));
        loop {
            let work = (self.state.spare_work.as_ref()).filter(|work| work.memos_of.0 == turn);
            let (Some(work), Some(at)) = (work, next.filter(|at| *at != above)) else {
                return false;
            };
            next = self.tree.parent(at);
            let (env, known) = (work.memos_of.1, work.intrinsic_memos.before_edit(&at));
            // The box around an only child tells what it would.
            let asks = self.tree.children(at).len() > 1 && self.has_one_question_of_widths(at);
            // A minimum that is only a bound does not tell: a box above can have read it exactly.
            let Some((false, was)) = known.filter(|_| asks) else {
                continue;
            };
            let input = IntrinsicInput {
                env,
                ..IntrinsicInput::new(HeightKnown::First)
            };
            let solver = self.tree.style(at).display.child_solver();
            if self.widths_alone(at, solver, input, true) == Some(was) {
                break;
            }
        }
        #[cfg(debug_assertions)]
        {
            let before = (self.state.widths_asked_alone, self.state.txn.spent_alone);
            assert_ne!(self.asks_as_wide(&mut { above }), Some(false));
            (self.state.widths_asked_alone, self.state.txn.spent_alone) = before;
        }
        while let Some(at) = next {
            let work = self.state.spare_work.as_mut().expect("read above");
            work.intrinsic_memos.hold_again(&at);
            next = self.tree.parent(at);
        }
        true
    }

    /// Whether the boxes around `node` can ask only one question of its content widths, so that
    /// a memo of them answers for all.
    fn has_one_question_of_widths(&self, node: NodeKey) -> bool {
        let info = self.tree.node_info(node);
        let (s, deps) = (info.style, info.deps);
        // Other parents than a block may leave out an item's own width and its bounds.
        let whole = [s.size[0], s.min_size[0], s.max_size[0]] == [LengthValue::Auto; 3]
            || (self.tree.parent(node))
                .is_some_and(|above| self.tree.style(above).display == Display::Block);
        whole
            && !s.uses_stretch(0)
            && !(deps.reads_basis(0, false) || deps.reads_basis(1, false))
            && info.hints.intrinsic_depends_on_block == 0
    }

    /// Whether the boxes from `asked` up are as wide as they answered before the edit, as far as
    /// the widths of one count above it. Without an answer, or with another, `asked` is that box.
    fn asks_as_wide(&mut self, asked: &mut NodeKey) -> Option<bool> {
        loop {
            let mut above = *asked;
            let Some(obs) = self.state.caches.observation(&above) else {
                return None;
            };
            // Its layout read its own widths, which its record does not hold. The record of such a
            // box mostly holds no width question at all, which also ends the walk below.
            if obs.own_widths() {
                return None;
            }
            let held: Vec<_> = (obs.questions.iter())
                .filter_map(|q| match q {
                    ObservedEntry::Box(..) => None,
                    ObservedEntry::Intrinsic(solver, held) => Some((*solver, held.clone(), true)),
                    ObservedEntry::Allows(solver, held) => Some((*solver, held.clone(), false)),
                })
                .collect();
            if held.is_empty() {
                return None;
            }
            // Questions that differ only in what these widths do not depend on share an answer.
            let whole = held
                .iter()
                .any(|(_, held, _)| !held.input().max_content_only);
            let any_height = !self.tree.style(above).uses_ratio()
                && keeps_content_width(&self.tree, &self.state.arena, above);
            let mut last = None;
            for (solver, held, exact) in held {
                let mut input = IntrinsicInput {
                    epoch: self.tree.epoch(above),
                    ..held.input()
                };
                input.max_content_only &= !whole;
                if any_height {
                    input.definite_block = None;
                    input.ignore_preferred_block_size = true;
                }
                let now = match last {
                    Some((asked, now)) if asked == (solver, input) => now,
                    // Widths that depend on a height are not known alone.
                    _ => self.widths_alone(above, solver, input, false)?,
                };
                last = Some(((solver, input), now));
                let same = if exact {
                    held.agrees(now)
                } else {
                    held.allows(now)
                };
                if !same {
                    // The parent can have read the content of a box that has a width of its own.
                    return self.has_one_question_of_widths(above).then_some(false);
                }
            }
            loop {
                let next = (self.state.caches.observation(&above)).and_then(ObservedNode::parent);
                let Some(next) = next.filter(|_| !self.tree.style(above).hides_content_width())
                else {
                    return Some(true);
                };
                above = next;
                let obs = self.state.caches.observation(&above);
                if obs.is_some_and(ObservedNode::unrecorded_widths) {
                    *asked = above;
                    break;
                }
            }
        }
    }

    /// Whether `node`, or a box between it and `above`, is as wide for the boxes around it
    /// whatever it holds. A box whose style changes in the turn can have had another width.
    /// A grid of fixed columns can have others too, but it asks each item in those for its
    /// widths, so that `above` is in that item or the item's record holds the answer.
    async fn hides_widths(
        &mut self,
        node: NodeKey,
        above: NodeKey,
        slices: &LayoutCheckpoints,
    ) -> bool {
        let mut next = Some(node).filter(|_| !self.state.txn.other_dirty);
        let mut walked = 0;
        while let Some(at) = next.filter(|at| *at != above) {
            if self.tree.style(at).hides_content_width() {
                return true;
            }
            next = self.tree.parent(at);
            if let Some(_grid) = next.filter(|&up| self.tree.style(up).has_fixed_columns()) {
                #[cfg(debug_assertions)]
                self.assert_as_wide(_grid);
                return true;
            }
            walked += 1;
            if walked % super::LEVELS == 0 {
                slices.charge().await;
            }
        }
        false
    }

    /// Asks `node` the widths it is recorded with, where the fast path can answer.
    #[cfg(debug_assertions)]
    fn assert_as_wide(&mut self, node: NodeKey) {
        let before = (self.state.widths_asked_alone, self.state.txn.spent_alone);
        let held: Vec<_> = (self.state.caches.observation(&node).iter())
            .flat_map(|obs| obs.questions.iter())
            .filter_map(|q| match q {
                ObservedEntry::Intrinsic(solver, held) => Some((*solver, held.clone())),
                _ => None,
            })
            .collect();
        for (solver, held) in held {
            let now = self.widths_alone(node, solver, held.input(), false);
            assert!(now.is_none_or(|now| held.agrees(now)), "{node:?} {now:?}");
        }
        (self.state.widths_asked_alone, self.state.txn.spent_alone) = before;
    }

    /// Whether the edits of this turn left a leaf the intrinsic widths that the boxes around it
    /// read. A minimum that is not in its memo was read by none, where no memo of its was dropped.
    /// The box above it can then be isolated too: one beside it whose widths changed has queued
    /// that box, and the leaf is not isolated below a queued box.
    fn keeps_widths(&mut self, node: NodeKey) -> bool {
        let (memos, tree) = (&mut self.state.leaf_memos, &self.tree);
        let accepted = self
            .state
            .caches
            .observation(&node)
            .and_then(|o| o.accepted());
        let (Some(&old), Some(accepted)) = (memos.get(&node), accepted) else {
            return false;
        };
        if self.state.txn.other_dirty
            || old.epoch == tree.epoch(node)
            || old.epoch != self.state.arena.with(accepted, |f| f.key.1)
            || old.max_w == crate::NO_LEAF_UNIT
        {
            return false;
        }
        let Some(source) = tree.measured_leaf(node) else {
            return false;
        };
        if old.min_w == crate::NO_LEAF_UNIT && old.epoch < self.state.memos_from {
            return false;
        }
        if old.min_w == crate::NO_LEAF_UNIT {
            let new = crate::measure_leaf_natural(tree, node, source.as_ref(), old.env, memos);
            matches!(new, Ok(Some((_, max, height, _)))
                if [max.raw(), height.raw()] == [old.max_w, old.nat_h])
        } else {
            // Below zero, a leaf is asked for both.
            let every = LayoutUnit::from_raw(-1);
            crate::measure_leaf_over(tree, node, source.as_ref(), old.env, every, memos)
                .is_some_and(|(min, max)| [min.raw(), max.raw()] == [old.min_w, old.max_w])
                && memos.get(&node).is_some_and(|new| new.nat_h == old.nat_h)
        }
    }

    /// Whether each positioned box of that walk still has the containing block that asked for it.
    /// Where it moved, itself or with a box around it, another one can ask it, and compares it
    /// with none of its layouts.
    async fn contained(&self, mut node: NodeKey, slices: &LayoutCheckpoints) -> bool {
        let mut walked = 0;
        let asker = |node| self.state.caches.observation(&node)?.parent();
        while let Some(above) = asker(node) {
            let position = self.tree.style(node).position;
            let positioned = matches!(position, Position::Absolute | Position::Fixed);
            let mut next = self.tree.parent(node);
            while positioned && next != Some(above) {
                let Some(between) = next else { return false };
                if self.tree.style(between).contains_positioned(position) {
                    return false;
                }
                next = self.tree.parent(between);
                walked += 1;
                if walked % super::LEVELS == 0 {
                    slices.charge().await;
                }
            }
            node = above;
            walked += 1;
            if walked % super::LEVELS == 0 {
                slices.charge().await;
            }
        }
        true
    }

    /// The box to lay out again for a change of `node`: the one that asked it or, since a turn
    /// that moves boxes may have taken `node` from it, the one that will ask it now.
    pub(super) async fn asker(&self, node: NodeKey, slices: &LayoutCheckpoints) -> Option<NodeKey> {
        let asked_by = (self.state.caches.observation(&node)).and_then(ObservedNode::parent);
        if asked_by.is_some() && !self.state.txn.moved {
            return asked_by;
        }
        let position = self.tree.style(node).position;
        let positioned = matches!(position, Position::Absolute | Position::Fixed);
        let mut above = self.tree.parent(node)?;
        while positioned && !self.tree.style(above).contains_positioned(position) {
            slices.charge().await;
            let Some(next) = self.tree.parent(above) else {
                break;
            };
            above = next;
        }
        Some(above)
    }

    /// One level of the walk: the box above `node`, its record and whether it gave several
    /// layouts, where `node` last ran when the accepted run of that box asked it. `Err`
    /// is the walk's answer where it ends.
    fn asked_above<'a>(
        &'a self,
        (node, obs, several): (NodeKey, &'a ObservedNode, bool),
        isolating: bool,
    ) -> Result<(NodeKey, &'a ObservedNode, bool), bool> {
        let Some(parent) = obs.parent() else {
            return Err(self.state.accepted_roots.contains_key(&node));
        };
        let Some(above) = self.state.caches.observation(&parent) else {
            return Err(false);
        };
        if !self.tree.contains(parent)
            || (self.tree.epoch(parent) != obs.parent_epoch
                && !(obs.parent_run != 0
                    && above.accepted().is_some_and(|id| {
                        self.state.arena.with(id, |f| f.key.1) == self.tree.epoch(parent)
                    })))
            || above.run_serial != obs.parent_run
            || isolating && (!obs.missed.nothing_but_height() || above.mixed())
        {
            return Err(false);
        }
        let above_several = above.several_layouts();
        if isolating && (several || above_several) && !self.placed(node, obs, parent, above) {
            return Err(false);
        }
        #[cfg(debug_assertions)]
        assert!(
            !isolating || !self.state.places_another(node, obs, above),
            "{parent:?} has not placed {node:?} as its record says"
        );
        Ok((parent, above, above_several))
    }

    /// Whether the accepted layout of `node` answers a recorded question, and is the one
    /// its parent's accepted layout holds. Its last answer may be another where either box
    /// gave several.
    fn placed(
        &self,
        node: NodeKey,
        obs: &ObservedNode,
        parent: NodeKey,
        above: &ObservedNode,
    ) -> bool {
        let (Some(layout), Some(list)) = (obs.accepted(), above.accepted()) else {
            return false;
        };
        let answers = |e: &super::ObservedEntry| matches!(e, super::ObservedEntry::Box(CacheKind::Layout, .., id) if *id == layout);
        if !obs.questions.iter().any(answers) {
            return false;
        }
        let Some(at) = self
            .tree
            .child_index(node)
            .filter(|_| self.tree.parent(node) == Some(parent))
        else {
            return false;
        };
        let live = self
            .state
            .patched_live
            .get(&node)
            .is_some_and(|p| p.0 == layout);
        let arena = &self.state.arena;
        let slot = arena.with(list, |f| {
            // Hidden boxes before it are not in the list.
            (0..=at.min(f.children.len()))
                .rev()
                .take(SLOTS)
                .filter_map(|i| f.children.get(i))
                .map(|c| c.fragment)
                .find(|&c| arena.with(c, |f| f.node) == node)
        });
        // A text that kept its size is not in `patched_live`: it is placed where its last
        // answer to the same question was.
        let same_question = |held| {
            self.tree.has_measured_leaf(node)
                && arena.with_pair(held, layout, |a, b| a.key.0 == b.key.0)
        };
        slot.is_some_and(|held| held == layout || live || same_question(held))
    }

    /// Before an edit hides `node` or moves it to another parent: each containing block that
    /// may have laid out `node`, or a positioned box inside it, can lose that box. A box that
    /// is still shown needs no mark when its containing block changes: the new one asks it.
    pub(super) fn leaves_containing_blocks(&mut self, node: NodeKey) {
        let mut at = Some(node);
        while let Some(key) = at {
            at = self.tree.parent(key);
            let style = self.tree.style(key);
            let last = style.contains_fixed && key != node;
            if (at.is_none() || style.contains_positioned(Position::Absolute))
                && self.state.caches.observation(&key).is_some()
            {
                self.state.save_observed_for_txn(key);
                self.state.caches.observation_mut(&key).unwrap().set_left();
            }
            if last {
                break;
            }
        }
    }

    // The tree parent a box moves away from asks it no more. A containing block above
    // that parent can: it asks a positioned descendant directly, wherever that moves inside it.
    pub(super) fn forget_parent_run(&mut self, node: NodeKey, old_parent: Option<NodeKey>) {
        let obs = self.state.caches.observation(&node);
        if obs.is_some_and(|obs| obs.parent() == old_parent) {
            self.state.save_observed_for_txn(node);
            let obs = self.state.caches.observation_mut(&node).unwrap();
            obs.set_parent(None);
            obs.parent_run = 0;
        }
    }

    /// The first measured leaf adds the available block size to each ancestor's
    /// canonical space. Recover the full offer from the nearest unchanged parent.
    pub(crate) fn changed_leaf_membership(&mut self, mut child: NodeKey, added: bool) {
        while let Some(p) = self.tree.parent(child) {
            self.child_changed(child);
            self.touch_local_with_undo(p);
            self.state.txn.mark_dirty(p);
            if self.tree.deps(p).available_block != u32::from(added) {
                break;
            }
            child = p;
        }
    }

    pub(crate) fn child_changed(&mut self, child: NodeKey) {
        if self.state.bookmarks.is_empty() || !self.tree.contains(child) {
            return;
        }
        if let Some(parent) = self.tree.parent(child) {
            if self.state.bookmarks.may_hold(&parent) {
                self.mark_changed(parent, child);
            }
        }
    }
    /// Apart, so that the many boxes without a bookmark save no registers for it.
    #[inline(never)]
    fn mark_changed(&mut self, parent: NodeKey, child: NodeKey) {
        if let Some(mark) = self.state.bookmarks.get_mut(&parent) {
            let i = self.tree.child_index(child).unwrap();
            mark.changed(i, i + 1);
        }
    }
}

impl crate::job::JobState {
    /// The work in progress, taken to be given up. A frame of it that waits was asked, and
    /// what its box saved is used once: its bookmark is consumed as its entry would.
    pub(crate) fn abandoned(&mut self) -> Option<Box<crate::job::Work>> {
        let mut work = self.current.take()?;
        if work.resuming.get_mut().is_some() {
            let node = work.stack.last().expect("a frame that waits").node;
            self.bookmarks.remove(&self.arena, &node);
        }
        Some(work)
    }
}

#[cfg(test)]
#[path = "children_tests.rs"]
mod tests;
