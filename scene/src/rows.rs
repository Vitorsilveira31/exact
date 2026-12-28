//! Compact ordered storage for side-table rows keyed by `u64`.
//!
//! Each nonempty table starts with one sorted vector. Above 64 rows, binary search
//! first finds the block by its last key. A split or join shifts block descriptors
//! in the outer vector but moves rows only in the affected blocks.
//!
//! The algorithms decide on keys and positions alone. They are written once over
//! [`Blocks`], so that a row type adds only the loops over its own rows to an app.
use crate::sides::{in_runs_cursor, GoneSet, Texts};
use crate::{Header, Refusal, Removal, Revision, Side};
use alloc::{boxed::Box, string::String, sync::Arc, vec::Vec};
use core::fmt;
use core::ops::{Index, Range};
use serde::de::{MapAccess, Visitor};
use serde::{Deserialize, Deserializer, Serialize, Serializer};

/// The most rows in a block.
const CHUNK_CAP: usize = 64;
const MERGE_TRIGGER: usize = CHUNK_CAP / 3;
/// The fewest new rows for which a block is merged instead of shifted once for each.
const MERGE_ROWS: usize = 5;

type Pair<R> = (u64, (R, String));

/// The place of `key` in a block, or the one where it belongs.
#[inline]
fn search<R>(rows: &[Pair<R>], key: u64) -> Result<usize, usize> {
    match rows.last() {
        Some(last) if key <= last.0 => rows.binary_search_by_key(&key, |row| row.0),
        _ => Err(rows.len()),
    }
}

/// The outer keys and the place in memory of a block.
#[derive(Clone, Copy)]
pub(crate) struct Span {
    first: u64,
    last: u64,
    len: usize,
    address: *const (),
}

/// A table as a list of sorted blocks, without the type of its rows.
pub(crate) trait Blocks {
    fn blocks(&self) -> usize;
    fn span(&self, block: usize) -> Span;
    /// The first block that ends at `key` or after it, or the number of blocks.
    fn seek(&self, key: u64) -> usize;
    /// Drop the rows of a block that lie in the runs of keys from `run` on. Moves `run` past
    /// the runs that end in the block and returns how many rows went. All of them may.
    fn thin(&mut self, block: usize, runs: &[(u32, u32)], run: &mut usize) -> usize;
    /// Drop whole blocks.
    fn cut(&mut self, blocks: Range<usize>);
    /// Append the next block to this one.
    fn join(&mut self, block: usize);
}

/// Join small neighbours of the edited blocks `from..to`. Returns how many blocks went away.
#[inline(never)]
fn settle(table: &mut dyn Blocks, from: usize, mut to: usize, small: usize) -> usize {
    let (mut block, before) = (from.saturating_sub(1), to);
    while block < to && block + 1 < table.blocks() {
        let (left, right) = (table.span(block).len, table.span(block + 1).len);
        if left + right <= CHUNK_CAP && left.min(right) <= small {
            table.join(block);
            to -= 1;
        } else {
            block += 1;
        }
    }
    before - to
}

/// Drop the rows in the ascending `runs` of keys. A block inside one run leaves whole.
/// Returns the number of rows tested one by one, in blocks that several runs meet.
#[inline(never)]
fn retire(table: &mut dyn Blocks, runs: &[(u32, u32)]) -> usize {
    let (mut run, mut tested) = (0, 0);
    let small = if runs.len() == 1 { MERGE_TRIGGER } else { CHUNK_CAP };
    // The last stretch of edited blocks. The blocks between two of them stay as they are.
    let mut edited: Option<(usize, usize)> = None;
    while let Some(&(from, to)) = runs.get(run) {
        let (from, to) = (u64::from(from), u64::from(to));
        let mut block = table.seek(from);
        if block == table.blocks() {
            break;
        }
        let span = table.span(block);
        if to < span.first {
            while run < runs.len() && u64::from(runs[run].1) < span.first {
                run += 1;
            }
            continue;
        }
        let mut end = block + 1;
        let mut left = 0;
        if from <= span.first && span.last <= to {
            while end < table.blocks() && table.span(end).last <= to {
                end += 1;
            }
        } else {
            if runs.get(run + 1).is_some_and(|next| u64::from(next.0) <= span.last) {
                tested += span.len;
            }
            left = span.len - table.thin(block, runs, &mut run);
            if left == span.len {
                continue;
            }
        }
        if let Some((first, last)) = edited.take_if(|(_, last)| *last < block) {
            let gone = settle(table, first, last, small);
            (block, end) = (block - gone, end - gone);
        }
        if left == 0 {
            table.cut(block..end);
            end = block;
        }
        edited = Some((edited.map_or(block, |(first, _)| first), end));
    }
    if let Some((first, last)) = edited {
        settle(table, first, last, small);
    }
    tested
}

