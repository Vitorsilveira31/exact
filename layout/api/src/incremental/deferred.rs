//! An unbounded first layout skips observations below the root. The root settles
//! before an edit by laying out again in steps that record each answer.
//! A resize keeps what it would record until the next edit of a box below the root
//! (LLP 1186.006).
use super::*;
use crate::job::{Asking, ColdObs, JobState, MeasuredBy, Shared};
use crate::no_std_collections::{HashMap, HashSet};
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use core::num::NonZeroU64;
use core::ops::Range;
use exact_sort::SmallSort;

#[derive(Default)]
pub(crate) struct Deferred {
    /// Roots whose accepted layout recorded nothing below them.
    pub(crate) roots: Vec<NodeKey>,
    /// The root being laid out, where nothing below it changed: its cold pass waits.
    pub(crate) collecting: Option<NodeKey>,
    /// A root is being laid out where nothing below it changed, also once its pass records.
    pub(crate) resizes: bool,
    /// A box is handed over by a pass that waits, and its own runs record at once.
    pub(crate) beside_waiting: bool,
    /// While a resize that waited is recorded: the last run that its records can know of. What a
    /// later one asked was recorded at once, and stays.
    pub(crate) known: Option<u64>,
    pub(crate) edits: Edits,
    /// The root that settles: its pass takes nothing from the layout it replaces.
    pub(crate) settling: Option<NodeKey>,
    /// The boxes that the fast path declined in the first layout of a root that has not settled,
    /// some more than once.
    declined: Vec<NodeKey>,
    /// While a root settles, for each of those and for each box around one: the first declined box
    /// at or below it.
    framed: HashMap<NodeKey, NodeKey>,
    /// Resizes not recorded yet: one a root, and one more that the open turn made.
    pub(crate) waiting: Vec<Resize>,
    /// Which records of the last of them an edit left waiting, until the next resize.
    unwritten: Option<Box<Unwritten>>,
}

/// The turns with an edit since the last resize, and those between that resize and one before.
/// They choose between two ways to the same boxes, so a rollback leaves them.
#[derive(Default)]
pub(crate) struct Edits([u8; 2]);
impl Edits {
    pub(crate) fn count(&mut self, resize: bool) {
        let [since, before] = &mut self.0;
        if !resize {
            *since = since.saturating_add(1);
        } else if *since > 0 {
            (*before, *since) = (*since, 0);
        }
    }
    /// Whether edits and resizes take turns. The next resize then replaces what this edit records,
    /// before another edit can use it.
    pub(crate) fn alternate(&self) -> bool {
        self.0 == [1, 1]
    }
}

/// What the last layout of a root at a new size asked of each box.
pub(crate) struct Resize {
    pub(crate) root: NodeKey,
    /// The layout the last pass gave the root. It holds the fragments of the records that
    /// do not hold their own.
    pub(crate) layout: FragmentId,
    /// Of earlier passes, those below a layout that the last pass reused.
    pub(crate) below: Vec<ColdObs>,
    /// Of the last pass.
    pub(crate) records: Vec<ColdObs>,
    /// The layouts that the last pass reused of those the pass before it can have made or reused,
    /// each with the place of its record. What `below` holds is below these. A `Vec` would make
    /// `Resize` larger than 128 bytes, and each move of it a call.
    reused: Box<[(FragmentId, usize)]>,
    /// The last pass counted its runs on from the start to the end.
    pub(crate) runs: Range<u64>,
    /// Its layouts that measured a box, if it handed one over. Otherwise an edit goes on past only
    /// a few boxes, which costs less than joining the runs.
    pub(crate) measured: Option<Vec<MeasuredBy>>,
    /// A rollback drops it.
    pub(crate) of_turn: bool,
    /// Whether an edit has written some of the records.
    edited: bool,
    /// The resize before this one, if an edit has written only some of its records. The next edit
    /// takes from it what `replace_records` keeps.
    earlier: Option<Box<Resize>>,
}

/// The records of a resize that still wait, by the box that asked.
#[derive(Default)]
struct Unwritten {
    /// The last record of a box, by its index, and of each record the one before it of the same
    /// box: a place in `Resize::records()` counted from one.
    last: Vec<u32>,
    before: Vec<u32>,
    /// How many records wait about a box, by its index.
    about: Vec<u32>,
    left: usize,
}

