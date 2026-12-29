//! A static container's children have independent lexical scopes. Keep their
//! direct row counts and dependencies in declaration order. Mounted collections
//! hold the rows, so a clean site needs no second copy of its tree.
use super::*;
use crate::Directory;
use alloc::{boxed::Box, collections::BTreeSet};
use core::cell::OnceCell;

pub struct Subscriptions<V> {
    cells: Box<BTreeSet<usize>>,
    parts: Box<[Part<V>]>,
}

impl<V: Clone + Default> Subscriptions<V> {
    pub fn new(cells: BTreeSet<usize>, siblings: Option<Box<Siblings<V>>>) -> Self {
        Self {
            cells: Box::new(cells),
            parts: siblings
                .map_or_else(Vec::new, |s| s.parts)
                .into_boxed_slice(),
        }
    }

    pub fn reads_any(&self, changed: &BTreeSet<usize>) -> bool {
        !changed.is_disjoint(&self.cells)
    }

    /// Even an unread local must reach its owner for the next event.
    pub fn candidate(
        &self,
        changed: &BTreeSet<usize>,
        writes: &instances::LocalWrites<V>,
    ) -> Box<Siblings<V>> {
        Box::new(Siblings {
            parts: self.parts.to_vec(),
            changed: changed.clone(),
            writes: writes.keys().cloned().collect(),
            ..Siblings::default()
        })
    }

    /// A design change can replace bindings without a graph write.
    pub fn invalidate(&mut self) {
        self.parts = Box::default();
    }
}

impl<V> core::fmt::Debug for Subscriptions<V> {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        self.cells.fmt(f)
    }
}

/// Whether this build refreshes a list of plain leaves in place.
pub const REFRESHES: bool = cfg!(exact_list_refresh);

/// A list of plain leaves that is the only content of its part, as it last stood.
pub struct Leaves<V> {
    pub path: Box<str>,
    pub items: V,
    /// The bytes the list charged beyond the values bound to its rows.
    pub fixed: usize,
}

/// The values bound to the rows of such a list while its keys stand. The rows keep
/// their nodes and places.
pub struct Refreshed<V> {
    /// Each bound field and its place among a row's stored fields.
    fields: Vec<(usize, Field)>,
    /// A value for each of `fields`, row by row.
    values: Vec<V>,
    slots: OnceCell<Vec<SlotId>>,
}

impl<V> Refreshed<V> {
    pub fn new(fields: Vec<(usize, Field)>, values: Vec<V>) -> Self {
        Self {
            fields,
            values,
            slots: OnceCell::new(),
        }
    }

    /// The rows refreshed.
    pub fn len(&self) -> usize {
        self.slots.get().map_or(0, Vec::len)
    }

    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    pub fn bindings(&self) -> usize {
        self.values.len()
    }

    fn rows(&self) -> impl Iterator<Item = (SlotId, &[V])> {
        let slots = self.slots.get().map_or(&[][..], Vec::as_slice);
        let values = self.values.chunks_exact(self.fields.len().max(1));
        slots.iter().copied().zip(values)
    }

    /// Publish each value that differs from the one its row stores.
    pub(super) fn publish(
        &self,
        turn: &mut Turn<'_>,
        previous: &Instances<V>,
        same: Same<V>,
        publish: impl Fn(Field, &mut Turn<'_>, SlotId, Option<&V>) -> Result<(), CoreFault>,
    ) -> Result<(), CoreFault> {
        for (id, mut values) in self.rows() {
            let old = previous.fields(id);
            for run in self.fields.chunk_by(|a, b| a.1.styles() && b.1.styles()) {
                let now;
                (now, values) = values.split_at(run.len());
                let apply = |turn: &mut Turn<'_>| {
                    for (&(at, field), value) in run.iter().zip(now) {
                        let (_, held) = old.get(at).ok_or(CoreFault::InvalidPlan)?;
                        if !held.as_ref().is_some_and(|held| same(held, value)) {
                            publish(field, turn, id, Some(value))?;
                        }
                    }
                    Ok(())
                };
                if run[0].1.styles() {
                    turn.with_style_run(id, None, run.len(), apply)?;
                } else {
                    apply(turn)?;
                }
            }
        }
        Ok(())
    }