/// What a diff asks of the typed tables that it compares.
pub(crate) enum Step<'a> {
    /// Make room for the rows of these blocks, from this row of the first one.
    Reserve(Range<usize>, usize),
    /// Remove the rows of the old block from this place on.
    Leave(Place, &'a mut usize),
    /// Compare these two places until one of the blocks ends, and move them there. Without
    /// an old place, send the rest of the new block.
    Pair { old: Option<&'a mut Place>, new: &'a mut Place, run: &'a mut usize },
}

/// A block and a row in it.
#[derive(Clone, Copy)]
pub(crate) struct Place {
    pub block: usize,
    pub at: usize,
}

pub(crate) fn remove(revision: &mut Revision, key: u64, table: u32) {
    revision.removals.push(Removal { key, table });
    revision.header.tables |= Header::table_bit(table);
}

/// Encode what changed from `old` to `new`, both walked in key order. Rows whose keys lie
/// in the `wiped` runs left with their nodes: they need no removal, and are sent again
/// even when they are equal. Other blocks that both tables share are skipped.
#[inline(never)]
pub(crate) fn diff(
    old: &dyn Blocks,
    new: &dyn Blocks,
    wiped: &[(u32, u32)],
    revision: &mut Revision,
    send: &mut dyn FnMut(&mut Revision, Step<'_>) -> Refusal,
) -> Refusal {
    let (olds, news) = (old.blocks(), new.blocks());
    let (mut o, mut n) = (Place { block: 0, at: 0 }, Place { block: 0, at: 0 });
    let mut run = 0;
    while o.block < olds && n.block < news {
        let (held, next) = (old.span(o.block), new.span(n.block));
        if o.at == 0 && n.at == 0 {
            if held.last < next.first {
                send(revision, Step::Leave(o, &mut run))?;
                o.block += 1;
                continue;
            }
            if next.last < held.first {
                let mut end = n.block + 1;
                while end < news && new.span(end).last < held.first {
                    end += 1;
                }
                send_blocks(n.block..end, 0, revision, send)?;
                n.block = end;
                continue;
            }
            if held.address == next.address
                && !in_runs_cursor(wiped, &mut run, held.first)
                && wiped.get(run).is_none_or(|next| u64::from(next.0) > held.last)
            {
                o.block += 1;
                n.block += 1;
                continue;
            }
        }
        send(revision, Step::Pair { old: Some(&mut o), new: &mut n, run: &mut run })?;
        for (place, len) in [(&mut o, held.len), (&mut n, next.len)] {
            if place.at == len {
                *place = Place { block: place.block + 1, at: 0 };
            }
        }
    }
    while o.block < olds {
        send(revision, Step::Leave(o, &mut run))?;
        o = Place { block: o.block + 1, at: 0 };
    }
    send_blocks(n.block..news, n.at, revision, send)
}

/// Send every row of these blocks, from the row `at` of the first one.
fn send_blocks(
    blocks: Range<usize>,
    mut at: usize,
    revision: &mut Revision,
    send: &mut dyn FnMut(&mut Revision, Step<'_>) -> Refusal,
) -> Refusal {
    if blocks.is_empty() {
        return Ok(());
    }
    send(revision, Step::Reserve(blocks.clone(), at))?;
    for block in blocks {
        let new = &mut Place { block, at };
        send(revision, Step::Pair { old: None, new, run: &mut 0 })?;
        at = 0;
    }
    Ok(())
}

#[derive(Clone)]
enum ChunkBuf<R> {
    /// Single-allocation, zero-slack immutable block shared across clones.
    Frozen(Arc<[Pair<R>]>),
    /// Mutable block used while incrementally growing/editing via single-key operations.
    Live(Arc<Vec<Pair<R>>>),
}

#[derive(Clone)]
struct Chunk<R> {
    max_key: u64,
    entries: ChunkBuf<R>,
}

impl<R> Chunk<R> {
    #[inline]
    fn from_drain(rows: &mut Vec<Pair<R>>) -> Self {
        let max_key = rows[rows.len() - 1].0;
        Self { max_key, entries: ChunkBuf::Frozen(Arc::from_iter(rows.drain(..))) }
    }

    #[inline]
    fn new_live(max_key: u64, entries: Vec<Pair<R>>) -> Self {
        Self { max_key, entries: ChunkBuf::Live(Arc::new(entries)) }
    }

    #[inline]
    fn as_slice(&self) -> &[Pair<R>] {
        match &self.entries {
            ChunkBuf::Frozen(s) => s,
            ChunkBuf::Live(v) => v,
        }
    }

    #[inline]
    fn len(&self) -> usize {
        self.as_slice().len()
    }

    #[inline]
    fn ptr_eq(&self, other: &Self) -> bool {
        core::ptr::eq(self.as_slice(), other.as_slice())
    }

    #[inline]
    fn slice_mut(&mut self) -> &mut [Pair<R>]
    where
        R: Clone,
    {
        match &mut self.entries {
            ChunkBuf::Frozen(s) => Arc::make_mut(s),
            ChunkBuf::Live(v) => Arc::make_mut(v).as_mut_slice(),
        }
    }

    #[inline(never)]
    fn entries_mut(&mut self) -> &mut Vec<Pair<R>>
    where
        R: Clone,
    {
        if let ChunkBuf::Frozen(s) = &mut self.entries {
            let mut entries = Vec::with_capacity(s.len());
            // A unique slice owns its strings, even though its length cannot change.
            if let Some(slice) = Arc::get_mut(s) {
                entries.extend(
                    slice
                        .iter_mut()
                        .map(|(k, (row, text))| (*k, (row.clone(), core::mem::take(text)))),
                );
            } else {
                entries.extend_from_slice(s);
            }
            self.entries = ChunkBuf::Live(Arc::new(entries));
        }
        match &mut self.entries {
            ChunkBuf::Live(v) => Arc::make_mut(v),
            ChunkBuf::Frozen(_) => unreachable!(),
        }
    }

    #[inline(never)]
    fn freeze_if_full(&mut self) {
        if let ChunkBuf::Live(v) = &mut self.entries {
            if v.len() == CHUNK_CAP {
                if let Some(vec) = Arc::get_mut(v) {
                    self.entries = ChunkBuf::Frozen(Arc::from_iter(vec.drain(..)));
                }
            }
        }
    }
}

#[inline(never)]
fn shrink_entries<R>(v: &mut Vec<Pair<R>>) {
    if v.capacity() > 16 && v.len().saturating_mul(2) < v.capacity() {
        v.shrink_to(v.len().max(4));
    }
}

#[derive(Clone)]
struct Chunked<R> {
    len: usize,
    chunks: Vec<Chunk<R>>,
}

impl<R> Chunked<R> {
    /// The first block that ends at `key` or after it, or the number of blocks. Most rows
    /// arrive in ascending order, so the last block is asked first.
    #[inline]
    fn seek(&self, key: u64) -> usize {
        match self.chunks.last() {
            Some(last) if key <= last.max_key => self.chunks.partition_point(|ch| ch.max_key < key),
            _ => self.chunks.len(),
        }
    }

    /// Move the rows of a block from `at` on to a new block behind it.
    #[inline(never)]
    fn divide(&mut self, block: usize, at: usize)
    where
        R: Clone,
    {
        let ch = &mut self.chunks[block];
        let entries = ch.entries_mut();
        let right = entries.split_off(at);
        entries.shrink_to(CHUNK_CAP);
        let last = entries[at - 1].0;
        let right = Chunk::new_live(core::mem::replace(&mut ch.max_key, last), right);
        ch.freeze_if_full();
        self.chunks.insert(block + 1, right);
    }

    fn shrink_list(&mut self) {
        if self.chunks.capacity() > 8 && self.chunks.len() * 2 < self.chunks.capacity() {
            self.chunks.shrink_to(self.chunks.len().max(4));
        }
    }
}

#[derive(Clone, Default)]
enum Repr<R> {
    #[default]
    Empty,
    /// The rows of a table that never had more than one block.
    Flat(Vec<Pair<R>>),
    /// One or more nonempty blocks.
    Chunked(Box<Chunked<R>>),
}

/// Ordered side-table rows keyed by node or visit id.
pub struct Rows<R> {
    repr: Repr<R>,
    #[cfg(test)]
    work: crate::apply_work::Counter,
}

impl<R> Default for Rows<R> {
    fn default() -> Self {
        Self::new()
    }
}

impl<R: Clone> Blocks for Rows<R> {
    fn blocks(&self) -> usize {
        self.block_count()
    }

    fn span(&self, block: usize) -> Span {
        let rows = self.block(block);
        Span {
            first: rows[0].0,
            last: rows[rows.len() - 1].0,
            len: rows.len(),
            address: rows.as_ptr().cast(),
        }
    }

    fn seek(&self, key: u64) -> usize {
        match &self.repr {
            Repr::Empty => 0,
            Repr::Flat(v) => usize::from(v[v.len() - 1].0 < key),
            Repr::Chunked(c) => c.seek(key),
        }
    }

    fn thin(&mut self, block: usize, runs: &[(u32, u32)], run: &mut usize) -> usize {
        let rows = self.block(block);
        let (from, to) = (u64::from(runs[*run].0), u64::from(runs[*run].1));
        let (before, last) = (rows.len(), rows[rows.len() - 1].0);
        let mut at = rows.partition_point(|row| row.0 < from);
        if runs.get(*run + 1).is_none_or(|next| u64::from(next.0) > last) {
            let end = at + rows[at..].partition_point(|row| row.0 <= to);
            *run += usize::from(to <= last);
            if at == end {
                return 0;
            }
            self.entries_mut(block).drain(at..end);
        } else {
            let Some(first) = rows[at..].iter().position(|row| in_runs_cursor(runs, run, row.0))
            else {
                return 0;
            };
            at += first;
            let mut place = 0;
            self.entries_mut(block).retain(|row| {
                place += 1;
                place <= at || !in_runs_cursor(runs, run, row.0)
            });
        }
        before - self.trim(block, before)
    }

    fn cut(&mut self, blocks: Range<usize>) {
        if let Repr::Chunked(c) = &mut self.repr {
            for ch in c.chunks.drain(blocks) {
                c.len -= ch.len();
            }
            c.shrink_list();
            if c.len != 0 {
                return;
            }
        }
        self.clear();
    }

    fn join(&mut self, block: usize) {
        let Repr::Chunked(c) = &mut self.repr else { return };
        let mut right = c.chunks.remove(block + 1);
        let left = &mut c.chunks[block];
        left.entries_mut().append(right.entries_mut());
        left.max_key = right.max_key;
        left.freeze_if_full();
        c.shrink_list();
    }
}

impl<R> Rows<R> {
    pub const fn new() -> Self {
        Self {
            repr: Repr::Empty,
            #[cfg(test)]
            work: crate::apply_work::Counter::NONE,
        }
    }

    #[cfg(test)]
    pub(crate) fn set_work(&mut self, work: crate::apply_work::Counter) {
        self.work = work;
    }

    #[cfg(test)]
    pub(crate) fn count(&self, update: impl FnOnce(&mut crate::apply_work::Work)) {
        self.work.count(update);
    }

    #[inline]
    pub fn len(&self) -> usize {
        match &self.repr {
            Repr::Empty => 0,
            Repr::Flat(v) => v.len(),
            Repr::Chunked(c) => c.len,
        }
    }

    #[inline]
    pub fn is_empty(&self) -> bool {
        matches!(self.repr, Repr::Empty)
    }

    #[inline]
    pub fn clear(&mut self) {
        self.repr = Repr::Empty;
    }

    #[inline]
    fn block_count(&self) -> usize {
        match &self.repr {
            Repr::Empty => 0,
            Repr::Flat(_) => 1,
            Repr::Chunked(c) => c.chunks.len(),
        }
    }

    #[inline]
    pub(crate) fn block(&self, block: usize) -> &[Pair<R>] {
        match &self.repr {
            Repr::Empty => &[],
            Repr::Flat(v) => v,
            Repr::Chunked(c) => c.chunks[block].as_slice(),
        }
    }

    fn block_mut(&mut self, block: usize) -> &mut [Pair<R>]
    where
        R: Clone,
    {
        match &mut self.repr {
            Repr::Empty => &mut [],
            Repr::Flat(v) => v,
            Repr::Chunked(c) => c.chunks[block].slice_mut(),
        }
    }

    fn entries_mut(&mut self, block: usize) -> &mut Vec<Pair<R>>
    where
        R: Clone,
    {
        match &mut self.repr {
            Repr::Empty => unreachable!(),
            Repr::Flat(v) => v,
            Repr::Chunked(c) => c.chunks[block].entries_mut(),
        }
    }

    /// Settle a block that had `before` rows, and return how many are left.
    #[inline(never)]
    fn trim(&mut self, block: usize, before: usize) -> usize
    where
        R: Clone,
    {
        let entries = self.entries_mut(block);
        shrink_entries(entries);
        let (len, last) = (entries.len(), entries.last().map(|row| row.0));
        if let Repr::Chunked(c) = &mut self.repr {
            c.len -= before - len;
            c.chunks[block].max_key = last.unwrap_or(0);
        }
        len
    }

    /// The block and row of `key`, or the place where it belongs.
    #[inline(never)]
    fn find(&self, key: u64) -> Result<(usize, usize), (usize, usize)> {
        let block = match &self.repr {
            Repr::Chunked(c) => c.seek(key).min(c.chunks.len() - 1),
            _ => 0,
        };
        match search(self.block(block), key) {
            Ok(at) => Ok((block, at)),
            Err(at) => Err((block, at)),
        }
    }

    #[inline]
    pub fn get(&self, key: &u64) -> Option<&(R, String)> {
        if self.is_empty() {
            return None;
        }
        let (block, at) = self.find(*key).ok()?;
        Some(&self.block(block)[at].1)
    }

    #[inline]
    pub fn get_mut(&mut self, key: &u64) -> Option<&mut (R, String)>
    where
        R: Clone,
    {
        let (block, at) = self.find(*key).ok()?;
        Some(&mut self.block_mut(block)[at].1)
    }

    #[inline]
    pub fn contains_key(&self, key: &u64) -> bool {
        !self.is_empty() && self.find(*key).is_ok()
    }

    #[inline(never)]
    pub fn insert(&mut self, key: u64, value: (R, String)) -> Option<(R, String)>
    where
        R: Clone,
    {
        let place = match &mut self.repr {
            Repr::Empty => (0, 0),
            Repr::Flat(v) => match search(v, key) {
                Ok(at) => return Some(core::mem::replace(&mut v[at].1, value)),
                Err(at) if v.len() < CHUNK_CAP => {
                    v.insert(at, (key, value));
                    return None;
                }
                Err(at) => (0, at),
            },
            Repr::Chunked(c) => {
                let block = c.seek(key).min(c.chunks.len() - 1);
                let ch = &mut c.chunks[block];
                match search(ch.as_slice(), key) {
                    Ok(at) => return Some(core::mem::replace(&mut ch.slice_mut()[at].1, value)),
                    Err(at) if ch.len() < CHUNK_CAP => {
                        c.len += 1;
                        ch.max_key = ch.max_key.max(key);
                        ch.entries_mut().insert(at, (key, value));
                        ch.freeze_if_full();
                        return None;
                    }
                    Err(at) => (block, at),
                }
            }
        };
        self.insert_at(place, (key, value));
        None
    }

    /// Insert a row that the table does not hold at the place that [`Self::find`] gave.
    #[inline(never)]
    fn insert_at(&mut self, (mut block, mut at): (usize, usize), pair: Pair<R>)
    where
        R: Clone,
    {
        if self.block(block).len() == CHUNK_CAP {
            (block, at) = self.split(block, at);
        }
        match &mut self.repr {
            Repr::Empty => self.repr = Repr::Flat(vec![pair]),
            Repr::Flat(v) => v.insert(at, pair),
            Repr::Chunked(c) => {
                c.len += 1;
                let ch = &mut c.chunks[block];
                ch.max_key = ch.max_key.max(pair.0);
                ch.entries_mut().insert(at, pair);
                ch.freeze_if_full();
            }
        }
    }

    /// Make room in a full block and return the new place. A row after the last one
    /// starts a block of its own; any other splits the block in half.
    #[inline(never)]
    fn split(&mut self, block: usize, at: usize) -> (usize, usize)
    where
        R: Clone,
    {
        let c = self.chunked(3);
        if at == CHUNK_CAP {
            c.chunks.insert(block + 1, Chunk::new_live(0, Vec::new()));
            return (block + 1, 0);
        }
        c.divide(block, CHUNK_CAP / 2);
        if at <= CHUNK_CAP / 2 {
            (block, at)
        } else {
            (block + 1, at - CHUNK_CAP / 2)
        }
    }

    /// The block list, with room for `more` blocks when a flat table moves into it.
    #[inline(never)]
    fn chunked(&mut self, more: usize) -> &mut Chunked<R> {
        if !matches!(self.repr, Repr::Chunked(_)) {
            let mut c = Chunked { len: self.len(), chunks: Vec::new() };
            c.chunks.reserve_exact(more + usize::from(c.len > 0));
            if let Repr::Flat(v) = &mut self.repr {
                let last = v[c.len - 1].0;
                c.chunks.push(if c.len == CHUNK_CAP {
                    Chunk::from_drain(v)
                } else {
                    Chunk::new_live(last, core::mem::take(v))
                });
            }
            self.repr = Repr::Chunked(Box::new(c));
        }
        let Repr::Chunked(c) = &mut self.repr else { unreachable!() };
        c
    }

    fn last_key(&self) -> Option<u64> {
        match &self.repr {
            Repr::Empty => None,
            Repr::Flat(v) => v.last().map(|p| p.0),
            Repr::Chunked(c) => c.chunks.last().map(|ch| ch.max_key),
        }
    }

    pub fn pop_last(&mut self) -> Option<Pair<R>>
    where
        R: Clone,
    {
        let key = self.last_key()?;
        self.remove(&key).map(|value| (key, value))
    }

    /// Insert or replace rows. Runs of ascending keys are fast. A replaced row keeps the
    /// buffer of its string.
    #[inline(never)]
    pub(crate) fn upsert(&mut self, rows: &[R], texts: Texts<'_>)
    where
        R: Side,
    {
        let mut rest = rows;
        while let Some(row) = rest.first() {
            match self.find(row.key()) {
                Ok((block, at)) => {
                    let mut replaced = 0;
                    for (slot, row) in self.block_mut(block)[at..].iter_mut().zip(rest) {
                        if slot.0 != row.key() {
                            break;
                        }
                        texts.replace(&mut slot.1, row);
                        replaced += 1;
                    }
                    rest = &rest[replaced..];
                }
                Err((block, at)) => {
                    let held = self.block(block);
                    // New rows after the last key have no end; others end with their block.
                    let end = held.get(at).map(|_| held[held.len() - 1].0);
                    let mut run = 1;
                    while run < rest.len()
                        && rest[run - 1].key() < rest[run].key()
                        && end.is_none_or(|end| rest[run].key() <= end)
                    {
                        run += 1;
                    }
                    if end.is_none() && run > 1 {
                        self.append(&rest[..run], texts);
                    } else if end.is_some() && run >= MERGE_ROWS {
                        self.merge(block, &rest[..run], texts);
                    } else {
                        run = 1;
                        self.insert_at((block, at), texts.pair(row));
                    }
                    rest = &rest[run..];
                }
            }
        }
    }

    /// Merge ascending rows into a block that ends after them. Rows that do not fit are
    /// shared out evenly over new blocks behind it.
    #[inline(never)]
    fn merge(&mut self, block: usize, mut rows: &[R], texts: Texts<'_>)
    where
        R: Side,
    {
        let before = self.block(block).len();
        if before + rows.len() > CHUNK_CAP {
            self.chunked((before + rows.len()).div_ceil(CHUNK_CAP));
        }
        let entries = self.entries_mut(block);
        let merged = Vec::with_capacity(before + rows.len());
        for mut pair in core::mem::replace(entries, merged) {
            let new = rows.iter().take_while(|row| row.key() < pair.0).count();
            texts.fill(entries, &rows[..new]);
            rows = &rows[new..];
            if let Some(row) = rows.first().filter(|row| row.key() == pair.0) {
                texts.replace(&mut pair.1, row);
                rows = &rows[1..];
            }
            entries.push(pair);
        }
        let (count, mut block) = (entries.len(), block);
        let Repr::Chunked(c) = &mut self.repr else { return };
        c.len += count - before;
        let size = count.div_ceil(count.div_ceil(CHUNK_CAP));
        while c.chunks[block].len() > size {
            c.divide(block, size);
            block += 1;
        }
        c.chunks[block].freeze_if_full();
    }

    /// Append ascending rows after the last key, in full blocks.
    #[inline(never)]
    fn append(&mut self, rows: &[R], texts: Texts<'_>)
    where
        R: Side,
    {
        if self.is_empty() && rows.len() <= CHUNK_CAP {
            self.repr = Repr::Flat(Vec::new());
        }
        let (mut tail, room) = match &mut self.repr {
            Repr::Empty => (None, 0),
            Repr::Flat(v) => {
                let room = CHUNK_CAP - v.len();
                (Some(v), room)
            }
            Repr::Chunked(c) => {
                let ch = c.chunks.last_mut().unwrap();
                let room = CHUNK_CAP - ch.len();
                ((room > 0).then(|| ch.entries_mut()), room)
            }
        };
        let (head, rest) = rows.split_at(room.min(rows.len()));
        if let Some(tail) = &mut tail {
            texts.fill(tail, head);
        }
        if let (Repr::Chunked(c), Some(last)) = (&mut self.repr, head.last()) {
            c.len += head.len();
            let ch = c.chunks.last_mut().unwrap();
            ch.max_key = last.key();
            ch.freeze_if_full();
        }
        if rest.is_empty() {
            return;
        }
        let blocks = rest.len().div_ceil(CHUNK_CAP);
        let c = self.chunked(blocks);
        c.len += rest.len();
        c.chunks.reserve_exact(blocks);
        let mut scratch = Vec::new();
        for rows in rest.chunks(CHUNK_CAP) {
            texts.fill(&mut scratch, rows);
            c.chunks.push(Chunk::from_drain(&mut scratch));
        }
    }

    /// Drain a full scratch block in key order without shifting the remaining rows.
    pub(crate) fn take_block(&mut self, keys: &[u64]) -> Option<alloc::vec::IntoIter<Pair<R>>> {
        let Repr::Flat(v) = &self.repr else { return None };
        if v.len() != keys.len() || !v.iter().map(|r| r.0).eq(keys.iter().copied()) {
            return None;
        }
        let Repr::Flat(v) = core::mem::take(&mut self.repr) else { unreachable!() };
        Some(v.into_iter())
    }

    #[inline(never)]
    pub fn remove(&mut self, key: &u64) -> Option<(R, String)>
    where
        R: Clone,
    {
        let (block, at) = self.find(*key).ok()?;
        let entries = self.entries_mut(block);
        let before = entries.len();
        let (_, value) = entries.remove(at);
        let left = self.trim(block, before);
        if left == 0 {
            self.cut(block..block + 1);
        }
        if left <= MERGE_TRIGGER {
            settle(self, block, block + usize::from(left != 0), MERGE_TRIGGER);
        }
        Some(value)
    }

    /// Drop fully covered blocks and filter only the boundaries of each run.
    pub(crate) fn remove_runs(&mut self, gone: &GoneSet)
    where
        R: Clone,
    {
        let _tested = retire(self, gone.runs());
        #[cfg(test)]
        self.work.count(|w| w.retirement_searches += _tested);
    }

    #[inline(never)]
    pub fn retain<F>(&mut self, mut f: F)
    where
        R: Clone,
        F: FnMut(&u64, &mut (R, String)) -> bool,
    {
        let mut block = 0;
        while block < self.blocks() {
            let entries = self.entries_mut(block);
            let before = entries.len();
            entries.retain_mut(|(key, value)| f(key, value));
            if self.trim(block, before) == 0 {
                self.cut(block..block + 1);
            } else {
                block += 1;
            }
        }
        settle(self, 0, block, CHUNK_CAP);
    }

    pub fn entry(&mut self, key: u64) -> Entry<'_, R>
    where
        R: Clone,
    {
        if self.contains_key(&key) {
            Entry::Occupied(OccupiedEntry { rows: self, key })
        } else {
            Entry::Vacant(VacantEntry { rows: self, key })
        }
    }

    #[inline]
    pub fn iter(&self) -> Iter<'_, R> {
        match &self.repr {
            Repr::Empty => Iter { chunks: &[], cur: [].iter(), len: 0 },
            Repr::Flat(v) => Iter { chunks: &[], cur: v.iter(), len: v.len() },
            Repr::Chunked(c) => {
                let (first, rest) = c.chunks.split_first().unwrap();
                Iter { chunks: rest, cur: first.as_slice().iter(), len: c.len }
            }
        }
    }

    #[inline]
    pub fn iter_mut(&mut self) -> IterMut<'_, R>
    where
        R: Clone,
    {
        match &mut self.repr {
            Repr::Empty => IterMut { chunks: &mut [], cur: [].iter_mut(), len: 0 },
            Repr::Flat(v) => {
                let len = v.len();
                IterMut { chunks: &mut [], cur: v.iter_mut(), len }
            }
            Repr::Chunked(c) => {
                let len = c.len;
                let (first, rest) = c.chunks.split_first_mut().unwrap();
                IterMut { chunks: rest, cur: first.slice_mut().iter_mut(), len }
            }
        }
    }

    #[inline]
    pub fn keys(&self) -> impl ExactSizeIterator<Item = &u64> {
        self.iter().map(|(key, _)| key)
    }

    #[inline]
    pub fn values(&self) -> impl ExactSizeIterator<Item = &(R, String)> {
        self.iter().map(|(_, value)| value)
    }

    #[inline]
    pub fn values_mut(&mut self) -> impl ExactSizeIterator<Item = &mut (R, String)>
    where
        R: Clone,
    {
        self.iter_mut().map(|(_, value)| value)
    }

    #[inline]
    pub fn into_values(self) -> impl ExactSizeIterator<Item = (R, String)>
    where
        R: Clone,
    {
        self.into_iter().map(|(_, value)| value)
    }
}

pub enum Entry<'a, R> {
    Occupied(OccupiedEntry<'a, R>),
    Vacant(VacantEntry<'a, R>),
}

pub struct OccupiedEntry<'a, R> {
    rows: &'a mut Rows<R>,
    key: u64,
}

pub struct VacantEntry<'a, R> {
    rows: &'a mut Rows<R>,
    key: u64,
}

impl<'a, R: Clone> Entry<'a, R> {
    pub fn or_insert(self, default: (R, String)) -> &'a mut (R, String) {
        self.or_insert_with(|| default)
    }

    pub fn or_insert_with<F: FnOnce() -> (R, String)>(self, default: F) -> &'a mut (R, String) {
        match self {
            Self::Occupied(e) => e.rows.get_mut(&e.key).unwrap(),
            Self::Vacant(e) => {
                e.rows.insert(e.key, default());
                e.rows.get_mut(&e.key).unwrap()
            }
        }
    }
}

impl<'a, R: Clone + Default> Entry<'a, R> {
    pub fn or_default(self) -> &'a mut (R, String) {
        self.or_insert_with(Default::default)
    }
}

impl<R: Clone> Clone for Rows<R> {
    fn clone(&self) -> Self {
        #[cfg(test)]
        self.work.count(|work| work.record_copies += self.len());
        Self {
            repr: self.repr.clone(),
            #[cfg(test)]
            work: self.work.clone(),
        }
    }
}

impl<R: PartialEq> PartialEq for Rows<R> {
    fn eq(&self, other: &Self) -> bool {
        if self.len() != other.len() {
            return false;
        }
        match (&self.repr, &other.repr) {
            (Repr::Empty, Repr::Empty) => true,
            (Repr::Flat(a), Repr::Flat(b)) => a == b,
            (Repr::Chunked(a), Repr::Chunked(b))
                if a.chunks.len() == b.chunks.len()
                    && a.chunks
                        .iter()
                        .zip(&b.chunks)
                        .all(|(ca, cb)| ca.max_key == cb.max_key && ca.len() == cb.len()) =>
            {
                a.chunks
                    .iter()
                    .zip(&b.chunks)
                    .all(|(ca, cb)| ca.ptr_eq(cb) || ca.as_slice() == cb.as_slice())
            }
            _ => self.iter().eq(other.iter()),
        }
    }
}

impl<R: Eq> Eq for Rows<R> {}

impl<R: fmt::Debug> fmt::Debug for Rows<R> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.debug_map().entries(self.iter()).finish()
    }
}