impl Unwritten {
    fn new(resize: &Resize) -> Self {
        let [mut last, mut about] = [Vec::new(), Vec::new()];
        let mut before = Vec::with_capacity(resize.below.len() + resize.records.len());
        let mut left = 0;
        for list in [&resize.below, &resize.records] {
            for rec in list {
                if rec.is_written() {
                    before.push(0);
                    continue;
                }
                let [asker, child] = [rec.parent, rec.child].map(|node| node.index as usize);
                let boxes = asker.max(child) + 1;
                if last.len() < boxes {
                    last.resize(boxes, 0);
                    about.resize(boxes, 0);
                }
                before.push(last[asker]);
                last[asker] = before.len() as u32;
                about[child] += 1;
                left += 1;
            }
        }
        Self {
            last,
            before,
            about,
            left,
        }
    }

    /// Takes out the records that `asker` asked, in order.
    fn take(&mut self, asker: NodeKey, taken: &mut Vec<u32>) {
        let Some(last) = self.last.get_mut(asker.index as usize) else {
            return;
        };
        let from = taken.len();
        let mut at = core::mem::take(last);
        while at != 0 {
            taken.push(at - 1);
            at = self.before[at as usize - 1];
        }
        taken[from..].reverse();
    }
}

impl Resize {
    /// Every record. A box's answer comes after what it asked.
    pub(crate) fn records(&self) -> impl Iterator<Item = &ColdObs> {
        self.below.iter().chain(&self.records)
    }

    /// Every box whose cache a layout of these passes can be in, some of them more than once. An
    /// unchanged box may have no record of its own, though what it asked has.
    fn boxes(&self) -> impl Iterator<Item = NodeKey> + '_ {
        self.records().flat_map(|rec| [rec.parent, rec.child])
    }

    pub(super) fn release(&self, arena: &FragmentArena) {
        debug_assert!(self.earlier.is_none());
        arena.release(self.layout);
        for rec in self.records().filter(|rec| rec.held) {
            arena.release(rec.fragment);
        }
    }
}

/// A set of runs, most of them of one pass, which numbered its own from after `base` on.
struct Runs {
    base: u64,
    new: Vec<bool>,
    /// A box laid out again in the space of its last layout keeps that run's number.
    old: HashSet<u64>,
}

impl Runs {
    fn insert(&mut self, run: u64) {
        if run > self.base {
            self.new[(run - self.base - 1) as usize] = true;
        } else {
            self.old.insert(run);
        }
    }

    fn contains(&self, run: u64) -> bool {
        if run > self.base {
            self.new[(run - self.base - 1) as usize]
        } else {
            self.old.contains(&run)
        }
    }
}

impl Deferred {
    /// Whether this pass follows one not recorded yet. It then asks as if nothing were
    /// recorded, so what it records is complete.
    #[inline]
    pub(crate) fn over_waiting(&self) -> bool {
        self.collecting.is_some() && !self.waiting.is_empty()
    }

    /// The fast path declined `node` in a layout that records nothing. A layout outside a turn
    /// leaves no root to settle.
    pub(crate) fn note_declined(&mut self, node: NodeKey) {
        if !self.roots.is_empty() {
            self.declined.push(node);
        }
    }

    /// Whether this pass follows one of its root with no edit between. It starts from the
    /// last pass's layout, which holds nothing that a boundary replaced.
    pub(crate) fn follows(&self) -> bool {
        (self.collecting).is_some_and(|root| {
            let last = self.waiting.iter().find(|r| r.root == root);
            last.is_some_and(|last| !last.edited)
        })
    }

    /// Whether an edit has written some records of a resize and left others.
    #[inline]
    pub(crate) fn part_written(&self) -> bool {
        self.unwritten.is_some()
    }

    /// Whether the record of `node` is older than one that an edit has left waiting.
    #[inline]
    pub(crate) fn waits(&self, node: NodeKey) -> bool {
        let left = |u: &Unwritten| u.about.get(node.index as usize).is_some_and(|&n| n != 0);
        self.unwritten.as_deref().is_some_and(left)
    }

    /// Every resize whose records are held.
    pub(super) fn held(&self) -> impl Iterator<Item = &Resize> {
        let waiting = self.waiting.iter();
        waiting.flat_map(|resize| core::iter::once(resize).chain(resize.earlier.as_deref()))
    }