    /// Store the published values once the turn has committed.
    pub(in crate::keyed) fn install(self, stored: &mut Directory<Vec<(Field, Option<V>)>>)
    where
        V: Clone,
    {
        let mut values = self.values.into_iter();
        for id in self.slots.into_inner().unwrap_or_default() {
            let row = stored.get_mut(id.bits()).expect("a refreshed row's fields");
            for (&(at, _), value) in self.fields.iter().zip(&mut values) {
                row[at].1 = Some(value);
            }
        }
    }
}

#[derive(Default)]
pub struct Siblings<V> {
    parts: Vec<Part<V>>,
    /// The lists whose rows this pass refreshed, by their part's path.
    refreshed: Vec<(Rc<str>, Refreshed<V>)>,
    stack: Vec<Frame<V>>,
    // Empty child buffers live only for this pass, at most one per level.
    spare: Vec<Vec<Part<V>>>,
    changed: BTreeSet<usize>,
    writes: Vec<String>,
    disabled: bool,
    reused: usize,
}

struct Frame<V> {
    parents: Vec<Part<V>>,
    earlier: BTreeSet<usize>,
    prior_reuse: usize,
    start: (usize, usize, usize),
    flat: bool,
    volatile: bool,
}

#[derive(Clone, Default)]
pub(super) struct Part<V> {
    item: Option<V>,
    first_else: bool,
    path: Rc<str>,
    reads: Option<Rc<BTreeSet<usize>>>,
    children: Option<Rc<[Part<V>]>>,
    leaves: Option<Rc<Leaves<V>>>,
    bytes: usize,
    outer: usize,
    pub(super) rows: usize,
    old_rows: usize,
    pub(super) reuse: bool,
    partial: bool,
    flat: bool,
    volatile: bool,
}

impl<V> Part<V> {
    fn merge_reads(&self, reads: &mut BTreeSet<usize>) {
        match &self.reads {
            Some(own) if reads.is_empty() => reads.clone_from(own),
            Some(own) if !reads.is_superset(own) => reads.extend(own.iter().copied()),
            _ => {}
        }
    }

    #[inline]
    fn child_slice(&self) -> &[Self] {
        self.children.as_deref().unwrap_or(&[])
    }
}

/// Whether the site at `path` is the one at `part` or stands under it.
fn holds(part: &str, path: &str) -> bool {
    path.strip_prefix(part)
        .is_some_and(|rest| rest.is_empty() || rest.starts_with(['/', ':']))
}

/// On the path to a kept list, every site below its holding node appends
/// rows at the same depth, including each intervening condition.
fn is_child(node: &str, part: &str) -> bool {
    part.strip_prefix(node)
        .is_some_and(|rest| rest.starts_with('/'))
}

/// Edit the part of each level that holds `path`, from the outermost.
fn along<V: Clone>(parts: &mut [Part<V>], path: &str, edit: &mut impl FnMut(&mut Part<V>)) {
    let Some(part) = parts.iter_mut().find(|p| holds(&p.path, path)) else {
        return;
    };
    edit(part);
    if part.children.is_some() {
        let mut below = part.child_slice().to_vec();
        along(&mut below, path, edit);
        part.children = Some(below.into());
    }
}

/// Checks whether sorted `writes` contains `path` or any descendant (`path/...` or `path:...`).
fn has_write_under(writes: &[String], path: &str) -> bool {
    let start = writes.partition_point(|w| w.as_str() < path);
    let candidates = &writes[start..];
    let Some(first) = candidates.first().and_then(|w| w.strip_prefix(path)) else {
        return false;
    };
    if first.is_empty() || first.starts_with(['/', ':']) {
        return true;
    }
    // Neighboring names can share the whole prefix. Seek each delimiter
    // within that run instead of scanning every name before it.
    let suffix = |w: &String| w.strip_prefix(path)?.as_bytes().first().copied();
    [b'/', b':'].into_iter().any(|separator| {
        if first.as_bytes()[0] >= separator {
            return false;
        }
        let i = candidates.partition_point(|w| suffix(w).is_some_and(|b| b < separator));
        candidates.get(i).and_then(suffix) == Some(separator)
    })
}

