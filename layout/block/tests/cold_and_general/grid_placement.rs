//! The cells that the items of a grid get (CSS Grid 2 §8.5).
use super::*;

/// Three columns of 10 with an item of each style, of heights 1, 2, ... in order.
fn grid(packing: GridPacking, items: &[BoxStyle]) -> Node {
    let mut s = columns(Display::Grid, &[10.; 3]);
    s.position = Position::Relative;
    s.grid_container.auto_flow.packing = packing;
    let items = (1..).zip(items).map(|(height, item)| {
        let mut item = item.clone();
        item.size[1] = px(height as f32);
        node(item, vec![])
    });
    node(s, items.collect())
}

/// Where each child is, and its height.
fn places(tree: &CanonicalTree) -> Vec<[f32; 3]> {
    let root = &tree.fragments[tree.root.0 as usize];
    let mut places = vec![];
    for child in root.children.iter() {
        let height = tree.fragments[child.fragment.0 as usize].size.height;
        places.push([child.offset.x, child.offset.y, height].map(|v| v.raw() as f32 / 64.));
    }
    places
}

/// The work of a layout in steps of the budget.
fn work(root: &Node, budget: u32) -> u32 {
    let mut tree = SimpleTree::default();
    let key = insert(&mut tree, None, root);
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry());
    job.start(key, viewport(), Solver::Grid).unwrap();
    let mut work = 0;
    loop {
        let mut step = Budget::new(budget);
        let poll = job.step(&mut step);
        work += step.spent;
        match poll {
            Poll::Yielded => {}
            Poll::Done(_) => return work,
            _ => panic!("the layout was refused"),
        }
    }
}

fn item(columns: [GridLine; 2], rows: [GridLine; 2]) -> BoxStyle {
    let mut s = style(Display::Block);
    s.grid_item.placement = [columns, rows];
    s
}

fn span(columns: u32) -> BoxStyle {
    item(
        [GridLine::Span(columns), GridLine::Auto],
        [GridLine::Auto; 2],
    )
}

fn column(line: i32) -> BoxStyle {
    item([GridLine::Line(line), GridLine::Auto], [GridLine::Auto; 2])
}

/// `dense` packing places as `sparse` does until an item leaves a cell empty that a later one
/// could fill.
#[test]
fn dense_packing_without_a_hole_costs_no_more_than_sparse() {
    let hidden = BoxStyle {
        display: Display::None,
        ..span(3)
    };
    for items in [
        vec![span(1); 7],
        vec![span(2), span(1), span(1), span(2), span(3), span(1)],
        vec![column(1), column(2), span(1), column(1), span(2)],
        vec![span(1), hidden, span(2), span(1)],
    ] {
        let [dense, sparse] = [GridPacking::Dense, GridPacking::Sparse].map(|p| grid(p, &items));
        let expected = places(&solve(&sparse, 1));
        for tree in [
            solve(&dense, u32::MAX),
            solve(&dense, 1),
            solve_in_turn(&dense),
        ] {
            assert_eq!(places(&tree), expected);
        }
        let fast = work(&dense, u32::MAX);
        assert_eq!(fast, work(&sparse, u32::MAX));
        assert!(fast < work(&dense, 1), "the general solver placed them");
    }
}

#[test]
fn dense_packing_fills_a_hole_whichever_solver_places_the_items() {
    let in_row = item([GridLine::Auto; 2], [GridLine::Line(1), GridLine::Auto]);
    let absolute = BoxStyle {
        position: Position::Absolute,
        ..span(1)
    };
    for (items, last) in [
        (vec![span(2), span(2), span(1)], [20., 0.]),
        (vec![column(2), span(1)], [0., 0.]),
        (vec![column(3), column(1), span(1)], [10., 0.]),
        (vec![span(2), column(1), absolute, span(1)], [20., 0.]),
        // An item that names its row goes first.
        (vec![span(2), span(2), in_row], [0., 0.]),
    ] {
        let root = grid(GridPacking::Dense, &items);
        for tree in [
            solve(&root, u32::MAX),
            solve(&root, 1),
            solve_in_turn(&root),
        ] {
            let height = items.len() as f32;
            let places = places(&tree);
            let of_last = places.iter().find(|place| place[2] == height).unwrap();
            assert_eq!(of_last[..2], last);
        }
    }
}

