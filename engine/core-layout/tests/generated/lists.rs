//! A list long enough for the solvers to lay out only the rows that changed. The flex and the
//! block solver do so from sixteen children on, the grid solver from four
//! (`simple_inline::patch` in each).
use super::*;

const ROWS: usize = 20;

/// The turn that mounts a list: a column, a wrapping row, a grid or a block, whose rows are
/// boxes that each hold a text. Most edits of the later turns shorten or lengthen a text. The
/// others are those of any sequence, and can add and remove rows and restyle them.
pub fn mount(bits: &mut Bits) -> (Vec<(Op, Vec<Item>)>, Vec<Item>) {
    let flex = (StylePropId::DISPLAY, StyleValue::Display(Display::Flex));
    let column = StyleValue::FlexDirection(FlexDirection::Column);
    let wrap = (StylePropId::WRAP, StyleValue::Keyword(1));
    let gap = (StylePropId::GAP, StyleValue::Length(3 * 64));
    let width = (StylePropId::WIDTH, StyleValue::Length(60 * 64));
    let grid = (StylePropId::DISPLAY, StyleValue::Display(Display::Grid));
    let columns = (StylePropId::GRID_COLUMNS, StyleValue::GridTracks(1));
    let (root, list, row) = match bits.next(4) {
        0 => (
            1,
            vec![flex, (StylePropId::FLEX_DIRECTION, column), gap],
            None,
        ),
        1 => (1, vec![flex, wrap], Some(width)),
        2 => (1, vec![grid, columns, gap], None),
        // The block solver does so only where no margin passes through the list, as in a
        // flex item.
        _ => (0, vec![], None),
    };
    let mut after = Vec::new();
    let mut replay = Vec::new();
    let mut add = |kind, parent: Option<usize>, style, text| {
        let at = after.len();
        let made = Item {
            kind,
            style,
            text,
            parent,
            width: if parent.is_none() { 120 } else { 0 },
            alive: true,
            rank: at as u64 * 2 + 1,
            holder: false,
            row: None,
            covered: false,
            aside: false,
        };
        replay.push((Op::Add(at), after.clone()));
        apply(&mut after, &Op::Add(at), Some(made));
        at
    };
    let root = add(LayoutKind::Container, None, shape(root), 0);
    let list = add(LayoutKind::Container, Some(root), list, 0);
    for _ in 0..ROWS {
        // Plain or padded.
        let mut style = shape([1, 7][bits.next(2)]);
        style.extend(row);
        let row = add(LayoutKind::Container, Some(list), style, 0);
        let text = bits.next(TEXTS.len());
        add(LayoutKind::Text, Some(row), Vec::new(), text);
    }
    (replay, after)
}
