use super::*;
use crate::SmallSort;

fn text_key(fields: &[Scalar], key: usize) -> Option<&str> {
    match fields.get(key) {
        Some(Scalar::Utf8(s)) => Some(s.as_str()),
        _ => None,
    }
}

struct OldEntry<'a> {
    key: &'a str,
    index: usize,
    id: SlotId,
    row: &'a KeyedRow,
    // The first entry for each key counts occurrences claimed in display order.
    claimed: usize,
}

pub(super) type Sites<'a> = Option<(&'a [SlotId], &'a [u32])>;

fn position(sites: Sites<'_>, index: usize) -> Result<u32, CoreFault> {
    match sites {
        Some((_, positions)) => Ok(positions[index]),
        None => u32::try_from(index).map_err(|_| CoreFault::IntegerOverflow),
    }
}

fn previous<'a>(
    current: &'a KeyedCollection,
    sites: Sites<'a>,
) -> impl Iterator<Item = SlotId> + 'a {
    let mut order = current.iter();
    let mut selected = sites.map(|(ids, _)| ids.iter().copied());
    core::iter::from_fn(move || match &mut selected {
        Some(ids) => ids.next(),
        None => order.next(),
    })
}

impl Turn<'_> {
    /// Reconcile a complete snapshot of string-keyed rows at one mounted parent.
    pub fn replace_keyed(
        &mut self,
        parent: SlotId,
        mut rows: Vec<Vec<Scalar>>,
    ) -> Result<(), CoreFault> {
        let compare = |held: &KeyedRow, wanted: &Vec<Scalar>, key| {
            let held_key = match held.key(key) {
                Some(Scalar::Utf8(s)) => s.as_str(),
                _ => return None,
            };
            (held_key == text_key(wanted, key)?).then(|| held.equals_fields(wanted.as_slice()))
        };
        if self.update_matching(parent, &mut rows, None, compare, core::mem::take)? {
            return Ok(());
        }
        self.replace_sites(parent, rows, None)
    }

    /// Compare the overlap once. A different key needs order reconciliation,
    /// so keep all fields intact until the last pair agrees.
    pub(super) fn update_matching<T>(
        &mut self,
        parent: SlotId,
        rows: &mut [T],
        selected: Sites<'_>,
        compare: impl Fn(&KeyedRow, &T, usize) -> Option<bool>,
        take: impl Fn(&mut T) -> Vec<Scalar>,
    ) -> Result<bool, CoreFault> {
        let current = self.collection(parent).ok_or(CoreFault::InvalidPlan)?;
        let held_len =
            selected.map_or_else(|| current.order().len() as usize, |(ids, _)| ids.len());
        // A trim to zero has no pair on which to check the key type.
        if held_len != 0
            && current.schema.desc.fields[current.schema.key_field].wire_kind != WireKind::Utf8
        {
            return Err(CoreFault::TypeMismatch);
        }
        let mut changed = Vec::new();
        let mut held_ids = previous(current, selected);
        for (index, (wanted, id)) in rows.iter().zip(&mut held_ids).enumerate() {
            let held = current.row(id).ok_or(CoreFault::StaleBase)?;
            // Two keys per pair, then the fields of each matching pair.
            self.table_work().count(|c| c.keys_compared += 2);
            let Some(equal) = compare(held, wanted, current.schema.key_field) else {
                return Ok(false);
            };
            self.table_work().count(|c| c.keys_compared += 1);
            if !equal {
                changed.try_reserve(1)?;
                changed.push((index, id));
            }
        }
        if !changed.is_empty() || held_len != rows.len() {
            // Equal keys consume occurrences in order, including duplicates.
            // Only one side can have a tail. Keep deletions first for the order tree.
            let mut edits = Vec::new();
            edits.try_reserve_exact(changed.len() + held_len.abs_diff(rows.len()))?;
            edits.extend(held_ids.map(KeyedEdit::Delete));
            for (index, id) in changed {
                let fields = take(&mut rows[index]);
                edits.push(KeyedEdit::Update { id, fields });
            }
            for (index, row) in rows.iter_mut().enumerate().skip(held_len) {
                let fields = take(row);
                text_key(&fields, current.schema.key_field).ok_or(CoreFault::TypeMismatch)?;
                let at = position(selected, index)?;
                edits.push(KeyedEdit::Insert { at, fields });
            }
            self.table_work().count(|c| {
                c.keys_compared += 2 * rows.len().saturating_sub(held_len) as u64;
            });
            let base = current.base();
            self.apply_keyed(KeyedReceipt { base, edits })?;
        }
        Ok(true)
    }

    /// Each root site has its own key prefix, so matches and moves never
    /// cross sites. A partial render supplies the old slots in order and
    /// the absolute new positions for just the sites being replaced.
    pub(super) fn replace_sites(
        &mut self,
        parent: SlotId,
        rows: Vec<Vec<Scalar>>,
        selected: Sites<'_>,
    ) -> Result<(), CoreFault> {
        let current = self.collection(parent).ok_or(CoreFault::InvalidPlan)?;
        let key_field = current.schema.key_field;
        let old_count = match selected {
            Some((ids, _)) => ids.len(),
            None => current.order().len() as usize,
        };
        let mut entries: Vec<OldEntry<'_>> = Vec::new();
        entries.try_reserve_exact(old_count)?;
        let mut sorted = true;
        let record = |(index, id)| {
            let row = current.row(id).ok_or(CoreFault::StaleBase)?;
            let key = match row.key(key_field) {
                Some(Scalar::Utf8(s)) => s.as_str(),
                _ => return Err(CoreFault::TypeMismatch),
            };
            sorted = sorted && entries.last().is_none_or(|prev| prev.key <= key);
            entries.push(OldEntry {
                key,
                index,
                id,
                row,
                claimed: 0,
            });
            Ok::<_, CoreFault>(())
        };
        previous(current, selected)
            .enumerate()
            .try_for_each(record)?;
        // Charge the held keys and both matching and placing the wanted rows.
        self.table_work()
            .count(|c| c.keys_compared += (entries.len() + 2 * rows.len()) as u64);

        if !sorted {
            entries.small_sort_by(|a, b| a.key.cmp(b.key).then_with(|| a.index.cmp(&b.index)));
        }
        // Each old position has one bit until its row is placed. Most sites fit on the stack.
        let mut inline = [0u64; 4];
        let mut spill = Vec::new();
        let words = old_count.div_ceil(64);
        let remaining = if words <= inline.len() {
            &mut inline[..words]
        } else {
            spill.try_reserve_exact(words)?;
            spill.resize(words, 0);
            &mut spill[..]
        };

        // Match the nth requested occurrence to the nth held occurrence. No valid
        // index can reach u32::MAX because the collection length fits in a u32.
        let mut matched = Vec::new();
        matched.try_reserve_exact(rows.len())?;
        let mut kept = 0;
        for row in &rows {
            let key = text_key(row, key_field).ok_or(CoreFault::TypeMismatch)?;
            let start = entries.partition_point(|e| e.key < key);
            let mut found = u32::MAX;
            if let Some(first) = entries.get(start).filter(|e| e.key == key) {
                let next = start + first.claimed;
                if let Some(entry) = entries.get(next).filter(|e| e.key == key) {
                    let index = entry.index;
                    remaining[index / 64] |= 1 << (index % 64);
                    entries[start].claimed += 1;
                    kept += 1;
                    found = next as u32;
                }
            }
            matched.push(found);
        }
        let mut edits = Vec::new();
        edits.try_reserve_exact(old_count - kept + (rows.len() - kept))?;
        if kept < old_count {
            // Retire in display order without sorting or looking up the old rows again.
            let retire = |(i, id): (usize, SlotId)| {
                if remaining[i / 64] & (1 << (i % 64)) == 0 {
                    edits.push(KeyedEdit::Delete(id));
                }
            };
            previous(current, selected).enumerate().for_each(retire);
        }
        let mut word = 0;
        for (i, (row, index)) in rows.into_iter().zip(matched).enumerate() {
            let at = position(selected, i)?;
            if let Some(entry) = entries.get(index as usize) {
                let id = entry.id;
                while remaining[word] == 0 {
                    word += 1;
                }
                let first = word * 64 + remaining[word].trailing_zeros() as usize;
                if first != entry.index {
                    edits.try_reserve(1)?;
                    edits.push(KeyedEdit::Move {
                        id,
                        dest_after_removal: at,
                    });
                }
                remaining[entry.index / 64] &= !(1 << (entry.index % 64));
                if !entry.row.equals_fields(&row) {
                    edits.try_reserve(1)?;
                    edits.push(KeyedEdit::Update { id, fields: row });
                }
            } else {
                edits.try_reserve(1)?;
                edits.push(KeyedEdit::Insert { at, fields: row });
            }
        }
        if edits.is_empty() {
            return Ok(());
        }
        let base = current.base();
        drop(entries);
        self.apply_keyed(KeyedReceipt { base, edits })
    }
}