    /// Drops one waiting record, or a resize that has none left. Returns whether one waited.
    pub(crate) fn retire_waiting(&mut self, arena: &FragmentArena) -> bool {
        let Some(resize) = self.waiting.last_mut() else {
            return false;
        };
        if let Some(rec) = resize.records.pop().or_else(|| resize.below.pop()) {
            if rec.held {
                arena.release(rec.fragment);
            }
        } else {
            arena.release(resize.layout);
            self.unwritten = None;
            let earlier = self.waiting.pop().and_then(|resize| resize.earlier);
            self.waiting.extend(earlier.map(|earlier| *earlier));
        }
        true
    }
}

impl JobState {
    /// Before a resize. It records every box anew, so the marks of what waits are not needed.
    pub(super) fn end_part_written(&mut self) {
        if self.deferred.unwritten.take().is_some() {
            #[cfg(debug_assertions)]
            for resize in &self.deferred.waiting {
                for rec in resize.records().filter(|rec| !rec.is_written()) {
                    self.caches.mark_waiting(&rec.child, false);
                }
            }
        }
    }

    /// Whether `node` is laid out in a frame untried, as its root settles: the first declined box at
    /// or below it has no answer yet, and the fast path hands over none there. The boxes down to
    /// that one get the marks that a try would leave, so none of them is tried for the same kind of
    /// question. Once the answer is there, the fast path can take a box around it.
    pub(crate) fn settles_in_frame(
        &self,
        tree: &dyn LayoutTree,
        node: NodeKey,
        marks: &mut NodeMarks,
    ) -> bool {
        let Some(&declined) = self.deferred.framed.get(&node) else {
            return false;
        };
        let answered = self.is_laid_out(declined);
        let mut around = Some(declined).filter(|_| !answered);
        while let Some(at) = around {
            marks.insert(at);
            around = tree.parent(at).filter(|_| at != node);
        }
        !answered
    }

    /// Whether the box around `node` holds a layout of it, or has recorded that it asked for one.
    fn is_laid_out(&self, node: NodeKey) -> bool {
        self.caches.observation(&node).is_some_and(|obs| {
            let mut asked = obs.questions.iter();
            obs.accepted().is_some() || asked.any(|q| matches!(q, ObservedEntry::Box(..)))
        })
    }

    /// Whether the pass that settled `root` laid out each declined box in it, but those that the
    /// turn hid after its first layout.
    fn settled_all(&self, tree: &dyn LayoutTree, root: NodeKey) -> bool {
        self.deferred.framed.iter().all(|(&node, &declined)| {
            let mut at = Some(node).filter(|_| node == declined);
            while let Some(shown) = at.filter(|&at| at != root) {
                at = tree.parent(shown);
                if tree.style(shown).display == Display::None {
                    at = None;
                }
            }
            at.is_none() || node == root || self.is_laid_out(node)
        })
    }

    /// Drops the resizes of a turn that rolls back, and the layouts that their passes left in
    /// caches. An edit that keeps a text's size changes no epoch above it, so these would stand.
    pub(super) fn drop_resizes_of_turn(&mut self) {
        let waiting = &mut self.deferred.waiting;
        while let Some(i) = waiting.iter().position(|resize| resize.of_turn) {
            let resize = waiting.swap_remove(i);
            for node in resize.boxes() {
                if let Some(cache) = self.caches.get_mut(&node) {
                    cache.forget_from(self.txn.first_made);
                }
            }
            resize.release(&self.arena);
        }
    }

    /// Notes the boxes of a resize of this turn whose records go before the turn ends, also where
    /// they are applied: a box whose question was answered before then saves nothing.
    fn note_boxes(&mut self, resize: &Resize) {
        for node in resize.boxes() {
            self.txn.note_cached(node);
        }
    }

    pub(super) fn drop_answers(&mut self, key: NodeKey) {
        if let Some(cache) = self.caches.get_mut(&key) {
            cache.evict_older_epochs(Epoch(u64::MAX));
        }
    }