impl<R> Index<&u64> for Rows<R> {
    type Output = (R, String);

    fn index(&self, key: &u64) -> &Self::Output {
        self.get(key).expect("no entry found for key")
    }
}

impl<R: Clone> Extend<Pair<R>> for Rows<R> {
    fn extend<T: IntoIterator<Item = Pair<R>>>(&mut self, iter: T) {
        for (k, v) in iter {
            self.insert(k, v);
        }
    }
}

impl<R: Clone> FromIterator<Pair<R>> for Rows<R> {
    fn from_iter<T: IntoIterator<Item = Pair<R>>>(iter: T) -> Self {
        let mut rows = Self::new();
        rows.extend(iter);
        rows
    }
}

pub struct Iter<'a, R> {
    chunks: &'a [Chunk<R>],
    cur: core::slice::Iter<'a, Pair<R>>,
    len: usize,
}

impl<'a, R> Iterator for Iter<'a, R> {
    type Item = (&'a u64, &'a (R, String));

    #[inline]
    fn next(&mut self) -> Option<Self::Item> {
        loop {
            if let Some((k, v)) = self.cur.next() {
                self.len -= 1;
                return Some((k, v));
            }
            let (first, rest) = self.chunks.split_first()?;
            self.chunks = rest;
            self.cur = first.as_slice().iter();
        }
    }

