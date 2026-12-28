//! Where a host draws a `position="fixed"` box, which the scene keeps under the box it is
//! written in.
use crate::{PaintOrder, Side, Sides, Snapshot};
use std::borrow::Cow;

/// `PaintOrder.policy`: bit 0 says that only the host makes the node a stacking context.
/// Bit 1 says that the node stays in place while the box that draws it scrolls. The bits
/// above count the ancestors up to that box. They are zero for a node that its parent draws
/// in the usual way, and for a pinned root.
impl PaintOrder {
    pub fn place(pinned: bool, levels: u32) -> u32 {
        u32::from(pinned) << 1 | levels << 2
    }

    pub fn pinned(&self) -> bool {
        self.policy & 2 != 0
    }

    fn levels(&self) -> usize {
        (self.policy >> 2) as usize
    }
}

/// A fixed box that is not drawn as its parent's other children are.
#[derive(Clone, Debug, PartialEq)]
pub struct Fixed {
    pub node: u32,
    /// Whether it stays in place while its holder scrolls. A box that only escapes a
    /// scroller inside its holder moves with the holder's own content.
    pub pinned: bool,
    /// The boxes from its parent to the box that draws it among its own children.
    pub path: Vec<u32>,
}

impl Fixed {
    /// The box that draws it, or none for a root.
    pub fn holder(&self) -> Option<u32> {
        self.path.last().copied()
    }

    /// The child of the holder that it is written in, unless that is the box itself.
    pub fn under(&self) -> Option<u32> {
        self.path.iter().rev().nth(1).copied()
    }
}

/// The children that `id` draws: its own, without the fixed boxes that another box draws,
/// and the fixed boxes that it holds, each after the child that it is written in.
pub fn drawn<'a>(fixed: &[Fixed], id: u32, own: &'a [u32]) -> Cow<'a, [u32]> {
    let involved = |f: &Fixed| f.path.first() == Some(&id) || f.holder() == Some(id);
    if !fixed.iter().any(involved) {
        return own.into();
    }
    let mut children = Vec::with_capacity(own.len() + fixed.len());
    for &child in own {
        let moved = |f: &Fixed| f.node == child && f.under().is_some();
        if !fixed.iter().any(moved) {
            children.push(child);
        }
        let held = fixed.iter().filter(|f| f.holder() == Some(id) && f.under() == Some(child));
        children.extend(held.map(|f| f.node));
    }
    children.into()
}

impl Snapshot {
    /// The fixed boxes, in tree order.
    pub fn fixed(&self) -> Vec<Fixed> {
        self.fixed_in(&self.sides)
    }

    pub(crate) fn fixed_in(&self, sides: &Sides) -> Vec<Fixed> {
        let placed = PaintOrder::of(sides).values().map(|(row, _)| row);
        let mut fixed: Vec<_> = placed
            .filter(|row| row.policy > 1)
            .map(|row| Fixed {
                node: row.node,
                pinned: row.pinned(),
                path: core::iter::successors(self.parent(row.node), |&id| self.parent(id))
                    .take(row.levels())
                    .collect(),
            })
            .collect();
        fixed.sort_by_cached_key(|f| self.tree_place(f.node));
        fixed
    }

    /// The place of each box among its siblings, from the root down to `node`.
    fn tree_place(&self, node: u32) -> Vec<Option<usize>> {
        let mut place: Vec<_> = core::iter::successors(Some(node), |&id| self.parent(id))
            .map(|id| {
                let above = self.parent(id).and_then(|up| self.item(up));
                let siblings = above.map_or(self.roots(), |item| &item.children);
                siblings.iter().position(|&n| n == id)
            })
            .collect();
        place.reverse();
        place
    }
}
