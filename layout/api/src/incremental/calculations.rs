//! The calculations a job stores for its boxes. Equal calculations share one id, so a box
//! restyled with the length it has is unchanged. A calculation made in a turn is held until
//! the turn commits, and after that by the box fields that use it.
use super::{TxnState, TxnUndo};
use crate::no_std_collections::{DefaultHasher, HashMap};
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use crate::*;
use core::hash::{Hash, Hasher};
use exact_sort::SmallSort;
use hashbrown::HashTable;

/// The bookkeeping of a job that shares calculations. Turns reach it only through
/// `CalcTable::owners`, so a product that never turns sharing on links none of it (P9).
pub(crate) trait Sharing: core::fmt::Debug {
    /// The id to use for `added`, the calculation last put into the table. One made outside
    /// a turn is kept as long as the job.
    fn intern(&mut self, calc: &mut CalcTable, txn: &mut TxnState, added: CalcId) -> CalcId;
    /// Records that these lengths begin or stop using their calculations. The turn's end
    /// releases those left without a user.
    fn change(&mut self, undo: &mut Chunked<TxnUndo>, change: Use, lengths: Lengths);
    /// Ends one use, as the commit or the rollback of its turn reads it.
    fn end(&mut self, calc: &mut CalcTable, id: CalcId, change: Use, commit: bool);
    /// Forgets every use: the `kept` entries stored so far stay as long as the table.
    fn restart(&mut self, kept: usize);
    fn is_named_by(&self, style: &BoxStyle) -> bool;
    fn state_text(&self, out: &mut String);
}