/// Checks that both solvers give the same boxes and baselines. Returns whether the fast path
/// places the items, which then cost what they do without places.
#[track_caller]
fn takes_fast_path(grid: &Node, unplaced: &Node) -> bool {
    let read = |tree: &CanonicalTree| {
        let baselines = tree.fragments[tree.root.0 as usize].baselines;
        (places(tree), baselines)
    };
    let general = read(&solve(grid, 1));
    assert_eq!(read(&solve(grid, u32::MAX)), general);
    assert_eq!(read(&solve_in_turn(grid)), general);
    work(grid, u32::MAX) == work(unplaced, u32::MAX)
}

fn at(row: [GridLine; 2], column: [GridLine; 2]) -> BoxStyle {
    item(column, row)
}

#[test]
fn a_button_of_one_named_cell_takes_the_fast_path() {
    use GridLine::{Auto, Line, Span};
    let minimum = GridTrackSize::MinMax(Box::new((GridTrackSize::MinContent, GridTrackSize::Auto)));
    for track in [GridTrackSize::Auto, minimum, GridTrackSize::Fr(1.)] {
        for row in [
            [Line(1), Auto],
            [Line(1), Line(2)],
            [Line(1), Span(1)],
            [Auto, Line(2)],
        ] {
            for column in [[Line(1), Auto], [Line(1), Line(2)], [Auto, Auto]] {
                let mut button = style(Display::Grid);
                button.grid.columns = vec![track.clone()];
                button.align_items = AlignItems::Center;
                let [button, unplaced] = [at(row, column), span(1)].map(|label| {
                    let label = node(label, vec![text(style(Display::Block))]);
                    node(button.clone(), vec![label])
                });
                assert!(takes_fast_path(&button, &unplaced));
                assert_eq!(places(&solve(&button, u32::MAX)), [[0., 0., 16.]]);
            }
        }
    }
}

#[test]
fn items_that_name_a_row_and_their_columns_take_the_fast_path() {
    use GridLine::{Auto, Line};
    let row = |line| at([Line(line), Auto], [Line(1), Auto]);
    let absolute = BoxStyle {
        position: Position::Absolute,
        ..row(1)
    };
    let hidden = BoxStyle {
        display: Display::None,
        ..row(9)
    };
    let last = BoxStyle { order: 1, ..row(1) };
    let across = at([Line(1), Auto], [Line(1), Line(-1)]);
    for (items, fast) in [
        // In rows out of order, in one cell, and past the rows of the template.
        (vec![row(3), row(1), row(2)], true),
        (vec![row(1), row(1), across], true),
        (vec![row(4), row(1)], true),
        // Row -1 starts after the last row of the template, and row -4 before the first.
        (vec![row(-1), row(-2), row(1)], true),
        (vec![row(-4), row(1)], false),
        (vec![row(1), hidden, row(2)], true),
        (vec![row(1), absolute, row(2)], false),
        (vec![last, row(1)], true),
        // Free cells have to be searched for.
        (vec![row(1), span(1)], false),
        (vec![span(1), row(1)], false),
        (vec![at([Line(1), Auto], [Auto; 2]); 2], false),
        (vec![at([Line(1), Line(3)], [Line(1), Auto]), row(1)], false),
        (vec![row(4000), row(1)], false),
    ] {
        for packing in [GridPacking::Sparse, GridPacking::Dense] {
            let shown = items.iter().filter(|s| s.display != Display::None);
            let unplaced = vec![span(1); shown.count()];
            let [mut placed, mut unplaced] = [&items, &unplaced].map(|items| grid(packing, items));
            for root in [&mut placed.0, &mut unplaced.0] {
                root.grid.rows = [12., 14.].map(|h| GridTrackSize::Length(px(h))).into();
                root.grid_container.auto_tracks[1] = vec![GridTrackSize::Length(px(5.))];
                root.gap[1] = px(2.);
            }
            assert_eq!(takes_fast_path(&placed, &unplaced), fast);
            // Without a template, row -2 is before the first one.
            for root in [&mut placed.0, &mut unplaced.0] {
                root.grid.rows = vec![];
                root.grid_container.auto_tracks[1] = vec![];
            }
            takes_fast_path(&placed, &unplaced);
        }
    }
}