impl<V: Clone + Default> Siblings<V> {
    /// Before the first row, the site has read just its subject and keys.
    pub fn can_select(&self, reads: &BTreeSet<usize>) -> bool {
        self.changed.is_disjoint(reads) && self.parts.first().is_some_and(|p| !p.volatile)
    }

    fn part(path: &str) -> Part<V> {
        Part {
            path: Rc::from(path),
            ..Part::default()
        }
    }

    /// A non-cell input or journal entry must be replayed on the next render.
    pub fn invalidate(&mut self) {
        if let Some(frame) = self.stack.last_mut() {
            frame.volatile = true;
        }
    }

    /// Whether no site can stand: none was rendered, or a new design left none.
    pub fn is_empty(&self) -> bool {
        self.parts.is_empty()
    }

    /// Leave the site that renders now no parts of its own: another owner keeps its rows.
    pub fn clear(&mut self) {
        self.parts.clear();
    }

    /// Whether every site stands: none reads a changed cell or holds a write.
    pub fn stand(&self) -> bool {
        !self.is_empty()
            && self.writes.is_empty()
            && (self.parts.iter())
                .all(|p| (p.reads.as_ref()).is_none_or(|r| self.changed.is_disjoint(r)))
    }

    /// Leave each write that `kept` refuses to the owner of the rows it is under.
    pub fn retain_writes(&mut self, kept: impl Fn(&str) -> bool) {
        self.writes.retain(|w| kept(w));
    }

    /// The bytes that every site charges.
    pub fn bytes(&self) -> usize {
        self.parts.iter().map(|p| p.bytes).sum()
    }

    /// Render the site at `path` again, and each that holds it, whatever they read.
    pub fn renew(&mut self, path: &str) {
        along(&mut self.parts, path, &mut |part| part.volatile = true);
    }

    /// Count `rows` more rows and `bytes` more bytes at the site `path`, whose rows are
    /// children of the node at `node`, since their owner changed them.
    pub fn count(&mut self, node: &str, path: &str, rows: isize, bytes: isize) {
        along(&mut self.parts, path, &mut |part| {
            part.bytes = part.bytes.wrapping_add_signed(bytes);
            if is_child(node, &part.path) {
                part.rows = part.rows.wrapping_add_signed(rows);
                part.old_rows = part.old_rows.wrapping_add_signed(rows);
            }
        });
    }

    /// How far this render moved the site at `path` among the children of the node at
    /// `node`, or `None` where it rendered the site again or no longer reaches it.
    pub fn moved(&self, node: &str, path: &str) -> Option<isize> {
        let mut parts = &self.parts[..];
        let mut moved = 0;
        loop {
            let at = parts.iter().position(|p| holds(&p.path, path))?;
            if is_child(node, &parts[at].path) {
                let rows = |p: &Part<V>| p.rows as isize - p.old_rows as isize;
                moved += parts[..at].iter().map(rows).sum::<isize>();
            }
            if parts[at].reuse {
                return Some(moved);
            }
            parts = parts[at].child_slice();
        }
    }

    /// How many rows of the node at `node` stand before the site at `path` and were not
    /// rendered with it, since their sites stand.
    pub fn standing_before(&self, node: &str, path: &str) -> usize {
        let mut parts = &self.parts[..];
        let mut before = 0;
        while let Some(at) = parts.iter().position(|p| holds(&p.path, path)) {
            if is_child(node, &parts[at].path) {
                let standing = spans(&parts[..at]).filter(|p| p.reuse);
                before += standing.map(|p| p.rows).sum::<usize>();
            }
            parts = parts[at].child_slice();
        }
        before
    }

