//! The lines between the rows of a grouped list. Each row draws the one at its foot, so a line
//! moves with its row.
use super::*;
use exact_core_engine::ImageNodeRow;
use exact_core_plan::presentation::{has_grouped_rows, row_edges, GROUPED_ASKED, GROUPED_TITLE};
use exact_scene::{flag, Item, Snapshot};

/// A row keeps its widget when its neighbour appears or disappears.
#[derive(Clone, Copy, Debug, PartialEq)]
pub(in crate::desktop) struct Row {
    pub line: Option<Line>,
}

/// The distance of a line from the left and the right edge of its row, and its colour.
#[derive(Clone, Copy, Debug, PartialEq)]
pub(in crate::desktop) struct Line {
    pub left: i32,
    pub right: i32,
    pub colour: u32,
}

impl Line {
    /// The last pixel of a row of `width` by `height`.
    pub fn rect(self, width: i32, height: i32) -> crate::Rect {
        let across = (width - self.left - self.right).max(0);
        crate::Rect::new(self.left, height - 1, across, 1)
    }
}

/// Whether a plan has grouped rows, and whether it computes a border that replaces a line.
#[derive(Clone, Copy, PartialEq)]
pub(in crate::desktop) enum Rows {
    None,
    Fixed,
    Computed,
}

impl Rows {
    pub fn of(plan: &exact_plan::Plan) -> Self {
        let asks =
            |node| row_edges(plan, &node).is_some_and(|e| e & (BORDERS << GROUPED_ASKED) != 0);
        match has_grouped_rows(plan) {
            false => Self::None,
            true if plan.nodes.iter().any(asks) => Self::Computed,
            true => Self::Fixed,
        }
    }
}

/// The marks of a row, as `presentation` in the plan's crate gives them.
const ROW: u32 = 1;
const OWN_TOP: u32 = 2;
const OWN_BOTTOM: u32 = 4;
const BORDERS: u32 = OWN_TOP | OWN_BOTTOM;

/// The line at the foot of each row that another row follows. A border that the app writes on
/// either side replaces it.
pub(in crate::desktop) fn read(
    host: &Surface<'_>,
    palette: crate::paint::Palette,
    images: &[ImageNodeRow],
) -> HashMap<u32, Row> {
    let scene = host.view.snapshot;
    let role = (exact_schema::COLOR_ROLES.iter()).find(|role| role.name == "separator");
    let colour = match (palette.contrast(), role) {
        (Some(_), _) => palette.role(exact_scene::ColourRole::CanvasText),
        (None, role) => role.map(|r| palette.pick([r.neutral_light, r.neutral_dark])),
    };
    let mut lines = HashMap::new();
    let Some(colour) = colour else { return lines };
    let marks = |node| host.engine.grouped_edges(node);
    for card in (0..scene.node_count()).filter_map(|at| scene.item_at(at)) {
        let mut rows = shown(scene, card)
            .map(|row| (row, marks(row.node.node)))
            .peekable();
        while let Some((row, edges)) = rows.next() {
            if edges & ROW == 0 {
                continue;
            }
            let follows = rows
                .peek()
                .is_some_and(|(_, next)| next & (ROW | OWN_TOP) == ROW);
            let line = (edges & OWN_BOTTOM == 0 && follows).then(|| {
                let (left, right) = ends(scene, row, images, &marks);
                Line {
                    left,
                    right,
                    colour,
                }
            });
            lines.insert(row.node.node, Row { line });
        }
    }
    lines
}

fn shown<'a>(scene: &'a Snapshot, around: &'a Item) -> impl Iterator<Item = &'a Item> {
    let children = around.children.iter();
    children
        .filter(|&&id| !scene.display_none(id))
        .filter_map(|&id| scene.item(id))
        .filter(|item| item.node.width > 0. && item.node.height > 0.)
}

/// A line starts at the title that the compiler marked, or else at the first content after a
/// leading symbol, and ends with its row.
fn ends(
    scene: &Snapshot,
    row: &Item,
    images: &[ImageNodeRow],
    marks: &impl Fn(u32) -> u32,
) -> (i32, i32) {
    let (start, end) = title(scene, row, marks).unwrap_or_else(|| content(scene, row, images));
    if row.node.flags & flag::LAYOUTRTL != 0 {
        (0, (row.node.width - end).round() as i32)
    } else {
        (start.round() as i32, 0)
    }
}

/// The edges of the marked title in `row`. A title and a value can share the space beside a
/// symbol, and both are marked. The summary of a disclosure is as wide as its row.
fn title(scene: &Snapshot, row: &Item, marks: &impl Fn(u32) -> u32) -> Option<(f32, f32)> {
    let mut nested: Option<(f32, f32)> = None;
    for item in shown(scene, row) {
        let node = &item.node;
        let (left, right) = (node.x, node.x + node.width);
        if marks(node.node) & GROUPED_TITLE != 0 {
            return Some(match nested {
                Some((a, b)) => (a.min(left), b.max(right)),
                None => (left, right),
            });
        }
        if nested.is_some() {
            break;
        }
        if Kind::of(node.kind) == Some(Kind::Text) {
            return None;
        }
        nested = title(scene, item, marks).map(|(a, b)| (a + left, b + left));
    }
    nested
}

fn content(scene: &Snapshot, row: &Item, images: &[ImageNodeRow]) -> (f32, f32) {
    let symbol = |item: &&Item| {
        let mut symbols = images.iter().filter(|image| image.kind == 2);
        symbols.any(|image| image.node == item.node.node)
    };
    let Some(first) = shown(scene, row).find(|item| !symbol(item)) else {
        return (0., row.node.width);
    };
    let node = &first.node;
    if node.width == row.node.width && !first.children.is_empty() && node.x == 0. {
        return content(scene, first, images);
    }
    (node.x, node.x + node.width)
}
