//! What a grid reads of the height around it.
use super::*;

/// Only the grid's own percentages can refer to the height around it (CSS Sizing 3 §5.2). Rows,
/// gaps, alignment and the items refer to the height that the grid itself gets, so a question
/// without the height around it has the same answer.
#[test]
fn a_grid_without_percentages_ignores_the_height_around_it() {
    let half = LengthValue::Percent(0.5);
    let row = |track: GridTrackSize| vec![track, GridTrackSize::Auto];
    let grids: [(&str, bool, &dyn Fn(&mut BoxStyle)); 12] = [
        ("automatic rows", true, &|_| ()),
        ("flexible rows", true, &|s| {
            s.grid.rows = row(GridTrackSize::Fr(1.))
        }),
        ("percentage rows", false, &|s| {
            s.grid.rows = row(GridTrackSize::Length(half))
        }),
        ("implicit percentage rows", false, &|s| {
            s.grid_container.auto_tracks[1] = vec![GridTrackSize::Length(half)]
        }),
        ("a percentage gap", false, &|s| s.gap[1] = half),
        ("centered rows", true, &|s| {
            s.align_content = AlignContent::Center
        }),
        ("spread rows", true, &|s| {
            s.align_content = AlignContent::SpaceBetween
        }),
        ("rows at the end", true, &|s| {
            s.align_content = AlignContent::End
        }),
        ("a percentage height", false, &|s| s.size[1] = half),
        ("a percentage minimum", false, &|s| s.min_size[1] = half),
        ("a percentage maximum", false, &|s| s.max_size[1] = half),
        ("a length", true, &|s| s.size[1] = px(90.)),
    ];
    let around = |display, height| {
        let mut s = style(display);
        s.size[1] = height;
        s
    };
    let mut column = around(Display::Flex, px(200.));
    column.flex_direction = FlexDirection::Column;
    let containers = [
        around(Display::Block, px(200.)),
        around(Display::Block, LengthValue::Auto),
        around(Display::Flex, px(200.)),
        around(Display::Grid, px(200.)),
        column,
    ];
    for (name, ignores, edit) in grids {
        for grow in [0., 1.] {
            let mut grid = columns(Display::Grid, &[40., 60.]);
            grid.flex_grow = grow;
            edit(&mut grid);
            // A percentage that decides nothing keeps the height around the grid in its question.
            let mut keeps = grid.clone();
            keeps.inset[0] = LengthValue::Percent(0.);
            let laid_out = |container: &BoxStyle, grid: &BoxStyle| {
                let items = [half, LengthValue::Auto, LengthValue::Percent(1.)].map(|height| {
                    let inner = vec![node(around(Display::Block, px(30.)), vec![])];
                    node(around(Display::Block, height), inner)
                });
                let root = node(container.clone(), vec![node(grid.clone(), items.into())]);
                let mut tree = SimpleTree::default();
                let key = insert(&mut tree, None, &root);
                let hints = tree.hints(tree.children(key)[0]);
                let boxes = LAYOUTS.map(|layout| boxes(&layout(&root)));
                (hints.node_no_own_block_basis(), boxes)
            };
            for container in &containers {
                let (flag, with) = laid_out(container, &grid);
                let (kept, without) = laid_out(container, &keeps);
                assert_eq!([flag, kept], [ignores, false], "{name}");
                assert_eq!(with, without, "{name} in {:?}", container.display);
            }
        }
    }
}
