//! The paint order of a projected tree and the inputs that can change it (LLP 1172.023.000 R15).
use crate::{PaintOrder, Side, Tables};
use exact_schema::paint_order::{contribution, place, place_by_order, Child, Own, Potentials};
use std::collections::BTreeMap;

#[derive(Default)]
pub struct Stacking {
    rows: Vec<(Own, Potentials)>,
    /// The fixed boxes, by index.
    fixed: Vec<usize>,
    /// The boxes that hold them, by index.
    holders: Vec<usize>,
}

/// What a row is to `position="fixed"`.
#[derive(Clone, Copy, Default, PartialEq, Eq)]
pub struct Fixed {
    pub is: bool,
    /// It contains the fixed boxes inside it, which move with its content.
    pub holds: bool,
}

/// The row's contribution to its parent's stacking and whether its children are items.
#[derive(Clone, Copy, PartialEq, Eq)]
pub struct Inputs(pub Own, pub bool, pub Fixed);

impl Inputs {
    pub fn has_effect(self) -> bool {
        self.0 != Own::default()
    }

    pub fn own_eq(self, other: Self) -> bool {
        self.0 == other.0 && self.2 == other.2
    }
}

/// A fixed box whose holder is not its parent.
struct Moved {
    index: usize,
    node: u32,
    own: (Own, Potentials),
    holder: usize,
    /// The holder's child that it is written in.
    under: u32,
}

impl Stacking {
    pub fn with_capacity(cap: usize) -> Self {
        Self { rows: Vec::with_capacity(cap), ..Self::default() }
    }

    pub fn visit(&mut self, inputs: Inputs) {
        if inputs.2.is {
            self.fixed.push(self.rows.len());
        }
        if inputs.2.holds {
            self.holders.push(self.rows.len());
        }
        self.rows.push((inputs.0, Potentials::default()));
    }

    /// Take each fixed box out of its parent's list and find its holder. Return the bits of
    /// `PaintOrder.policy` that say where each is drawn.
    fn lift(&mut self, tables: &Tables, moved: &mut Vec<Moved>) -> Vec<(u32, u32)> {
        // The ancestors of the item at hand, each with the number of its children to come.
        let mut open: Vec<(usize, usize)> = Vec::new();
        let mut places = Vec::with_capacity(self.fixed.len());
        let mut fixed = core::mem::take(&mut self.fixed).into_iter().peekable();
        for (index, item) in tables.items.iter().enumerate() {
            while open.last().is_some_and(|&(_, left)| left == 0) {
                open.pop();
            }
            if let Some((_, left)) = open.last_mut() {
                *left -= 1;
            }
            if fixed.next_if_eq(&index).is_some() {
                let node = item.node.node;
                let holder =
                    open.iter().rposition(|(at, _)| self.holders.binary_search(at).is_ok());
                // Without one, the root holds it and the window contains it.
                let up = holder.unwrap_or(0);
                let levels = (open.len() - up) as u32;
                if holder.is_none() || levels > 1 {
                    places.push((node, PaintOrder::place(holder.is_none(), levels)));
                }
                if let Some(&(under, _)) = open.get(up + 1) {
                    let outside = Own { outside: true, ..Own::default() };
                    let mut own = core::mem::replace(&mut self.rows[index].0, outside);
                    // The outermost stacking context that it is written in sets its level.
                    let mut between = open[up + 1..].iter().map(|&(at, _)| {
                        let lifted = moved.iter().find(|m| m.index == at);
                        lifted.map_or(self.rows[at].0, |m| m.own.0)
                    });
                    if let Some(context) = between.find(|own| own.stacks) {
                        own.z = context.z;
                    }
                    moved.push(Moved {
                        index,
                        node,
                        own: (own, Potentials::default()),
                        holder: open[up].0,
                        under: tables.items[under].node.node,
                    });
                }
            }
            open.push((index, item.children.len()));
        }
        places
    }

