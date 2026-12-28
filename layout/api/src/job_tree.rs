//! Optional mutation services. A read-only layout tree supplies its document directly.
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use crate::*;

/// The writes of one session advance epochs and journal removed nodes.
pub trait TreeMutations {
    /// Removal journal drained by the job after writes.
    fn removed_nodes(&mut self) -> &mut Vec<NodeKey>;
    fn begin_turn(&mut self) -> Epoch;
    fn turn(&self) -> Epoch;
    fn touch_local(&mut self, node: NodeKey);
    /// Gives the page of `root` this height for a layout outside a turn. `again`: something is
    /// laid out already.
    fn turn_page(&mut self, root: NodeKey, height: Option<LayoutUnit>, again: bool);
}

impl TreeMutations for SimpleTree {
    fn removed_nodes(&mut self) -> &mut Vec<NodeKey> {
        self.removed.get_or_insert_with(Vec::new)
    }
    fn begin_turn(&mut self) -> Epoch {
        // An edit made outside a turn can copy or drop any length, so the calculations
        // stored so far stay as long as the tree.
        let stored = self.calc.expressions.len();
        if let Some(owners) = &mut self.calc.owners {
            owners.restart(stored);
        }
        self.begin_turn()
    }
    fn turn(&self) -> Epoch {
        self.turn()
    }
    fn touch_local(&mut self, node: NodeKey) {
        self.touch_local(node)
    }
    fn turn_page(&mut self, root: NodeKey, height: Option<LayoutUnit>, again: bool) {
        if !self.contains(root) || !self.has_pages(root) {
            return;
        }
        let height = Some(height);
        let old = self.set_page(root, height);
        if old == height || old.is_none() && !again {
            return;
        }
        let readers = self.page_readers(root);
        if !readers.is_empty() {
            self.begin_turn();
        }
        for node in readers {
            self.touch(node);
        }
    }
}
