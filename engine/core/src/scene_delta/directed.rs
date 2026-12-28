use crate::{
    shared::{Handle, Pool},
    slot::SLOT_LIMIT,
    CoreFault,
};
#[cfg(debug_assertions)]
use alloc::rc::Rc;
#[cfg(debug_assertions)]
use core::cell::Cell;

const WORDS: usize = 64;
const PAGE_SLOTS: u32 = (WORDS * 64) as u32;
const SET_PAGES: usize = (SLOT_LIMIT / PAGE_SLOTS) as usize;
const _: () = assert!(SLOT_LIMIT % PAGE_SLOTS == 0);

#[derive(Clone)]
struct Page {
    words: [u64; WORDS],
    count: u16,
}

impl Default for Page {
    fn default() -> Self {
        Self {
            words: [0; WORDS],
            count: 0,
        }
    }
}

/// The nodes that a set names.
#[derive(Clone, Copy)]
pub(super) enum Members {
    /// A node with a parent.
    Directed,
    /// A node that [`Properties::navigates`](super::Properties::navigates) accepts.
    Pane,
    /// A node with an `id`, which a command can name.
    Named,
}

#[derive(Clone, Default)]
struct Dir {
    pages: [Option<Handle<Page>>; SET_PAGES],
    /// In the root, which is the directory of the directed slots, those of the other sets.
    others: [Option<Handle<Dir>>; 2],
}

fn place(slot: u32) -> (usize, usize) {
    ((slot / PAGE_SLOTS) as usize, (slot % PAGE_SLOTS) as usize)
}

/// Persistent paged bitmaps of slots, one for each kind of [`Members`], backed by fallible
/// [`Pool`]s. A set has a directory from its first member on. Cloning retains only the root
/// handle (zero heap allocations).
#[derive(Clone, Default)]
pub(super) struct NodeSets {
    pages: Pool<Page>,
    dir: Pool<Dir>,
    #[cfg(debug_assertions)]
    row_reads: Rc<Cell<u64>>,
    root: Option<Handle<Dir>>,
}

impl NodeSets {
    pub(super) fn give_back(&self) {
        self.pages.give_back();
        self.dir.give_back();
    }

    #[cfg(debug_assertions)]
    pub(super) fn row_reads(&self) -> u64 {
        self.row_reads.get()
    }

    #[cfg(debug_assertions)]
    pub(super) fn reclaims(&self) -> u64 {
        self.pages.reclaims() + self.dir.reclaims()
    }

    fn read<R>(&self, set: Members, read: impl FnOnce(&Dir) -> R) -> Option<R> {
        self.root.as_ref()?.read(|root| match set {
            Members::Directed => Some(read(root)),
            Members::Pane => Some(root.others[0].as_ref()?.read(read)),
            Members::Named => Some(root.others[1].as_ref()?.read(read)),
        })
    }

    #[inline]
    pub(super) fn contains(&self, set: Members, slot: u32) -> bool {
        let (p, bit) = place(slot);
        let page = |d: &Dir| {
            let page = d.pages.get(p)?.as_ref()?;
            Some(page.read(|pg| (pg.words[bit / 64] & (1u64 << (bit % 64))) != 0))
        };
        let found = self.read(set, page).flatten().unwrap_or(false);
        #[cfg(debug_assertions)]
        if found {
            self.row_reads.set(self.row_reads.get().saturating_add(1));
        }
        found
    }

    /// The caller checked that membership changes.
    pub(super) fn set(&mut self, set: Members, slot: u32, present: bool) -> Result<(), CoreFault> {
        if slot >= SLOT_LIMIT {
            return Err(CoreFault::OutOfBounds);
        }
        let other = match set {
            Members::Directed => {
                let mut root = self.root.take();
                let changed = self.change(&mut root, slot, present);
                self.root = root;
                return changed;
            }
            Members::Pane => 0,
            Members::Named => 1,
        };
        // Take the directory out of a private root: another handle would make it look shared.
        let sole = self.root.as_ref().filter(|root| root.sole());
        let mut dir = match (sole, &self.root) {
            (Some(root), _) => root.write(|d| d.others[other].take()),
            (None, Some(root)) => root.read(|d| d.others[other].clone()),
            (None, None) => None,
        };
        let changed = self.change(&mut dir, slot, present);
        if let Some(root) = sole {
            root.write(|d| d.others[other] = dir);
            return changed;
        }
        changed?;
        let mut root = match &self.root {
            Some(root) => root.read(Clone::clone),
            None => Dir::default(),
        };
        root.others[other] = dir;
        self.root = Some(self.dir.put(root)?);
        Ok(())
    }

