//! The shape of a page while a person drags an edge of its window (LLP 1271.008 D11).
#![cfg(feature = "modules")]
use exact_windows::shape::{held, Edges};

/// The frame adds 16 by 39 pixels to the page.
const AROUND: [i32; 2] = [16, 39];
const LEAST: [i32; 2] = [336, 279];
const WORK: Edges = [0, 0, 1920, 1040];
/// A page of 800 by 400 at 300, 200.
const NOW: Edges = [300, 200, 1116, 639];

const LEFT: usize = 1;
const RIGHT: usize = 2;
const TOP: usize = 3;
const TOP_LEFT: usize = 4;
const TOP_RIGHT: usize = 5;
const BOTTOM: usize = 6;
const BOTTOM_LEFT: usize = 7;
const BOTTOM_RIGHT: usize = 8;

fn drag(edge: usize, by: Edges) -> Option<Edges> {
    let dragged = std::array::from_fn(|side| NOW[side] + by[side]);
    held(dragged, edge, 2., AROUND, LEAST, WORK)
}

#[test]
fn seeded_each_edge_keeps_the_shape_and_the_opposite_corner() {
    // The hand moves 100 pixels outward. Where it moves both sides, the width decides.
    for (edge, by, expected) in [
        (LEFT, [-100, 0, 0, 0], [200, 200, 1116, 689]),
        (RIGHT, [0, 0, 100, 0], [300, 200, 1216, 689]),
        (TOP, [0, -100, 0, 0], [300, 100, 1316, 639]),
        (TOP_LEFT, [-100, -7, 0, 0], [200, 150, 1116, 639]),
        (TOP_RIGHT, [0, -7, 100, 0], [300, 150, 1216, 639]),
        (BOTTOM, [0, 0, 0, 100], [300, 200, 1316, 739]),
        (BOTTOM_LEFT, [-100, 0, 0, 7], [200, 200, 1116, 689]),
        (BOTTOM_RIGHT, [0, 0, 100, 7], [300, 200, 1216, 689]),
    ] {
        assert_eq!(drag(edge, by), Some(expected), "edge {edge}");
    }
}

#[test]
fn seeded_the_least_size_and_the_work_area_win_over_the_shape() {
    // The least page is 320 by 240, so at 2 to 1 it is 480 by 240.
    let (width, height) = (480 + 16, 240 + 39);
    for (edge, by, left, top) in [
        (LEFT, [700, 0, 0, 0], 1116 - width, 200),
        (RIGHT, [0, 0, -700, 0], 300, 200),
        (TOP, [0, 700, 0, 0], 300, 639 - height),
        (TOP_LEFT, [700, 700, 0, 0], 1116 - width, 639 - height),
        (TOP_RIGHT, [0, 700, -700, 0], 300, 639 - height),
        (BOTTOM, [0, 0, 0, -700], 300, 200),
        (BOTTOM_LEFT, [700, 0, 0, -700], 1116 - width, 200),
        (BOTTOM_RIGHT, [0, 0, -700, -700], 300, 200),
    ] {
        let smallest = [left, top, left + width, top + height];
        assert_eq!(drag(edge, by), Some(smallest), "edge {edge}");
    }
    // The side that follows stops at the work area, and the person's side with it.
    let tallest = Some([300, 200, 300 + 2 * 801 + 16, 1040]);
    assert_eq!(drag(RIGHT, [0, 0, 5000, 0]), tallest);
    assert_eq!(drag(TOP_LEFT, [-5000, 0, 0, 0]), Some([0, 50, 1116, 639]));
    // At 9 to 1 the least height needs 2,160 pixels of width.
    assert_eq!(held(NOW, RIGHT, 9., AROUND, LEAST, WORK), None);
}
