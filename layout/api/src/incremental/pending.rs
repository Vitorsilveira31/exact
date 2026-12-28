//! The boxes a caller has asked again some of the questions it asked before, and not all.
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use crate::{no_std_collections::HashMap, pages::Pages, Epoch, FragmentArena, NodeKey};

/// The caller's epoch and run, and how many of the questions have matched.
pub(crate) type Matched = (Epoch, u64, u8);

/// The entries a map of 512 places holds: it moves half of them at most as it grows.
const FEW: usize = 448;

/// One entry for each such box, for one turn. A container that asks all its children one
/// question before the next has an entry for every child. A map holds the first `FEW`,
/// and pages the others, which grow without moving an entry.
#[derive(Default)]
pub(crate) struct PendingQuestions {
    few: HashMap<NodeKey, Matched>,
    rest: Option<Box<Pages<Matched>>>,
}

impl PendingQuestions {
    #[inline(always)]
    pub(crate) fn get(&self, node: &NodeKey) -> Option<Matched> {
        let few = (!self.few.is_empty()).then(|| self.few.get(node).copied());
        match (few.flatten(), &self.rest) {
            (None, Some(rest)) => rest.get(node).copied(),
            (few, _) => few,
        }
    }

    #[inline(always)]
    pub(crate) fn insert(&mut self, node: NodeKey, matched: Matched) {
        if self.few.len() < FEW && self.rest.is_none() {
            self.few.insert(node, matched);
        } else {
            self.insert_past_few(node, matched);
        }
    }

    #[cold]
    #[inline(never)]
    fn insert_past_few(&mut self, node: NodeKey, matched: Matched) {
        if let Some(entry) = self.few.get_mut(&node) {
            *entry = matched;
        } else {
            let rest = self.rest.get_or_insert_with(Default::default);
            rest.insert(node, matched);
        }
    }

    #[inline(always)]
    pub(crate) fn remove(&mut self, node: &NodeKey) -> Option<Matched> {
        let few = (!self.few.is_empty()).then(|| self.few.remove(node));
        match (few.flatten(), &mut self.rest) {
            (None, Some(rest)) => rest.remove(node),
            (few, _) => few,
        }
    }

    /// Leaves the pages to the arena, which frees one a step.
    pub(crate) fn retire(&mut self, arena: &FragmentArena) {
        if let Some(rest) = self.rest.take() {
            rest.retire(arena);
        }
    }

    /// Ends the turn. A map past `kept` places goes back to the allocator.
    pub(crate) fn clear(&mut self, kept: usize) {
        debug_assert!(self.rest.is_none(), "the arena has the pages");
        self.few.clear();
        if self.few.capacity() > kept {
            self.few = Default::default();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Every box of a wide container has an entry at once, is asked again, and gives its
    /// entry up, in the map and in the pages alike.
    #[test]
    fn a_box_has_one_entry_however_many_are_waiting() {
        let mut pending = PendingQuestions::default();
        let boxes = |from: u32| {
            (from..3_000).map(|i| NodeKey {
                index: i,
                generation: i % 3,
            })
        };
        for matched in [1, 2] {
            for node in boxes(0) {
                pending.insert(node, (Epoch(7), 9, matched));
            }
            assert_eq!(pending.few.len(), FEW);
        }
        for node in boxes(0) {
            assert_eq!(pending.get(&node), Some((Epoch(7), 9, 2)));
            assert_eq!(pending.remove(&node), Some((Epoch(7), 9, 2)));
            assert_eq!(pending.get(&node), None);
        }
        // A box left in the pages leaves with them, a page a step.
        for node in boxes(0) {
            pending.insert(node, (Epoch(8), 10, 1));
        }
        let arena = FragmentArena::default();
        pending.retire(&arena);
        pending.clear(64);
        assert!(boxes(0).all(|node| pending.get(&node).is_none()));
        assert!(arena.release_queue().drain(1) == 1 && !arena.release_queue().is_empty());
    }
}