    /// Change one slot of a directory, in place if it is private. A refusal leaves it as it was.
    fn change(
        &self,
        dir: &mut Option<Handle<Dir>>,
        slot: u32,
        present: bool,
    ) -> Result<(), CoreFault> {
        let (p, bit) = place(slot);
        let w = bit / 64;
        let mask = 1u64 << (bit % 64);
        // Borrow through the directory. Retaining its handle would make even a
        // private page look shared for the duration of the edit.
        let next_page = {
            let held = dir.as_ref().map(Handle::get);
            let page = held.as_ref().and_then(|d| d.pages[p].as_ref());
            debug_assert_ne!(
                page.is_some_and(|h| h.read(|pg| pg.words[w] & mask != 0)),
                present
            );
            let update = |pg: &mut Page| {
                if present {
                    pg.words[w] |= mask;
                    pg.count += 1;
                } else {
                    pg.words[w] &= !mask;
                    pg.count -= 1;
                }
            };
            match page {
                Some(h) if !present && h.read(|pg| pg.count == 1) => None,
                Some(h) if dir.as_ref().is_some_and(Handle::sole) && h.sole() => {
                    h.write(update);
                    return Ok(());
                }
                _ => {
                    let mut next = page.map(|h| h.read(Clone::clone)).unwrap_or_default();
                    update(&mut next);
                    Some(self.pages.put(next)?)
                }
            }
        };
        match dir {
            Some(dir) if dir.sole() => {
                dir.write(|d| d.pages[p] = next_page);
            }
            _ => {
                let mut copy = match dir {
                    Some(dir) => dir.read(Clone::clone),
                    None => Dir::default(),
                };
                copy.pages[p] = next_page;
                *dir = Some(self.dir.put(copy)?);
            }
        }
        Ok(())
    }

    /// Visit each slot of one set in order.
    pub(super) fn for_each(&self, set: Members, mut visit: impl FnMut(u32)) {
        self.read(set, |d| {
            for (start, page) in (0u32..).step_by(PAGE_SLOTS as usize).zip(&d.pages) {
                let Some(page) = page else {
                    continue;
                };
                page.read(|pg| {
                    for (base, &word) in (start..).step_by(64).zip(&pg.words) {
                        let mut rest = word;
                        while rest != 0 {
                            visit(base + rest.trailing_zeros());
                            rest &= rest - 1;
                        }
                    }
                });
            }
        });
    }

    /// The number of directed slots before `slot`.
    pub(super) fn rank(&self, slot: u32) -> u32 {
        let (p, bit) = place(slot);
        let rank = self.read(Members::Directed, |d| {
            let mut total = 0u32;
            for page in d.pages.iter().take(p).flatten() {
                total += page.read(|pg| u32::from(pg.count));
            }
            if let Some(Some(page)) = d.pages.get(p) {
                total += page.read(|pg| {
                    let w = bit / 64;
                    let mut n = 0u32;
                    for &word in &pg.words[..w] {
                        n += word.count_ones();
                    }
                    let b = bit % 64;
                    if b != 0 {
                        n += (pg.words[w] & ((1u64 << b) - 1)).count_ones();
                    }
                    n
                });
            }
            total
        });
        rank.unwrap_or(0)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_the_first_change_to_a_shared_page_copies_it() {
        use Members::{Directed, Named, Pane};
        let mut set = NodeSets::default();
        for slot in [0, 63, 64, 4095, 4096, SLOT_LIMIT - 1] {
            set.set(Directed, slot, true).unwrap();
        }
        assert_eq!(set.pages.allocated_slots(), 3);
        let held = set.clone();
        set.set(Directed, 63, false).unwrap();
        set.set(Directed, 128, true).unwrap();
        set.set(Directed, 4095, false).unwrap();
        assert_eq!(set.pages.allocated_slots(), 4);
        assert_eq!(set.rank(4096), 3);
        assert_eq!(held.rank(4096), 4);
        assert_eq!(set.rank(SLOT_LIMIT), 5);
        assert!(held.contains(Directed, 63) && !set.contains(Directed, 63));
        assert!(!held.contains(Directed, 128) && set.contains(Directed, 128));
        // A change to one set leaves the others as they are.
        set.set(Pane, 0, true).unwrap();
        set.set(Named, SLOT_LIMIT - 1, true).unwrap();
        assert_eq!(set.rank(SLOT_LIMIT), 5);
        assert_eq!(slots(&set, Directed), [0, 64, 128, 4096, SLOT_LIMIT - 1]);
        assert_eq!(slots(&set, Pane), [0]);
        assert_eq!(slots(&set, Named), [SLOT_LIMIT - 1]);
    }

    fn slots(set: &NodeSets, of: Members) -> alloc::vec::Vec<u32> {
        let mut slots = alloc::vec::Vec::new();
        set.for_each(of, |slot| slots.push(slot));
        slots
    }

    #[test]
    fn a_set_without_members_holds_no_directory() {
        use Members::{Directed, Named, Pane};
        let mut set = NodeSets::default();
        set.set(Directed, 1, true).unwrap();
        assert_eq!(set.dir.allocated_slots(), 1);
        set.set(Pane, 2, true).unwrap();
        assert_eq!(set.dir.allocated_slots(), 2);
        // A held clone keeps its members while the set changes.
        let held = set.clone();
        set.set(Pane, 3, true).unwrap();
        set.set(Named, 4, true).unwrap();
        assert_eq!(slots(&held, Pane), [2]);
        assert!(slots(&held, Named).is_empty());
        assert_eq!(slots(&set, Pane), [2, 3]);
        assert_eq!(slots(&set, Named), [4]);
        assert_eq!(slots(&set, Directed), [1]);
    }

    #[test]
    fn a_refused_page_leaves_the_set_as_it_was() {
        let mut set = NodeSets::default();
        set.set(Members::Directed, 0, true).unwrap();
        set.pages.refuse_page();
        let mut firsts = (0..SLOT_LIMIT).step_by(PAGE_SLOTS as usize);
        let held: alloc::vec::Vec<u32> = firsts
            .by_ref()
            .take_while(|&slot| set.set(Members::Named, slot, true).is_ok())
            .collect();
        assert_eq!(held.len(), 15);
        assert_eq!(slots(&set, Members::Named), held);
    }
}