    #[inline]
    fn size_hint(&self) -> (usize, Option<usize>) {
        (self.len, Some(self.len))
    }
}

impl<R> ExactSizeIterator for Iter<'_, R> {}

pub struct IterMut<'a, R> {
    chunks: &'a mut [Chunk<R>],
    cur: core::slice::IterMut<'a, Pair<R>>,
    len: usize,
}

impl<'a, R: Clone> Iterator for IterMut<'a, R> {
    type Item = (&'a u64, &'a mut (R, String));

    #[inline]
    fn next(&mut self) -> Option<Self::Item> {
        loop {
            if let Some((k, v)) = self.cur.next() {
                self.len -= 1;
                return Some((k, v));
            }
            let chunks = core::mem::take(&mut self.chunks);
            let (first, rest) = chunks.split_first_mut()?;
            self.chunks = rest;
            self.cur = first.slice_mut().iter_mut();
        }
    }

    #[inline]
    fn size_hint(&self) -> (usize, Option<usize>) {
        (self.len, Some(self.len))
    }
}

impl<R: Clone> ExactSizeIterator for IterMut<'_, R> {}

pub struct IntoIter<R> {
    chunks: alloc::vec::IntoIter<Chunk<R>>,
    cur: alloc::vec::IntoIter<Pair<R>>,
    len: usize,
}

