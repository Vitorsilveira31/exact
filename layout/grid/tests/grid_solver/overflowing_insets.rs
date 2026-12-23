//! Aligned absolute boxes that overflow the space between their insets (CSS Align 3 §4.4),
//! as Chromium 159 places them.
use super::*;

/// The offsets of boxes in a 100 by 40 grid of two columns and two rows, each box given by
/// its alignment in both axes, its top, right, bottom and left insets and its size.
fn offsets(
    edit: impl Fn(&mut BoxStyle),
    boxes: &[(GridAlignment, [f32; 4], [f32; 2])],
) -> Vec<LayoutPoint> {
    let mut grid = source(vec![length(50.); 2], vec![length(20.); 2]);
    grid.size = [LengthValue::Px(100.), LengthValue::Px(40.)];
    grid.position = Position::Relative;
    edit(&mut grid);
    let mut tree = SimpleTree::default();
    let root = tree.insert(None, grid);
    for &(align, inset, size) in boxes {
        let mut style = BoxStyle {
            position: Position::Absolute,
            inset: inset.map(LengthValue::Px),
            size: size.map(LengthValue::Px),
            ..Default::default()
        };
        style.grid_item.align_self = align;
        style.grid_item.justify_self = align;
        tree.insert(Some(root), style);
    }
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry());
    let (id, _, _) = run(&mut job, root, 16);
    geometry(&job, id).into_iter().map(|(at, _)| at).collect()
}

#[test]
fn an_overflowing_box_stays_in_the_grid() {
    use AlignSelf::{Center, End, Normal};
    use GridAlignment::{Safe, Standard, Unsafe};
    let got = offsets(
        |_| {},
        &[
            (Standard(Center), [10., 0., 10., 60.], [70., 30.]),
            (Standard(Center), [0., 0., 10., 0.], [10., 36.]),
            (Standard(End), [10., 60., 0., 0.], [120., 50.]),
            (Standard(Normal), [0., 60., 20., 0.], [70., 30.]),
            (Safe(Center), [10., 0., 10., 60.], [70., 30.]),
            (Unsafe(Center), [10., 0., 10., 60.], [70., 30.]),
        ],
    );
    let expected = [(30, 5), (45, 0), (0, 0), (0, 0), (60, 10), (45, 5)];
    assert_eq!(got, expected.map(|(x, y)| point(x, y)));
    // A scroll container reaches the boxes past its right and bottom edges only.
    let got = offsets(
        |s| s.overflow = [Overflow::Hidden; 2],
        &[
            (Standard(Center), [10., 0., 10., 60.], [70., 60.]),
            (Standard(End), [10., 60., 0., 0.], [120., 50.]),
        ],
    );
    assert_eq!(got, [(45, 0), (0, 0)].map(|(x, y)| point(x, y)));
}