    /// Render every part in the next pass. `false` when this one already did.
    pub fn renew_all(&mut self) -> bool {
        self.parts.clear();
        self.refreshed.clear();
        core::mem::take(&mut self.reused) != 0
    }

    /// Prepare a complete pass after one that failed part way. `reads` get back what the
    /// open frames set aside. `false` when the failed pass had already rendered every part.
    pub fn restart(&mut self, reads: &mut BTreeSet<usize>) -> bool {
        for mut frame in self.stack.drain(..) {
            reads.append(&mut frame.earlier);
        }
        self.disabled = true;
        self.renew_all()
    }

    /// Appending preserves every old index. A removal or reorder replaces
    /// the site so even frames that emitted no rows retire.
    pub fn occurrences(&mut self, paths: &[String], items: &[V], same: fn(&V, &V) -> bool) {
        if self.disabled {
            return;
        }
        if let Some(frame) = self.stack.last_mut() {
            frame.flat = true;
        }
        let matched = self.parts.len() <= paths.len()
            && self.parts.iter().zip(paths).all(|(p, key)| &*p.path == key);
        if !matched {
            self.parts.clear();
        }
        if self.parts.len() != paths.len() {
            let tail = &paths[self.parts.len()..];
            self.parts.reserve_exact(tail.len());
            self.parts.extend(tail.iter().map(|path| Self::part(path)));
        }
        for (part, item) in self.parts.iter_mut().zip(items) {
            if !part.item.as_ref().is_some_and(|old| same(old, item)) {
                // Descendants can capture this binding without reading a cell.
                // Keep the row span, but rebuild everything below it.
                part.children = None;
                part.item = Some(item.clone());
                part.volatile = true;
            }
        }
    }

    /// A match can take the same arm with a different value. Even a handler
    /// whose label is constant captures the value of its enclosing match.
    pub fn bind_match(&mut self, index: usize, item: Option<&V>, same: fn(&V, &V) -> bool) {
        let Some(frame) = self.stack.last_mut() else {
            return;
        };
        let binding = &mut frame.parents[index].item;
        if binding.is_some() != item.is_some()
            || binding.as_ref().zip(item).is_some_and(|(a, b)| !same(a, b))
        {
            self.parts.clear();
            *binding = item.cloned();
        }
    }

    /// A handler can capture an arm's locals without reading them for display.
    /// A write in a deeper frame invalidates only the child that owns it.
    pub fn enter_arm(&mut self, prefix: &str) {
        if let Some(frame) = self.stack.last_mut() {
            frame.flat = true;
        }
        let suffix = self.parts.first().and_then(|p| p.path.strip_prefix(prefix));
        let written = self.writes.binary_search_by(|w| w.as_str().cmp(prefix));
        if written.is_ok() || !suffix.is_some_and(|s| s.starts_with('/')) {
            self.parts.clear();
        }
    }

    pub fn guard_reads(&self, index: usize) -> Option<Rc<BTreeSet<usize>>> {
        let row = self.parts.get(index)?;
        let reads = row.reads.as_ref()?;
        (row.first_else && !row.volatile && !self.changed.is_disjoint(reads)).then(|| reads.clone())
    }