impl<R: Clone> Iterator for IntoIter<R> {
    type Item = Pair<R>;

    #[inline]
    fn next(&mut self) -> Option<Self::Item> {
        loop {
            if let Some(pair) = self.cur.next() {
                self.len -= 1;
                return Some(pair);
            }
            let mut ch = self.chunks.next()?;
            self.cur = core::mem::take(ch.entries_mut()).into_iter();
        }
    }

    #[inline]
    fn size_hint(&self) -> (usize, Option<usize>) {
        (self.len, Some(self.len))
    }
}

impl<R: Clone> ExactSizeIterator for IntoIter<R> {}

impl<R: Clone> IntoIterator for Rows<R> {
    type Item = Pair<R>;
    type IntoIter = IntoIter<R>;

    fn into_iter(self) -> Self::IntoIter {
        match self.repr {
            Repr::Empty => {
                IntoIter { chunks: Vec::new().into_iter(), cur: Vec::new().into_iter(), len: 0 }
            }
            Repr::Flat(v) => {
                let len = v.len();
                IntoIter { chunks: Vec::new().into_iter(), cur: v.into_iter(), len }
            }
            Repr::Chunked(c) => {
                IntoIter { chunks: c.chunks.into_iter(), cur: Vec::new().into_iter(), len: c.len }
            }
        }
    }
}