    /// Puts `newer`, the root's next pass, in the place of `older`. A layout that `newer`
    /// reused keeps the run that made it and the records below it. Returns the room of
    /// `older`'s records.
    fn replace_records(&self, mut older: Resize, newer: &mut Resize) -> Vec<ColdObs> {
        let made = older.records().filter(|rec| rec.child_run.is_some());
        let first = made.map(|rec| rec.fragment).min();
        let mut runs = HashSet::new();
        // The records in `newer` of layouts that `older` can have made, by the layout.
        let mut reused = Vec::new();
        for (i, rec) in newer.records().enumerate() {
            if rec.child_run.is_none() && first.is_some_and(|first| rec.fragment >= first) {
                reused.push((rec.fragment, i));
                if older.edited {
                    // What an edit has recorded names its run in the record of the box only.
                    let obs = self.caches.observation(&rec.child);
                    let same =
                        |obs: &&ObservedNode| obs.accepted() == Some(rec.fragment) && !obs.mixed();
                    runs.extend(obs.filter(same).map(|obs| obs.run_serial));
                }
            }
        }
        if reused.is_empty() {
            older.release(&self.arena);
            return older.records;
        }
        // The two passes kept the same layouts, so the records below them are the same.
        if *reused == *older.reused && newer.below.is_empty() {
            for &(fragment, i) in &reused {
                debug_assert_eq!(older.records[i].fragment, fragment);
                // One that an edit has written names no run.
                newer.records[i].child_run = older.records[i].child_run;
            }
            for rec in older.records.iter().filter(|rec| rec.held) {
                self.arena.release(rec.fragment);
            }
            self.arena.release(older.layout);
            if older.edited {
                older.below.retain(|rec| !rec.is_written());
            }
            newer.below = older.below;
            newer.reused = older.reused;
            return older.records;
        }
        // With records from another pass below it, no single pass before it kept all of them.
        if newer.below.is_empty() {
            newer.reused = reused.as_slice().into();
        }
        reused.small_sort();
        // Both lists are nearly in the order the layouts were made in, so the next one asked
        // for mostly stands just before the last.
        let mut end = reused.len();
        let mut reuse_of = |fragment: FragmentId| {
            if reused.get(end).is_some_and(|next| next.0 <= fragment) {
                end = reused.partition_point(|entry| entry.0 <= fragment);
            }
            while end > 0 && reused[end - 1].0 > fragment {
                end -= 1;
            }
            let entry = reused[..end].last().filter(|entry| entry.0 == fragment)?;
            Some(entry.1)
        };
        self.arena.release(older.layout);
        // The run of the last record, and whether it is kept.
        let mut last = (0, false);
        // A box's answer is recorded after what it asked.
        let mut keeps = |rec: &ColdObs| {
            if let Some((run, i)) = rec
                .child_run
                .and_then(|run| Some((run, reuse_of(rec.fragment)?)))
            {
                let at = i.checked_sub(newer.below.len());
                let reuse = at.map_or_else(|| &mut newer.below[i], |i| &mut newer.records[i]);
                // A general frame in `newer` can have recorded the layout as it found it again. It
                // names no run then, or this one.
                debug_assert!(
                    self.caches.observation(&rec.child).is_none_or(|obs| {
                        obs.accepted() != Some(rec.fragment)
                            || obs.mixed()
                            || obs.run_serial == run.get()
                    }),
                    "a layout of a waiting pass is recorded with another run"
                );
                // Without this the box counts as laid out by an unknown run, and an edit inside
                // it does not stop there.
                reuse.child_run = Some(run);
                runs.insert(run.get());
            }
            if rec.parent_run != last.0 {
                last = (rec.parent_run, runs.contains(&rec.parent_run));
            }
            if last.1 {
                runs.extend(rec.child_run.map(NonZeroU64::get));
            } else if rec.held {
                self.arena.release(rec.fragment);
            }
            last.1
        };
        let mut below = older.below;
        let from = below.len();
        below.extend(older.records.iter().rev().filter(|rec| keeps(rec)));
        below[from..].reverse();
        let mut stay = (below[..from].iter().rev().map(keeps)).collect::<Vec<_>>();
        if stay.contains(&false) {
            below.retain(|_| stay.pop().unwrap_or(true));
        }
        below.append(&mut newer.below);
        newer.below = below;
        older.records
    }

    /// Before the records of `resize` are read or replaced.
    fn take_earlier(&self, resize: &mut Resize) {
        if let Some(earlier) = resize.earlier.take() {
            self.replace_records(*earlier, resize);
        }
    }