    pub fn begin(
        &mut self,
        index: usize,
        path: &str,
        reads: &mut BTreeSet<usize>,
        start: (usize, usize, usize),
        remaining: usize,
        guard_unchanged: bool,
        retain: impl FnOnce(usize) -> bool,
    ) -> Option<usize> {
        if self.disabled {
            return None;
        }
        let fresh = index == self.parts.len();
        if fresh {
            self.parts.push(Self::part(path));
        }
        let part = &mut self.parts[index];
        part.old_rows = part.rows;
        // A keyed prefix includes the full length-delimited identity.
        // Replay on overflow so the binding that exceeds the limit reports it.
        part.reuse = !fresh
            && !part.volatile
            && part.bytes <= remaining
            && (guard_unchanged
                || part
                    .reads
                    .as_ref()
                    .is_none_or(|r| self.changed.is_disjoint(r)))
            && !has_write_under(&self.writes, path)
            && retain(part.outer);
        if part.reuse {
            self.reused += 1;
            part.merge_reads(reads);
            return Some(part.bytes);
        }
        let mut children = self.spare.pop().unwrap_or_default();
        children.extend_from_slice(part.child_slice());
        self.stack.push(Frame {
            parents: core::mem::replace(&mut self.parts, children),
            earlier: core::mem::take(reads),
            prior_reuse: self.reused,
            start,
            flat: false,
            volatile: false,
        });
        None
    }

    pub fn finish(
        &mut self,
        index: usize,
        reads: &mut BTreeSet<usize>,
        end: (usize, usize, usize),
        first_else: bool,
    ) {
        let Some(frame) = self.stack.pop() else {
            return;
        };
        let mut children = core::mem::replace(&mut self.parts, frame.parents);
        let own_reads = core::mem::replace(reads, frame.earlier);
        let shared = (!own_reads.is_empty()).then(|| {
            let prior = self.parts[index].reads.as_ref();
            let prev = index
                .checked_sub(1)
                .and_then(|p| self.parts[p].reads.as_ref());
            prior
                .into_iter()
                .chain(prev)
                .find(|r| r.as_ref() == &own_reads)
                .cloned()
                .unwrap_or_else(|| Rc::new(own_reads))
        });
        let part = &mut self.parts[index];
        part.first_else = first_else;
        part.partial = self.reused > frame.prior_reuse;
        part.children = (!children.is_empty()).then(|| children.drain(..).collect());
        if children.capacity() != 0 {
            self.spare.push(children);
        }
        part.leaves = None;
        part.reads = shared;
        part.merge_reads(reads);
        part.flat = frame.flat;
        part.rows = if part.flat {
            part.child_slice().iter().map(|row| row.rows).sum()
        } else {
            end.0 - frame.start.0
        };
        part.bytes = end.1 - frame.start.1;
        part.outer = end.2 - frame.start.2;
        part.volatile = frame.volatile;
        if frame.volatile {
            self.invalidate();
        }
    }
}

impl<V> Siblings<V> {
    /// The list that filled the part now rendering, as its last render left it.
    pub fn leaves(&self, index: usize) -> Option<Rc<Leaves<V>>> {
        let frame = self.stack.last().filter(|_| !self.disabled)?;
        frame.parents.get(index)?.leaves.clone()
    }

    /// Keep the list that fills a finished part. If its rows were refreshed, the part
    /// has no nodes to place.
    pub fn hold(&mut self, index: usize, leaves: Leaves<V>, refreshed: Option<Refreshed<V>>) {
        let Some(part) = self.parts.get_mut(index).filter(|_| !self.disabled) else {
            return;
        };
        part.leaves = Some(Rc::new(leaves));
        if let Some(rows) = refreshed {
            part.children = None;
            part.rows = part.old_rows;
            part.reuse = true;
            self.reused += 1;
            self.refreshed.push((part.path.clone(), rows));
        }
    }

    pub(super) fn refreshed(&self) -> &[(Rc<str>, Refreshed<V>)] {
        &self.refreshed
    }

    pub fn take_refreshed(&mut self) -> Box<[Refreshed<V>]> {
        if !REFRESHES {
            return Box::default();
        }
        core::mem::take(&mut self.refreshed)
            .into_iter()
            .map(|(_, rows)| rows)
            .collect()
    }

    /// A partial render carries the previous region's frames outside replaced sites.
    #[inline]
    pub fn is_partial(&self) -> bool {
        self.reused != 0
    }

    pub(super) fn retained(&self) -> &[Part<V>] {
        if self.is_partial() {
            &self.parts
        } else {
            &[]
        }
    }
}