impl<'a, R> IntoIterator for &'a Rows<R> {
    type Item = (&'a u64, &'a (R, String));
    type IntoIter = Iter<'a, R>;

    fn into_iter(self) -> Self::IntoIter {
        self.iter()
    }
}

impl<'a, R: Clone> IntoIterator for &'a mut Rows<R> {
    type Item = (&'a u64, &'a mut (R, String));
    type IntoIter = IterMut<'a, R>;

    fn into_iter(self) -> Self::IntoIter {
        self.iter_mut()
    }
}

impl<R: Serialize> Serialize for Rows<R> {
    fn serialize<S: Serializer>(&self, serializer: S) -> Result<S::Ok, S::Error> {
        serializer.collect_map(self.iter())
    }
}

impl<'de, R: Clone + Deserialize<'de>> Deserialize<'de> for Rows<R> {
    fn deserialize<D: Deserializer<'de>>(deserializer: D) -> Result<Self, D::Error> {
        struct RowsVisitor<R>(core::marker::PhantomData<R>);
        impl<'de, R: Clone + Deserialize<'de>> Visitor<'de> for RowsVisitor<R> {
            type Value = Rows<R>;

            fn expecting(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
                f.write_str("a map of side-table rows")
            }

            fn visit_map<M: MapAccess<'de>>(self, mut map: M) -> Result<Self::Value, M::Error> {
                let mut rows = Rows::new();
                while let Some((k, v)) = map.next_entry()? {
                    rows.insert(k, v);
                }
                Ok(rows)
            }
        }
        deserializer.deserialize_map(RowsVisitor(core::marker::PhantomData))
    }
}

#[cfg(test)]
#[path = "rows_tests.rs"]
mod tests;