    /// Install the sparse ranks and return the number of child comparisons.
    /// `ORDER` says whether the product links CSS `order`, and `FIXED` fixed boxes.
    pub fn publish<const ORDER: bool, const FIXED: bool>(mut self, tables: &mut Tables) -> u64 {
        let mut comparisons = 0;
        debug_assert_eq!(self.rows.len(), tables.items.len());
        let mut moved = Vec::new();
        let mut places = Vec::new();
        if FIXED && !self.fixed.is_empty() {
            places = self.lift(tables, &mut moved);
        }
        let rows = PaintOrder::of_mut(&mut tables.sides);
        rows.clear();
        // In reverse preorder, each finished subtree leaves one record at the
        // front of the processed suffix. The next parent's children are contiguous
        // in sibling order, even when their host numbers are sparse or reused.
        let mut first = self.rows.len();
        for (index, item) in tables.items.iter().enumerate().rev() {
            if item.children.is_empty() {
                first -= 1;
                self.rows[first] = self.rows[index];
                continue;
            }
            let end = first + item.children.len();
            let mut nodes = &item.children[..];
            let mut children = &self.rows[first..end];
            let held;
            if FIXED && moved.iter().any(|m| m.holder == index) {
                held = with_moved(nodes, children, moved.iter().filter(|m| m.holder == index));
                (nodes, children) = (&held.0, &held.1);
            }
            let ordered = ORDER && children.iter().any(|(own, _)| own.order != 0);
            let mut pot = Potentials { ordered, ..Potentials::default() };
            let placed = if ordered { place_by_order(children) } else { place(children) };
            for ((&node, &(own, potentials)), placed) in nodes.iter().zip(children).zip(placed) {
                let (rank, isolated) = (placed.rank, placed.isolated);
                let holds = isolated || potentials.ordered && !own.outside;
                if rank != 0 || holds || own.policy {
                    let row = PaintOrder::new(node, rank, holds.into(), own.policy.into());
                    rows.insert(row.key(), (row, String::new()));
                }
                let exports = contribution(&Child { own, isolated, potentials });
                pot.z |= exports.z;
                pot.level0 |= exports.level0;
            }
            comparisons += 2 * children.len() as u64;
            first = end - 1;
            self.rows[first] = (self.rows[index].0, pot);
            if FIXED {
                if let Some(m) = moved.iter_mut().find(|m| m.index == index) {
                    m.own.1 = pot;
                }
            }
        }
        for (node, place) in places {
            let fresh = || (PaintOrder::new(node, 0, 1, 0), String::new());
            rows.entry(node.into()).or_insert_with(fresh).0.policy |= place;
        }
        comparisons
    }
}

/// The children of a holder with each fixed box after the child that it is written in, which
/// is its place in tree order.
fn with_moved<'a>(
    nodes: &[u32],
    rows: &[(Own, Potentials)],
    moved: impl Iterator<Item = &'a Moved> + Clone,
) -> (Vec<u32>, Vec<(Own, Potentials)>) {
    let children = nodes.iter().copied().zip(rows.iter().copied());
    children
        .flat_map(|(node, row)| {
            let inside = moved.clone().filter(move |m| m.under == node);
            core::iter::once((node, row)).chain(inside.map(|m| (m.node, m.own)))
        })
        .unzip()
}

/// Count retained inputs written or copied in development builds.
#[cfg(debug_assertions)]
pub type Written = std::rc::Rc<std::cell::Cell<u64>>;
#[cfg(not(debug_assertions))]
pub type Written = ();

/// The stacking inputs a projection retains for rows whose declarations can change them.
/// Each entry inserted, and each entry a clone of the map copies, is counted as written.
#[derive(PartialEq)]
pub struct Retained<K> {
    inputs: BTreeMap<K, Inputs>,
    written: Written,
}

impl<K: Ord> Retained<K> {
    pub fn new(written: &Written) -> Self {
        Self { inputs: BTreeMap::new(), written: written.clone() }
    }

    pub fn insert(&mut self, id: K, inputs: Inputs) {
        self.count(1);
        self.inputs.insert(id, inputs);
    }

    pub fn remove(&mut self, id: &K) {
        self.inputs.remove(id);
    }

    pub fn get(&self, id: &K) -> Option<&Inputs> {
        self.inputs.get(id)
    }

    pub fn len(&self) -> usize {
        self.inputs.len()
    }

    pub fn is_empty(&self) -> bool {
        self.inputs.is_empty()
    }

    #[cfg_attr(not(debug_assertions), allow(unused_variables))]
    fn count(&self, entries: u64) {
        #[cfg(debug_assertions)]
        self.written.set(self.written.get() + entries);
    }
}

impl<K: Ord + Clone> Clone for Retained<K> {
    fn clone(&self) -> Self {
        self.count(self.inputs.len() as u64);
        Self { inputs: self.inputs.clone(), written: self.written.clone() }
    }
}