#[derive(Clone, Copy)]
pub(crate) enum Lengths<'a> {
    Box(&'a BoxStyle),
    Text(&'a TextStyle),
}

#[derive(Debug)]
struct Owners {
    ids: HashTable<CalcId>,
    records: HashMap<CalcId, Record>,
    /// The places of released calculations, by the entries each has room for.
    spare: HashMap<usize, Vec<CalcId>>,
    /// The entries stored before sharing began, which stay as long as the table.
    kept: usize,
}

#[derive(Debug)]
struct Record {
    hash: u64,
    len: usize,
    users: usize,
}

/// What a turn did to a calculation's users.
#[derive(Clone, Copy)]
pub(crate) enum Use {
    Stored { appended: bool },
    Attached,
    Detached,
}

/// Bits, since the sign of a zero divisor decides a quotient.
pub(crate) fn bits(e: &CalcExpression) -> (u64, u64, AuthoredPercentage) {
    (e.px.to_bits(), e.fraction.to_bits(), e.percent)
}

impl Owners {
    fn new(kept: usize) -> Self {
        Self {
            ids: Default::default(),
            records: Default::default(),
            spare: Default::default(),
            kept,
        }
    }

    /// The id of the entries from `added` on, and how they were stored if no equal
    /// calculation was.
    fn share(&mut self, entries: &mut Vec<CalcExpression>, added: CalcId) -> (CalcId, Option<Use>) {
        let start = added.0 as usize;
        let (stored, value) = entries.split_at(start);
        let len = value.len();
        let mut hasher = DefaultHasher::new();
        value.iter().for_each(|e| bits(e).hash(&mut hasher));
        let hash = hasher.finish();
        let equal = |id: &CalcId| {
            let at = id.0 as usize;
            self.records[id].len == len
                && stored[at..at + len]
                    .iter()
                    .map(bits)
                    .eq(value.iter().map(bits))
        };
        if let Some(&id) = self.ids.find(hash, equal) {
            entries.truncate(start);
            return (id, None);
        }
        let reused = self.spare.get_mut(&len).and_then(Vec::pop);
        let id = reused.unwrap_or(added);
        if reused.is_some() {
            entries.copy_within(start.., id.0 as usize);
            entries.truncate(start);
        }
        let users = 0;
        self.records.insert(id, Record { hash, len, users });
        let records = &self.records;
        self.ids.insert_unique(hash, id, |id| records[id].hash);
        let appended = reused.is_none();
        (id, Some(Use::Stored { appended }))
    }

    /// The record of a calculation whose last user this was.
    fn detach(&mut self, id: CalcId) -> Option<Record> {
        let record = self.records.get_mut(&id)?;
        record.users -= 1;
        if record.users != 0 {
            return None;
        }
        let record = self.records.remove(&id)?;
        if let Ok(entry) = self.ids.find_entry(record.hash, |&other| other == id) {
            entry.remove();
        }
        Some(record)
    }
}

impl Sharing for Owners {
    fn intern(&mut self, calc: &mut CalcTable, txn: &mut TxnState, added: CalcId) -> CalcId {
        let (id, stored) = self.share(&mut calc.expressions, added);
        if stored.is_some() || !txn.active {
            self.records.get_mut(&id).unwrap().users += 1;
        }
        let Some(stored) = stored else {
            return id;
        };
        // An adjusted comparison is a user of the comparison it adjusts.
        let root = calc.adjustment(id).0;
        if root != id {
            if let Some(record) = self.records.get_mut(&root) {
                record.users += 1;
            }
        }
        if txn.active {
            // The turn is no longer one of leaf posts alone, each with its one record.
            txn.other_dirty = true;
            txn.undo.push(TxnUndo::Calculation(id, stored));
        }
        id
    }

    fn change(&mut self, undo: &mut Chunked<TxnUndo>, change: Use, lengths: Lengths) {
        let mut read = |value| {
            let LengthValue::Calc(id) = value else {
                return;
            };
            if let Some(record) = self.records.get_mut(&id) {
                record.users += usize::from(matches!(change, Use::Attached));
                undo.push(TxnUndo::Calculation(id, change));
            }
        };
        match lengths {
            Lengths::Box(style) => style.visit_all_lengths(&mut read),
            Lengths::Text(style) => style.visit_lengths(&mut read),
        }
    }

    fn end(&mut self, calc: &mut CalcTable, id: CalcId, change: Use, commit: bool) {
        let ends = match change {
            Use::Stored { .. } => true,
            Use::Attached => !commit,
            Use::Detached => commit,
        };
        if !ends {
            return;
        }
        let Some(record) = self.detach(id) else {
            return;
        };
        let root = calc.adjustment(id).0;
        let start = id.0 as usize;
        let end = start + record.len;
        if !commit && matches!(change, Use::Stored { appended: true }) {
            debug_assert_eq!(end, calc.expressions.len(), "a later calculation is stored");
            calc.expressions.truncate(start);
        } else {
            calc.expressions[start..end].fill(CalcExpression::default());
            self.spare.entry(record.len).or_default().push(id);
        }
        if root != id {
            self.end(calc, root, Use::Detached, true);
        } else if commit && self.records.is_empty() {
            calc.expressions.truncate(self.kept);
            calc.expressions.shrink_to_fit();
            self.restart(self.kept);
        }
    }

    fn restart(&mut self, kept: usize) {
        *self = Self::new(kept);
    }

    fn is_named_by(&self, style: &BoxStyle) -> bool {
        let mut found = false;
        style.visit_all_lengths(&mut |l| found |= matches!(l, LengthValue::Calc(_)));
        found
    }

    fn state_text(&self, out: &mut String) {
        use core::fmt::Write;
        let mut records: Vec<_> = self.records.iter().collect();
        records.small_sort_by_key(|(id, _)| id.0);
        let mut spare: Vec<_> = self
            .spare
            .iter()
            .filter(|(_, ids)| !ids.is_empty())
            .collect();
        spare.small_sort_by_key(|(len, _)| **len);
        if !records.is_empty() || !spare.is_empty() {
            let _ = writeln!(out, "calculation users {records:?} spare {spare:?}");
        }
    }
}

impl LayoutJob {
    /// Shares equal calculations from here on, and releases those no box uses. Only the
    /// installation of a math resolver calls this: every product with boxes links the calls
    /// that intern.
    pub fn share_calculations(&mut self) {
        let calc = &mut self.tree.calc;
        if calc.owners.is_none() {
            calc.owners = Some(Box::new(Owners::new(calc.expressions.len())));
        }
    }

    #[inline]
    pub(super) fn interned(&mut self, added: CalcId) -> CalcId {
        let calc = &mut self.tree.calc;
        let Some(mut owners) = calc.owners.take() else {
            return calc.find(added);
        };
        let id = owners.intern(calc, &mut self.state.txn, added);
        calc.owners = Some(owners);
        id
    }

    /// Counts the lengths a turn's edit gives a box and those it takes from one. `edit` names
    /// them before the tree changes.
    #[inline]
    pub(super) fn use_calculations(
        &mut self,
        edit: impl FnOnce(&SimpleTree, &mut dyn FnMut(Use, Lengths)),
    ) {
        if !self.state.txn.active {
            return;
        }
        let Some(mut owners) = self.tree.calc.owners.take() else {
            return;
        };
        let undo = &mut self.state.txn.undo;
        edit(&self.tree, &mut |change, lengths| {
            owners.change(undo, change, lengths)
        });
        self.tree.calc.owners = Some(owners);
    }

    #[inline]
    pub(super) fn end_use(&mut self, id: CalcId, change: Use, commit: bool) {
        let calc = &mut self.tree.calc;
        if let Some(mut owners) = calc.owners.take() {
            owners.end(calc, id, change, commit);
            calc.owners = Some(owners);
        }
    }
}

#[cfg(test)]
#[path = "calculations_tests.rs"]
mod tests;