/// The height of the grid gives the number of rows, and with it the place of row -1.
#[test]
fn a_repeat_of_rows_follows_the_height_of_the_grid() {
    use GridLine::{Auto, Line};
    let row = |line| at([Line(line), Auto], [Line(1), Auto]);
    for (height, last) in [(px(70.), 60.), (px(45.), 40.), (LengthValue::Auto, 20.)] {
        // `auto-fit` leaves no room for the third row, which is empty.
        for (fit, last) in [(false, last), (true, f32::min(last, 40.))] {
            for rows in [vec![], vec![GridTrackSize::Length(px(0.))]] {
                let items = [row(-1), row(1), row(2)];
                let mut root = grid(GridPacking::Sparse, &items);
                root.0.size[1] = height;
                root.0.grid.rows = rows;
                root.0.grid_container.auto_tracks[1] = vec![GridTrackSize::Length(px(9.))];
                root.0.grid_container.auto_repeat[1] = Some(GridAutoRepeat {
                    at: 0,
                    tracks: vec![GridTrackSize::Length(px(20.))],
                    fit,
                });
                let unplaced = grid(GridPacking::Sparse, &[span(1), span(1), span(1)]);
                assert!(!takes_fast_path(&root, &unplaced));
                assert_eq!(
                    places(&solve(&root, u32::MAX))[0][1],
                    last,
                    "{height:?} {fit}"
                );
                // A column measures the grid without a height and then gives it one.
                let mut column = style(Display::Flex);
                column.flex_direction = FlexDirection::Column;
                column.size[1] = px(130.);
                root.0.flex_grow = 1.;
                let around = node(
                    column,
                    vec![root, node(span(1), vec![text(style(Display::Block))])],
                );
                let [fast, general, turn] = LAYOUTS.map(|layout| boxes(&layout(&around)));
                assert_eq!([&fast, &turn], [&general; 2], "{height:?} {fit}");
            }
        }
    }
}

/// Items go into the cells, and over each other, by `order`, and by their place in the document
/// where that is the same.
#[test]
fn items_with_an_order_take_the_fast_path() {
    let ordered = |orders: &[i32], widths: &[u32]| -> Vec<BoxStyle> {
        let styles = orders.iter().zip(widths);
        styles
            .map(|(&order, &width)| BoxStyle {
                order,
                ..span(width)
            })
            .collect()
    };
    let hidden = BoxStyle {
        display: Display::None,
        order: -3,
        ..span(1)
    };
    let mut with_hidden = ordered(&[1, 0, 0], &[1; 3]);
    with_hidden.insert(1, hidden);
    // The heights of the items in the order of the cells: item `n` is `n` high.
    for (items, heights) in [
        (
            ordered(&[2, 1, 0, 1, -1], &[1; 5]),
            vec![5., 3., 2., 4., 1.],
        ),
        (ordered(&[0, 1, 0], &[2, 1, 1]), vec![1., 3., 2.]),
        (ordered(&[1, 0, 0], &[1, 2, 2]), vec![2., 3., 1.]),
        (with_hidden, vec![3., 4., 1.]),
    ] {
        let mut root = grid(GridPacking::Sparse, &items);
        root.0.align_items = AlignItems::Start;
        let shown = items.iter().filter(|s| s.display != Display::None).count();
        let unplaced = grid(GridPacking::Sparse, &vec![span(1); shown]);
        assert!(takes_fast_path(&root, &unplaced));
        let placed: Vec<_> = places(&solve(&root, u32::MAX))
            .iter()
            .map(|p| p[2])
            .collect();
        assert_eq!(placed, heights);
    }
}
