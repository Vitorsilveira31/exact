//! The places of a grid of tiles (`LLP 1215.004` D4).
//!
//! The tiles have one size and are all mounted, so a tile that moves takes the box of another.

use super::*;

/// Layout rounds equal tiles and rows apart by less than one logical pixel.
const ROUNDING: f64 = 1.0;

/// How far an item moves to make room. Only a build with tiles has a sideways part.
#[derive(Debug, Clone, Copy, Default)]
pub(super) struct Shift {
    #[cfg(all(feature = "tiles", any(not(exact_core_product), exact_tile_reorder)))]
    pub(super) x: f64,
    pub(super) y: f64,
}

impl Shift {
    pub(super) fn new(x: f64, y: f64) -> Self {
        #[cfg(not(all(feature = "tiles", any(not(exact_core_product), exact_tile_reorder))))]
        let _ = x;
        Self {
            #[cfg(all(feature = "tiles", any(not(exact_core_product), exact_tile_reorder)))]
            x,
            y,
        }
    }

    pub(super) fn x(self) -> f64 {
        #[cfg(all(feature = "tiles", any(not(exact_core_product), exact_tile_reorder)))]
        return self.x;
        #[cfg(not(all(feature = "tiles", any(not(exact_core_product), exact_tile_reorder))))]
        0.0
    }
}

/// The list `node` when it is a grid. A build without tiles does not look.
pub(super) fn grid(lists: &BTreeMap<u64, ReorderListDesc>, node: u64) -> Option<&ReorderListDesc> {
    let tiles = cfg!(all(
        feature = "tiles",
        any(not(exact_core_product), exact_tile_reorder)
    ));
    let list = tiles.then(|| lists.get(&node)).flatten();
    list.filter(|list| list.is_grid())
}

impl ReorderListDesc {
    fn tiles(&self) -> &[[f64; 2]] {
        #[cfg(all(feature = "tiles", any(not(exact_core_product), exact_tile_reorder)))]
        return &self.tiles;
        #[cfg(not(all(feature = "tiles", any(not(exact_core_product), exact_tile_reorder))))]
        &[]
    }

    pub(super) fn is_grid(&self) -> bool {
        !self.tiles().is_empty()
    }

    /// The left edge and width of the tile at `pos`.
    pub(super) fn tile(&self, pos: usize) -> Option<[f64; 2]> {
        self.tiles().get(pos).copied()
    }

    /// The place of the tile `held`, and the one it takes in front of `before`.
    pub(super) fn place(&self, held: &str, before: Option<&str>) -> Option<(usize, usize)> {
        let at = |key: &str| self.slots.iter().position(|s| s.key == key);
        let from = at(held)?;
        // The neighbour can leave during the drag. The tile then goes back to its own place.
        let to = before.map_or(Some(self.slots.len()), at).unwrap_or(from);
        Some((from, if to > from { to - 1 } else { to }))
    }

    /// The gap at the box nearest to a tile with its top left at `point`, in document
    /// coordinates. A grid with a tile that is not mounted has no answer.
    pub(super) fn nearest_gap(
        &self,
        held: &str,
        before: Option<&str>,
        point: [f64; 2],
    ) -> Option<Option<&str>> {
        let (from, current) = self.place(held, before)?;
        if self.slots.len() != self.total_count || self.tiles_differ(from) {
            return None;
        }
        let corner = |i: usize| Some([self.tile(i)?[0], self.slots[i].y]);
        let size = [self.tile(from)?[1], self.slots[from].height];
        // Choose the row first. A short last row owns the space past its last tile.
        let nearest = |axis: usize, row: Option<f64>| {
            let held = corner(current)?[axis];
            let band = (size[axis] * 0.12).min(5.0);
            let mut best = (current, f64::INFINITY);
            for i in 0..self.slots.len() {
                let corner = corner(i)?;
                if row.is_some_and(|row| (corner[1] - row).abs() >= ROUNDING) {
                    continue;
                }
                // The place it has keeps the tile through the band on either side of a midpoint.
                let stays = (corner[axis] - held).abs() < ROUNDING;
                let distance =
                    (corner[axis] - point[axis]).abs() - if stays { 2.0 * band } else { 0.0 };
                if distance < best.1 {
                    best = (i, distance);
                }
            }
            Some(best.0)
        };
        let row = corner(nearest(1, None)?)?[1];
        let to = nearest(0, Some(row))?;
        let next = if to < from { to } else { to + 1 };
        Some(self.slots.get(next).map(|s| s.key.as_str()))
    }

    /// Whether a tile has another size than the one at `pos`, so that boxes cannot be exchanged.
    fn tiles_differ(&self, pos: usize) -> bool {
        let size = |i: usize| self.tile(i).map(|tile| [tile[1], self.slots[i].height]);
        let own = size(pos);
        (0..self.slots.len()).any(|i| {
            let apart = |(own, other): ([f64; 2], [f64; 2])| {
                (own[0] - other[0]).abs() >= ROUNDING || (own[1] - other[1]).abs() >= ROUNDING
            };
            own.zip(size(i)).is_none_or(apart)
        })
    }

    /// How far each other tile moves when `held` goes in front of `before`.
    pub(super) fn make_room(&self, held: &str, before: Option<&str>) -> BTreeMap<u64, Shift> {
        let Some((from, to)) = self.place(held, before) else {
            return BTreeMap::new();
        };
        let moved = |i: usize| {
            let next = if i > from && i <= to {
                i - 1
            } else if i < from && i >= to {
                i + 1
            } else {
                return None;
            };
            let (here, there) = (self.slot_rect(i), self.slot_rect(next));
            let shift = Shift::new(there[0] - here[0], there[1] - here[1]);
            Some((self.slots[i].row_node, shift))
        };
        (0..self.slots.len()).filter_map(moved).collect()
    }
}