    /// Keeps the records of a resize the turn made as the turn commits; whether there
    /// was one.
    pub(crate) fn keep_resize_of_turn(&mut self) -> bool {
        let waiting = &mut self.deferred.waiting;
        let Some(i) = waiting.iter().position(|r| r.of_turn) else {
            return false;
        };
        let mut resize = waiting.swap_remove(i);
        if let Some(i) = waiting.iter().position(|r| r.root == resize.root) {
            let mut older = waiting.swap_remove(i);
            self.take_earlier(&mut older);
            if older.edited {
                resize.earlier = Some(Box::new(older));
            } else {
                let mut room = self.replace_records(older, &mut resize);
                if let Some(work) = self.spare_work.as_mut().filter(|_| room.capacity() <= 64) {
                    room.clear();
                    work.cold_obs.records = room;
                }
            }
        }
        resize.of_turn = false;
        self.deferred.waiting.push(resize);
        true
    }
}

impl<T: LayoutTree> Asking<'_, T> {
    /// Keeps the records of the root's cold pass, its run `serial`, until the next edit
    /// below it. The pass numbered its runs from after `base` on. The root's layout holds the
    /// fragments of each run it consists of.
    pub(crate) fn keep_records(
        &mut self,
        root: NodeKey,
        (layout, serial): (FragmentId, u64),
        base: u64,
        (mut records, measured): (Vec<ColdObs>, Option<Vec<MeasuredBy>>),
    ) {
        let state = &mut *self.state;
        state.arena.retain(layout);
        // Zeroed memory costs more to ask for than to fill, short as the list is.
        let mut new = Vec::new();
        new.resize((state.pass_serial - base) as usize, false);
        let mut runs = Runs {
            base,
            new,
            old: HashSet::new(),
        };
        runs.insert(serial);
        let mut last = (0, false);
        // A box's answer is recorded after what it asked.
        for rec in records.iter_mut().rev() {
            if rec.parent_run != last.0 {
                last = (rec.parent_run, runs.contains(rec.parent_run));
            }
            if last.1 {
                if let Some(run) = rec.child_run {
                    runs.insert(run.get());
                }
                continue;
            }
            // The parent was laid out again. The next pass does not find what this run
            // asked in the parent's last layout, so the caches keep it.
            rec.held = true;
            state.arena.retain(rec.fragment);
            if rec.child_run.is_some() {
                let cache = state.caches.cache_for(&state.arena, rec.child);
                cache.store(rec.child_solver, CacheKind::Layout, rec.fragment);
            }
        }
        let mut resize = Resize {
            root,
            layout,
            below: Vec::new(),
            records,
            reused: Box::default(),
            runs: base..state.pass_serial,
            measured,
            of_turn: true,
            edited: false,
            earlier: None,
        };
        let waiting = &mut self.state.deferred.waiting;
        let same = |r: &Resize| r.of_turn && r.root == root;
        if let Some(i) = waiting.iter().position(same) {
            let older = waiting.swap_remove(i);
            self.state.note_boxes(&older);
            self.state.replace_records(older, &mut resize);
        }
        self.state.deferred.waiting.push(resize);
    }

    /// Before an edit of `node`: records what the boxes around it asked in a resize that waits. The
    /// records about other boxes wait on, for `write_asked_by`.
    pub(crate) fn write_around(&mut self, node: NodeKey) {
        // With fewer records than this, or half of them to write, writing all is cheaper.
        const FEW: usize = 64;
        let tree = self.tree;
        let around = || core::iter::successors(Some(node), |&at| tree.parent(at));
        let state = &mut *self.state;
        if !state.deferred.part_written() {
            let [resize] = &state.deferred.waiting[..] else {
                return self.apply_waiting();
            };
            let waits = resize.below.len() + resize.records.len();
            let mut asked = 0;
            // What stands since before a resize is forgotten from the root down.
            if resize.of_turn
                || state.txn.framed
                || state.stands_anew
                || resize.measured.is_some()
                || waits < FEW
                || around().any(|at| {
                    asked += tree.children(at).len();
                    asked * 2 >= waits
                })
            {
                return self.apply_waiting();
            }
            let mut resize = state.deferred.waiting.pop().unwrap();
            state.take_earlier(&mut resize);
            state.deferred.unwritten = Some(Box::new(Unwritten::new(&resize)));
            resize.edited = true;
            #[cfg(debug_assertions)]
            for rec in resize.records().filter(|rec| !rec.is_written()) {
                state.caches.mark_waiting(&rec.child, true);
            }
            state.deferred.waiting.push(resize);
        }
        self.write_asked_by(around());
    }

    /// Out of line, for the questions of an edit with nothing waiting.
    #[cold]
    #[inline(never)]
    pub(crate) fn write_asked_of(&mut self, asker: NodeKey) {
        self.write_asked_by([asker].into_iter());
    }

    /// Records what `askers` asked in a resize that an edit has recorded in part. An asker comes
    /// before the boxes around it: where both asked the same box, the outer one's record holds.
    /// A rollback of the open turn keeps these records, which are of an earlier one.
    pub(crate) fn write_asked_by(&mut self, askers: impl Iterator<Item = NodeKey>) {
        let state = &mut *self.state;
        let resize = state.deferred.waiting.last_mut().unwrap();
        let unwritten = state.deferred.unwritten.as_mut().unwrap();
        let mut taken = Vec::new();
        askers.for_each(|asker| unwritten.take(asker, &mut taken));
        if taken.is_empty() {
            return;
        }
        unwritten.left -= taken.len();
        let all_written = unwritten.left == 0;
        let earlier = resize.below.len();
        let [mut below, mut records] = [Vec::new(), Vec::with_capacity(taken.len())];
        for at in taken {
            let at = at as usize;
            let (rec, list) = match at.checked_sub(earlier) {
                Some(at) => (&mut resize.records[at], &mut records),
                None => (&mut resize.below[at], &mut below),
            };
            unwritten.about[rec.child.index as usize] -= 1;
            #[cfg(debug_assertions)]
            state.caches.mark_waiting(&rec.child, false);
            list.push(rec.take_written());
        }
        let Range { start, end } = resize.runs;
        let active = core::mem::replace(&mut state.txn.active, false);
        let before = core::mem::replace(&mut state.txn.run_before, start);
        state.deferred.known = Some(start);
        self.apply_records(&below, Shared(0, &[], &Default::default()), None);
        self.state.deferred.known = Some(end);
        self.apply_records(&records, Shared(start, &[], &Default::default()), None);
        let state = &mut *self.state;
        state.deferred.known = None;
        (state.txn.active, state.txn.run_before) = (active, before);
        for rec in below.iter().chain(&records).filter(|rec| rec.held) {
            state.arena.release(rec.fragment);
        }
        if all_written {
            state.deferred.unwritten = None;
            let resize = state.deferred.waiting.pop().unwrap();
            state.arena.release(resize.layout);
        }
    }

    /// Records the resizes that wait. Those of earlier turns are not the open turn's to
    /// undo, unless its frames have recorded already: a rollback then takes both back.
    pub(crate) fn apply_waiting(&mut self) {
        if self.state.deferred.waiting.is_empty() {
            return;
        }
        self.state.end_part_written();
        let mut waiting = core::mem::take(&mut self.state.deferred.waiting);
        for resize in &mut waiting {
            self.state.take_earlier(resize);
            if !resize.edited {
                continue;
            }
            resize.below.retain(|rec| !rec.is_written());
            resize.records.retain(|rec| !rec.is_written());
        }
        waiting.small_sort_by_key(|resize| resize.of_turn);
        let active = self.state.txn.active;
        let framed = active && self.state.txn.framed;
        for resize in waiting {
            self.state.txn.active = active && resize.of_turn || framed;
            if resize.of_turn {
                self.state.note_boxes(&resize);
            }
            let (runs, base) = (resize.runs.clone(), resize.runs.start);
            self.state.deferred.known = Some(base);
            self.apply_records(&resize.below, Shared(0, &[], &Default::default()), None);
            if core::mem::take(&mut self.state.stands_anew) {
                self.forget_standing(&resize);
            }
            // Where a box was measured before it was laid out, an edit in it stops only at a box
            // whose record holds what both asked.
            let measured = resize.measured.as_deref();
            let shared = measured.map(|by| self.shared_runs(&resize.records, runs, None, by));
            let (shared, joined) = shared.unwrap_or_default();
            let before = core::mem::replace(&mut self.state.txn.run_before, base);
            self.state.deferred.known = Some(resize.runs.end);
            self.apply_records(&resize.records, Shared(base, &shared, &joined), None);
            self.state.deferred.known = None;
            self.state.txn.run_before = before;
            #[cfg(debug_assertions)]
            self.state.assert_placed(&resize);
            if framed && !resize.of_turn {
                let undo = TxnUndo::Recorded(Box::new(resize));
                self.state.txn.undo.push(undo);
            } else {
                resize.release(&self.state.arena);
            }
        }
        self.state.txn.active = active;
    }
}

