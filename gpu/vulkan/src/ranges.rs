//! Piecewise constant access state. Each entry starts a run that ends at the next key.
use std::{collections::BTreeMap, ops::Range};

#[derive(Clone, Default)]
pub(super) struct Ranges<T>(BTreeMap<u64, T>);

impl<T: Copy + Default + Eq> Ranges<T> {
    fn split(&mut self, at: u64) {
        let prior = self.0.range(..at).next_back().map(|(_, v)| *v);
        self.0
            .entry(at)
            .or_insert_with(|| prior.unwrap_or_default());
    }

    pub fn visit(&mut self, range: Range<u64>, mut update: impl FnMut(Range<u64>, &mut T)) {
        if range.is_empty() {
            return;
        }
        // Repeated reads of a slice inside an existing run need no tree edits.
        if self.0.range(range.start + 1..range.end).next().is_none() {
            let old = self
                .0
                .range(..=range.start)
                .next_back()
                .map_or(T::default(), |(_, v)| *v);
            let mut new = old;
            update(range.clone(), &mut new);
            if new == old {
                return;
            }
            self.split(range.end);
            self.0.insert(range.start, new);
        } else {
            self.split(range.start);
            self.split(range.end);
            let mut runs = self.0.range_mut(range.clone()).peekable();
            while let Some((&start, state)) = runs.next() {
                let end = runs.peek().map_or(range.end, |(end, _)| **end);
                update(start..end, state);
            }
        }
        // Adjacent uploads often leave identical state. Keep no boundary between them.
        let mut prior = self
            .0
            .range(..range.start)
            .next_back()
            .map_or(T::default(), |(_, v)| *v);
        let mut redundant = Vec::new();
        for (&at, &value) in self.0.range(range.start..=range.end) {
            if prior == value {
                redundant.push(at);
            }
            prior = value;
        }
        for at in redundant {
            self.0.remove(&at);
        }
    }
}

#[test]
fn partial_updates_preserve_both_tails_and_merge_equal_neighbors() {
    let mut runs = Ranges::default();
    runs.visit(0..64, |_, v| *v = 1);
    let mut pending = runs.clone();
    pending.visit(8..24, |_, v| *v = 2);
    pending.visit(24..32, |_, v| *v = 2);
    let mut seen = vec![];
    pending.visit(4..36, |r, v| seen.push((r, *v)));
    assert_eq!(seen, [(4..8, 1), (8..32, 2), (32..36, 1)]);
    runs.visit(0..64, |r, v| assert_eq!((r, *v), (0..64, 1)));
    pending.visit(0..64, |_, v| *v = 0);
    assert!(pending.0.is_empty());
}

#[test]
fn overlapping_reads_and_writes_match_a_byte_oracle() {
    let mut runs = Ranges::<u32>::default();
    let mut bytes = [0; 128];
    for i in 0..512 {
        let start = i * 37 % 96;
        let end = start + i % 33;
        runs.visit(start..end, |part, state| {
            assert!(start <= part.start && part.end <= end);
            for byte in &mut bytes[part.start as usize..part.end as usize] {
                assert_eq!(*byte, *state);
                *byte = if i % 3 == 0 { 1 } else { *byte | 2 };
            }
            *state = if i % 3 == 0 { 1 } else { *state | 2 };
        });
        runs.visit(0..128, |part, state| {
            assert!(
                bytes[part.start as usize..part.end as usize]
                    .iter()
                    .all(|b| b == state)
            );
        });
    }
}
