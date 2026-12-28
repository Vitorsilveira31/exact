//! `border-radius="-exact-concentric"`: a corner whose arc has the centre of the arc in the same
//! corner of the box around it.
use super::{PaintInputs, Reader};
use alloc::vec::Vec;
use exact_core::SmallSort;
use exact_core::{scene_delta::TextNode, SlotId};

/// The horizontal and vertical radius of each corner, from the top left, clockwise.
pub type Corners = [[f32; 2]; 4];
/// The declaration that a mounted box draws.
pub type Declared<'a> = &'a dyn Fn(SlotId) -> Option<u32>;

const SQUARE: Corners = [[0.; 2]; 4];

/// The code for corners that follow the box around. The operation that sets such a corner holds
/// it, so an app without the value links none of it.
pub struct Following {
    resolve: fn(&Reader<'_>, Declared<'_>, &TextNode, &PaintInputs<'_>) -> Corners,
    /// Keep the boxes that still follow, and add those whose corners `differ` from the last ones
    /// shown to the rows that change. A box that was never shown does not differ.
    pub refresh: fn(
        &Reader<'_>,
        Declared<'_>,
        differ: &dyn Fn(SlotId, &Corners) -> bool,
        boxes: &mut Vec<SlotId>,
        changed: Option<&mut Vec<TextNode>>,
    ),
}

const FOLLOWING: Following = Following { resolve, refresh };

/// The corners of a box that follow the box around.
#[derive(Clone, Copy, Default)]
pub struct Concentric {
    corners: u8,
    code: Option<&'static Following>,
}

impl Concentric {
    /// Compare the box's corners at each publication, as for a corner that follows a box.
    pub(super) fn watch(&mut self) {
        self.code = Some(&FOLLOWING);
    }

    pub(super) fn follow(&mut self, corner: u8) {
        self.corners |= 1 << corner;
        self.watch();
    }
}

impl PaintInputs<'_> {
    /// Give the corners that follow the box around their radii. Returns the code if there are any.
    pub fn round(
        &mut self,
        core: &Reader<'_>,
        declared: Declared<'_>,
        row: &TextNode,
    ) -> Option<&'static Following> {
        let code = self.concentric.code?;
        self.corners = (code.resolve)(core, declared, row, self);
        Some(code)
    }
}

fn refresh(
    core: &Reader<'_>,
    declared: Declared<'_>,
    differ: &dyn Fn(SlotId, &Corners) -> bool,
    boxes: &mut Vec<SlotId>,
    changed: Option<&mut Vec<TextNode>>,
) {
    let reader = core.reader();
    boxes.small_sort();
    boxes.dedup();
    let Some(changed) = changed else {
        boxes.retain(|&id| reader.get(id).is_some());
        return;
    };
    boxes.retain(|&id| {
        let Some(row) = reader.get(id) else {
            return false;
        };
        let [.., width, height] = core.host_frame(&row);
        let paint = declared(id).and_then(|site| core.paint(site, &row, [width, height]));
        let Some(mut paint) = paint else {
            return false;
        };
        let follows = paint.round(core, declared, &row).is_some();
        if follows && differ(id, &paint.corners) && changed.iter().all(|row| row.id != id) {
            changed.push(row);
        }
        follows
    });
    changed.small_sort_by_key(|row| row.id);
}

/// The nearest box around with a round corner decides every corner. Until then
/// `input.corners` has the least radii. Transforms and scroll positions do not count.
fn resolve(
    core: &Reader<'_>,
    declared: Declared<'_>,
    row: &TextNode,
    input: &PaintInputs<'_>,
) -> Corners {
    if input.concentric.corners == 0 {
        return input.corners;
    }
    let [mut left, mut top, width, height] = core.host_frame(row);
    let mut out = input.corners;
    let around = |row: &TextNode| core.reader().get(row.layout?.parent?);
    let mut next = around(row);
    while let Some(outer) = next {
        let [x, y, w, h] = core.host_frame(&outer);
        let corners = declared(outer.id)
            .and_then(|site| core.paint(site, &outer, [w, h]))
            .map_or(SQUARE, |mut paint| {
                paint.round(core, declared, &outer);
                fitted(paint.corners, [w, h])
            });
        if corners != SQUARE {
            let (right, bottom) = (w - left - width, h - top - height);
            let distances = [[left, top], [right, top], [right, bottom], [left, bottom]];
            for (i, out) in out.iter_mut().enumerate() {
                if input.concentric.corners & 1 << i == 0 {
                    continue;
                }
                let inner: [f32; 2] =
                    core::array::from_fn(|a| corners[i][a] - distances[i][a].abs());
                // A corner without one of its radii is square.
                if inner[0] > 0. && inner[1] > 0. {
                    *out = [inner[0].max(out[0]), inner[1].max(out[1])];
                }
            }
            break;
        }
        (left, top) = (left + x, top + y);
        next = around(&outer);
    }
    out
}

/// Corners that would overlap along a side shrink together (CSS Backgrounds 3 §5.5).
fn fitted(corners: Corners, [width, height]: [f32; 2]) -> Corners {
    let [tl, tr, br, bl] = corners;
    let sides = [
        (width, tl[0] + tr[0]),
        (width, bl[0] + br[0]),
        (height, tl[1] + bl[1]),
        (height, tr[1] + br[1]),
    ];
    let scale = sides
        .into_iter()
        .filter(|(side, radii)| radii > side)
        .fold(1f32, |scale, (side, radii)| scale.min(side / radii));
    corners.map(|corner| corner.map(|r| r * scale))
}