impl LayoutJob {
    /// Drops the answers cached at `node` and below. One cached without its questions below
    /// would stand in a recorded layout for one whose questions were recorded.
    pub(crate) fn drop_answers_below(&mut self, node: NodeKey) {
        let mut below = alloc::vec![node];
        while let Some(key) = below.pop() {
            self.state.drop_answers(key);
            self.state.drop_answers(key.anonymous_text());
            below.extend_from_slice(self.tree.children(key));
        }
    }

    /// Lays out again, recording, each root whose accepted layout recorded nothing
    /// below it, and accepts the result without a receipt: the geometry is the same.
    /// A host calls it between turns, as when idle after a first frame; a turn that
    /// begins first calls it (LLP 1186.006 D3).
    pub fn settle(&mut self) {
        let between = !self.state.txn.active && self.unfinished().is_none();
        if self.state.deferred.roots.is_empty() || !between {
            debug_assert!(!between || self.state.deferred.declined.is_empty());
            return;
        }
        self.state.placed.get_mut().clear();
        let mut framed = HashMap::new();
        for node in core::mem::take(&mut self.state.deferred.declined) {
            let mut around = Some(node);
            while let Some(at) = around.filter(|at| self.tree.contains(*at)) {
                if framed.contains_key(&at) {
                    break;
                }
                framed.insert(at, node);
                around = self.tree.parent(at);
            }
        }
        self.state.deferred.framed = framed;
        for node in core::mem::take(&mut self.state.deferred.roots) {
            let Some(&(space_id, solver, _)) = self.state.accepted_roots.get(&node) else {
                // Rolled back, or gone within its turn. The boxes it had may be anywhere.
                let boxes: Vec<_> = self.state.caches.nodes().map(|(key, _)| key).collect();
                for key in boxes {
                    self.state.drop_answers(key);
                }
                continue;
            };
            if !self.tree.contains(node) {
                continue;
            }
            self.drop_answers_below(node);
            let kind = QuestionKind::Layout(self.state.arena.space(space_id));
            let slices = LayoutCheckpoints::default();
            let mut counts = RevalidationResult::default();
            self.state.deferred.settling = Some(node);
            let answer = {
                let mut task = core::pin::pin!(self.run_isolated(
                    node,
                    solver,
                    kind,
                    None,
                    &slices,
                    &mut counts
                ));
                loop {
                    let mut budget = Budget::new(u32::MAX);
                    match slices.poll_whole(task.as_mut(), &mut budget) {
                        core::task::Poll::Ready(answer) => break Some(answer),
                        // Waiting on the host, as for a shaping reply: the next turn
                        // lays the root out whole instead.
                        core::task::Poll::Pending if budget.spent == 0 => break None,
                        core::task::Poll::Pending => {}
                    }
                }
            };
            self.state.deferred.settling = None;
            let Some(Ok(FrameAnswer::Layout(new_frag))) = answer else {
                self.cancel();
                continue;
            };
            // The run's reference to the new layout passes to the accepted roots.
            let Some(entry) = self.state.accepted_roots.get_mut(&node) else {
                unreachable!()
            };
            let old_frag = core::mem::replace(&mut entry.2, new_frag);
            if cfg!(debug_assertions) {
                // Where the solvers differ, the host would keep the first layout.
                let mut diff = ReceiptDiffJob::new(&self.state.arena, Some(old_frag), new_frag);
                let receipt = core::iter::repeat_with(|| diff.step(&mut Budget::new(u32::MAX)));
                let differs = receipt.flatten().next().unwrap().ops.into_iter().next();
                assert_eq!(
                    differs, None,
                    "a box of {node:?} has another layout than its host"
                );
            }
            if self.state.accepted == Some(old_frag) {
                self.state.arena.retain(new_frag);
                self.state.accepted = Some(new_frag);
                self.state.arena.release(old_frag);
            }
            self.state.arena.release(old_frag);
            self.record_root(node, solver, space_id, new_frag);
            debug_assert!(self.state.settled_all(&self.tree, node), "{node:?}");
        }
        // A box that no root asked for must not send a later pass to a frame.
        self.state.deferred.framed = HashMap::new();
        // The layouts it replaced, which no host holds.
        self.state.drain_releases(usize::MAX);
    }
}
