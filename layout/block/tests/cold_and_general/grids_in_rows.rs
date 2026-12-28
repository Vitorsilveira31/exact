//! Grids of automatic width in a row, which reads the natural width of each, and the least width
//! of one that shrinks.
use super::*;

const WIDTHS: [f32; 3] = [300., 100., 40.];

fn tracks() -> [(&'static str, BoxStyle); 7] {
    use GridTrackSize::{Auto, Fr, Length, MinContent, MinMax};
    let with = |change: &dyn Fn(&mut BoxStyle)| {
        let mut grid = style(Display::Grid);
        change(&mut grid);
        grid
    };
    [
        ("none", with(&|_| {})),
        ("auto auto", with(&|s| s.grid.columns = vec![Auto, Auto])),
        ("1fr", with(&|s| s.grid.columns = vec![Fr(1.)])),
        (
            "minmax(min-content, auto)",
            with(&|s| s.grid.columns = vec![MinMax(Box::new((MinContent, Auto)))]),
        ),
        (
            "fit-content(100px)",
            with(&|s| s.grid.columns = vec![GridTrackSize::FitContent(px(100.))]),
        ),
        (
            "40px 1fr",
            with(&|s| s.grid.columns = vec![Length(px(40.)), Fr(1.)]),
        ),
        (
            "repeat(auto-fill, 40px)",
            with(&|s| {
                s.grid_container.auto_repeat[0] = Some(GridAutoRepeat {
                    at: 0,
                    tracks: vec![Length(px(40.))],
                    fit: false,
                });
            }),
        ),
    ]
}

/// A box of 25 by 15 and a grid with a padding of 12px on each side, in a row of `width`.
fn in_a_row(width: f32, mut grid: BoxStyle, inside: Vec<Node>) -> Node {
    let mut small = style(Display::Block);
    small.size = [px(25.), px(15.)];
    let mut page = style(Display::Block);
    page.size[0] = px(width);
    grid.padding = [px(0.), px(12.), px(0.), px(12.)];
    grid.align_items = AlignItems::Center;
    grid.grid_container.justify_items = GridAlignment::Standard(AlignSelf::Center);
    grid.align_self = AlignSelf::FlexStart;
    let row = vec![node(small, vec![]), node(grid, inside)];
    node(page, vec![node(style(Display::Flex), row)])
}

/// The width and height of each grid, in rows of 300px, 100px and 40px. The numbers are
/// Chromium's.
#[test]
fn a_grid_in_a_row_is_as_wide_as_its_content_unless_it_shrinks() {
    let five_words = || vec![text(style(Display::Block))];
    let boxes_of_a_half_and_70px = || {
        let mut sizes = [style(Display::Block), style(Display::Block)];
        sizes[0].size = [LengthValue::Percent(0.5), px(20.)];
        sizes[1].size = [px(70.), px(6.)];
        sizes.map(|s| node(s, vec![])).into()
    };
    let shrunk = [[224., 16.], [91.5625, 80.], [64., 80.]];
    let expected = [
        [shrunk, [[94., 26.]; 3]],
        [shrunk, [[94., 20.]; 3]],
        [shrunk, [[94., 26.]; 3]],
        [shrunk, [[94., 26.]; 3]],
        [[[124., 48.], [84.796875, 80.], [64., 80.]], [[94., 26.]; 3]],
        [[[64., 80.]; 3], [[134., 20.]; 3]],
        [[[64., 80.]; 3], [[64., 26.]; 3]],
    ];
    for ((name, grid), expected) in tracks().into_iter().zip(expected) {
        let contents: [fn() -> Vec<Node>; 2] = [five_words, boxes_of_a_half_and_70px];
        for (inside, expected) in contents.into_iter().zip(expected) {
            for (width, size) in WIDTHS.into_iter().zip(expected) {
                let root = in_a_row(width, grid.clone(), inside());
                for layout in LAYOUTS {
                    let [_, _, w, h] = boxes(&layout(&root))[3];
                    assert_eq!([w, h], size, "{name} in {width}px");
                }
            }
        }
    }
}

/// Such a row stays on the fast path, as one whose grids have a least width in pixels does.
#[test]
fn a_grid_of_an_automatic_minimum_does_not_send_its_row_another_way() {
    for (_, automatic) in tracks() {
        let mut given = automatic.clone();
        given.min_size[0] = px(0.);
        let charge = |grid: BoxStyle| {
            let inside = vec![text(style(Display::Block))];
            solve_and_charge(&in_a_row(300., grid, inside), u32::MAX).1
        };
        assert_eq!(charge(automatic), charge(given));
    }
}