impl<V> Part<V> {
    pub(super) fn below(&self) -> &[Self] {
        // A complete replacement must also retire the old arm's bindings.
        if self.flat || !self.partial {
            &[]
        } else {
            self.child_slice()
        }
    }
}

/// A condition or keyed row appends its spans at this depth. Only a
/// mounted node moves us one level down the tree.
pub(super) fn spans<V>(mut parts: &[Part<V>]) -> impl Iterator<Item = &Part<V>> {
    // Keep the common case of one flat site and a following sibling inline.
    let mut next = None;
    let mut rest = Vec::new();
    core::iter::from_fn(move || loop {
        let Some((part, tail)) = parts.split_first() else {
            parts = next?;
            next = rest.pop();
            continue;
        };
        if !part.reuse && part.flat && part.partial {
            if !tail.is_empty() {
                if let Some(siblings) = next.replace(tail) {
                    rest.push(siblings);
                }
            }
            parts = part.child_slice();
        } else {
            parts = tail;
            return Some(part);
        }
    })
}

#[derive(Default)]
pub(super) struct Replaced {
    pub paths: Vec<String>,
    pub fields: Vec<SlotId>,
}

impl Replaced {
    /// A call can own local state even when it emits no mounted rows.
    pub(super) fn record<V>(&mut self, parts: &[Part<V>]) {
        self.paths.extend(
            spans(parts)
                .filter(|p| !p.reuse && p.below().is_empty())
                .map(|p| String::from(&*p.path)),
        );
    }

    /// Only rendered spans need new fields. A split static wrapper stays
    /// mounted, so leave its descendants to their own collection.
    pub(super) fn place<V: Clone>(
        &mut self,
        parts: &[Part<V>],
        turn: &mut Turn<'_>,
        parent: SlotId,
        nodes: &mut [Node<V>],
        refreshed: &[(Rc<str>, Refreshed<V>)],
        previous: &Instances<V>,
        text: fn(&V) -> &str,
    ) -> Result<Vec<SlotId>, CoreFault> {
        let current = turn.collection(parent).ok_or(CoreFault::InvalidPlan)?;
        let mut order = current.iter();
        let total = order.len();
        let (mut before, mut after) = (0usize, 0usize);
        let mut dropped = Vec::new();
        let mut positions = Vec::with_capacity(nodes.len());
        let mut at = self.fields.len();
        for part in spans(parts) {
            let consumed = total - order.len();
            let skip = before - consumed;
            if !part.reuse {
                let first = dropped.len();
                dropped.extend(order.by_ref().skip(skip).take(part.old_rows));
                if part.below().is_empty() && previous.has_fields() {
                    self.fields.extend_from_slice(&dropped[first..]);
                }
                for at in after..after + part.rows {
                    positions.push(u32::try_from(at).map_err(|_| CoreFault::IntegerOverflow)?);
                }
            } else if REFRESHES {
                let list = refreshed.iter().find(|(p, _)| Rc::ptr_eq(p, &part.path));
                if let Some((_, list)) = list {
                    let slots = order.by_ref().skip(skip).take(part.rows).collect();
                    _ = list.slots.set(slots);
                }
            }
            before += part.old_rows;
            after += part.rows;
        }
        if before != total || positions.len() != nodes.len() {
            return Err(CoreFault::InvalidPlan);
        }
        while at < self.fields.len() {
            if let Some(children) = turn.collection(self.fields[at]) {
                self.fields.extend(children.iter());
            }
            at += 1;
        }
        // A matching prefix kept its slots. Look up only the new tail.
        if replace_nodes(turn, parent, nodes, Some((&dropped, &positions)), text)? {
            dropped.truncate(positions.len());
        } else {
            dropped.clear();
        }
        let placed = turn.collection(parent).ok_or(CoreFault::InvalidPlan)?;
        for &at in &positions[dropped.len()..] {
            dropped.push(placed.order().select_logical(at)?);
        }
        Ok(dropped)
    }
}

#[cfg(test)]
#[path = "siblings_tests.rs"]
mod tests;
