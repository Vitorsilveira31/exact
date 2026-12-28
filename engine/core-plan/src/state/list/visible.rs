//! The rows of a virtualized list that show, for `scroll.visibleKeys` of `exactGeometry`
//! (LLP 1172.002).
//!
//! A row shows by the share of its area that lies inside the list's port and inside every ancestor
//! that clips, as an Intersection Observer measures it. Only a mounted row has a box from layout, and
//! only that box counts: the estimate for a row that is not mounted says nothing about what a person
//! sees.
use super::*;
use crate::state::splits::OwnerBlock;

const UNIT: f64 = 1. / 64.;

/// Edges in points: left, top, right, bottom.
type Edges = [f64; 4];

/// The rows that show, and the offsets of the list between which the same rows show. There is no
/// interval when an offset near the current one already changes them.
pub(in crate::state) struct Shown {
    pub(in crate::state) keys: Rc<[Value]>,
    pub(in crate::state) quiet: Option<(f64, f64)>,
}

fn cut(clip: &mut Edges, [x, y]: [f64; 2], [left, top, right, bottom]: Edges) {
    *clip = [
        clip[0].max(left - x),
        clip[1].max(top - y),
        clip[2].min(right - x),
        clip[3].min(bottom - y),
    ];
}

impl List {
    /// The keys of the mounted rows that the list still has.
    pub(in crate::state) fn mounted_keys(&self) -> impl Iterator<Item = &Value> {
        self.mounted
            .iter()
            .filter_map(|mounted| match mounted.child {
                Child::Row(row) => Some(&self.get_row(row)?.key),
                Child::Space(..) => None,
            })
    }
}

impl<const DATA: bool, const SELECT: u32> Session<DATA, SELECT> {
    /// Whether the rows of a list wait to be measured. Its reading stays until they are.
    pub(in crate::state) fn rows_unsettled(&self, id: SlotId) -> bool {
        self.window_preparation(id).is_some()
    }

    /// The part of the list's own box that no ancestor cuts away, in the coordinates of that box.
    fn list_clip(
        &self,
        list: SlotId,
        document: Option<OwnerBlock>,
        travel: &impl Fn(&Self, SlotId) -> [f64; 2],
    ) -> Option<Edges> {
        let panes = &self.state.as_ref()?.split_saved_styles;
        let mut clip = [
            f64::NEG_INFINITY,
            f64::NEG_INFINITY,
            f64::INFINITY,
            f64::INFINITY,
        ];
        // Where the list's box starts in the box of `id`, after `id` has scrolled.
        let (mut id, mut at) = (list, [0.; 2]);
        loop {
            let overflow = self.core.computed_style(id)?.overflow;
            let scroller = self.core.is_scroller(id);
            // A visible axis beside one that scrolls or hides computes to `auto`.
            let clips = |axis: usize| {
                scroller || overflow[axis] != 0 || matches!(overflow[1 - axis], 1..=3)
            };
            if clips(0) || clips(1) {
                let port = self.core.scroll_port(id)?;
                let [left, top, width, height] =
                    [port.left, port.top, port.width, port.height].map(f64::from);
                let mut port = [left, top, left + width, top + height];
                for axis in [0, 1] {
                    if !clips(axis) {
                        port[axis] = f64::NEG_INFINITY;
                        port[axis + 2] = f64::INFINITY;
                    }
                }
                cut(&mut clip, at, port);
            }
            let (bounds, parent) = self.core.geometry_box(id)?;
            at[0] += f64::from(bounds.x) * UNIT;
            at[1] += f64::from(bounds.y) * UNIT;
            let (owner, covered) = panes.pane(id);
            if covered {
                return Some([0.; 4]);
            }
            let Some(parent) = parent.filter(|_| owner.is_none()) else {
                let size = owner.or(document)?.size;
                let [width, height] = [size.width, size.height].map(|n| f64::from(n) * UNIT);
                cut(&mut clip, at, [0., 0., width, height]);
                return Some(clip);
            };
            id = parent;
            let [x, y] = travel(self, id);
            at = [at[0] - x, at[1] - y];
        }
    }

    /// The keys of the rows that show at least `threshold` of their area, or any of it for zero.
    pub(in crate::state) fn shown_rows(
        &self,
        id: SlotId,
        threshold: f64,
        document: Option<OwnerBlock>,
        travel: &impl Fn(&Self, SlotId) -> [f64; 2],
    ) -> Option<Shown> {
        let list = self.list(id)?;
        // A list without rows is never measured. It shows none of them once it is laid out.
        if list.len() != 0 {
            list.port?;
        }
        let (offset, _) = self.window_position(id)?;
        let offset = crate::vocab::float::floor(offset / UNIT + 0.5) * UNIT;
        let mut clip = self.list_clip(id, document, travel)?;
        // The window counts along `y`, so a horizontal list has its sides turned.
        let across = list.options.across();
        if across {
            clip = [clip[1], clip[0], clip[3], clip[2]];
        }
        let [left, top, right, bottom] = clip;
        let (mut keys, mut lo, mut hi) = (Vec::new(), f64::NEG_INFINITY, f64::INFINITY);
        for mounted in list.mounted.iter() {
            let (Child::Row(row), Some(slot)) = (mounted.child, mounted.slot) else {
                continue;
            };
            let (bounds, _) = self.core.geometry_box(slot)?;
            if bounds.width <= 0 || bounds.height <= 0 {
                continue;
            }
            let [x, y, width, height] =
                [bounds.x, bounds.y, bounds.width, bounds.height].map(|n| f64::from(n) * UNIT);
            let [x, y, width, height] = if across {
                [y, x, height, width]
            } else {
                [x, y, width, height]
            };
            let across = (right.min(x + width) - left.max(x)).max(0.) / width;
            let down = |at: f64| (bottom.min(y - at + height) - top.max(y - at)).max(0.) / height;
            let share = across * down(offset);
            if share > 0. && share >= threshold {
                let key = &list.row(row).key;
                keys.push(key.clone());
            }
            // The row enters or leaves where it shows just enough of its height.
            let need = if across > 0. {
                threshold / across * height
            } else {
                f64::INFINITY
            };
            if need > height.min(bottom - top) {
                continue;
            }
            for edge in [y + need - bottom, y + height - need - top] {
                if edge > offset {
                    hi = hi.min(edge - UNIT);
                } else {
                    lo = lo.max(edge + UNIT);
                }
            }
        }
        Some(Shown {
            keys: keys.into(),
            // A list that rests on an edge has it on one side, so the next offset can differ.
            quiet: (lo < hi && (lo..=hi).contains(&offset)).then_some((lo, hi)),
        })
    }

    /// Whether `ancestor` holds this list, so that its scroll moves the rows.
    pub(in crate::state) fn holds(&self, ancestor: SlotId, list: SlotId) -> bool {
        let up = |&id: &SlotId| self.core.geometry_box(id)?.1;
        core::iter::successors(up(&list), up).any(|id| id == ancestor)
    }
}
