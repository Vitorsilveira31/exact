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
        // Over two rows of the template.
        (vec![at([Line(1), Line(3)], [Line(1), Auto]), row(1)], true),
        (vec![row(1), absolute, row(2)], false),
        (vec![last, row(1)], true),
        // Free cells are searched for.
        (vec![row(1), span(1)], true),
        (vec![span(1), row(1)], true),
        (vec![at([Line(1), Auto], [Auto; 2]); 2], true),
        // The fourth in a row needs a column after those of the template.
        (vec![at([Line(1), Auto], [Auto; 2]); 4], false),
        // The search leaves out items over several rows.
        (
            vec![at([Line(1), Line(3)], [Line(1), Auto]), span(1)],
            false,
        ),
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

/// Items that name their row around one that does not, in rows of which one is flexible, and in a
/// grid of a minimum height. The boxes are Chromium's and Firefox's.
#[test]
fn a_flexible_row_fills_a_minimum_height_around_an_item_without_a_place() {
    use GridLine::{Auto, Line};
    use GridTrackSize::{Fr, Length, MaxContent, MinContent, MinMax};
    let limits = |min, max| MinMax(Box::new((min, max)));
    let page = |rows: &[GridTrackSize; 4], least, most: Option<f32>| {
        let mut grid = style(Display::Grid);
        grid.size[0] = px(240.);
        grid.min_size[1] = px(least);
        if let Some(most) = most {
            grid.max_size[1] = px(most);
        }
        grid.gap[1] = px(4.);
        grid.grid.columns = vec![limits(Length(px(0.)), Fr(1.))];
        grid.grid.rows = rows.to_vec();
        let named = |row| at([Line(row), Auto], [Line(1), Auto]);
        let items = [
            (named(3), 21.),
            (span(1), 13.),
            (named(1), 30.),
            (named(4), 9.),
        ];
        let items = items.map(|(item, height)| {
            let mut content = style(Display::Block);
            content.size[1] = px(height);
            node(item, vec![node(content, vec![])])
        });
        node(grid, items.into())
    };
    let auto = GridTrackSize::Auto;
    let last = Length(px(20.));
    let content = [auto.clone(), Fr(1.), auto.clone(), last.clone()];
    let keywords = [
        MinContent,
        limits(Length(px(10.)), Fr(2.)),
        MaxContent,
        last.clone(),
    ];
    let least_0 = limits(Length(px(0.)), Fr(1.));
    let shrinks = [auto.clone(), least_0, auto.clone(), last.clone()];
    let half = [auto.clone(), Fr(0.5), auto.clone(), last.clone()];
    let two = [auto, Fr(1.), Fr(1.), last];
    let as_content = [[51., 21.], [34., 13.], [0., 30.], [76., 20.]];
    let filled = [[105., 21.], [34., 67.], [0., 30.], [130., 20.]];
    let capped = [[45., 21.], [34., 7.], [0., 30.], [70., 20.]];
    let halved = [[88.25, 37.75], [50.75, 33.5], [0., 46.75], [130., 20.]];
    let shared = [[82., 44.], [34., 44.], [0., 30.], [130., 20.]];
    for (rows, least, most, fast, expected) in [
        (&content, 0., None, true, as_content),
        (&content, 60., None, true, as_content),
        (&content, 150., None, true, filled),
        (&keywords, 60., None, true, as_content),
        (&keywords, 150., None, true, filled),
        (&shrinks, 60., None, true, as_content),
        (&shrinks, 60., Some(90.), true, capped),
        (&shrinks, 150., Some(160.), true, filled),
        (&half, 150., None, false, halved),
        (&two, 150., None, false, shared),
    ] {
        let root = page(rows, least, most);
        for tree in [
            solve(&root, u32::MAX),
            solve(&root, 1),
            solve_in_turn(&root),
        ] {
            let all = boxes(&tree);
            assert_eq!([1, 3, 5, 7].map(|i| [all[i][1], all[i][3]]), expected);
        }
        let given = page(&[30., 13., 21., 20.].map(|h| Length(px(h))), 0., None);
        // The fast path charges for the content of two more items than in rows of given heights.
        assert_eq!(work(&root, u32::MAX) < 2 * work(&given, u32::MAX), fast);
    }
}

/// The boxes are Chromium's and Firefox's.
#[test]
fn free_cells_are_found_in_rows_and_past_holes() {
    use GridLine::{Auto, Line};
    let row = |row| at([Line(row), Auto], [Auto; 2]);
    let ordered = |s, order| BoxStyle { order, ..s };
    let across = item([Line(1), Line(3)], [Auto; 2]);
    let first = at([Line(1), Auto], [Line(1), Auto]);
    let check = |packing, items: Vec<(BoxStyle, f32)>, expected: &[[f32; 2]]| {
        let mut grid = columns(Display::Grid, &[100., 140.]);
        grid.grid_container.auto_flow.packing = packing;
        let items = items.into_iter().map(|(s, height)| {
            let mut content = style(Display::Block);
            content.size[1] = px(height);
            node(s, vec![node(content, vec![])])
        });
        let root = node(grid, items.collect());
        for tree in [
            solve(&root, u32::MAX),
            solve(&root, 1),
            solve_in_turn(&root),
        ] {
            let all = boxes(&tree);
            let items = all[1..].iter().step_by(2);
            assert_eq!(items.map(|b| [b[0], b[1]]).collect::<Vec<_>>(), expected);
        }
    };
    let items = vec![
        (column(2), 10.),
        (row(2), 20.),
        (span(1), 30.),
        (across, 15.),
        (span(1), 5.),
    ];
    let expected = [[100., 0.], [0., 30.], [0., 0.], [0., 50.], [100., 30.]];
    check(GridPacking::Dense, items, &expected);
    // In `order`: the item without a place, the one in the first cell, then the other two.
    let last = [(ordered(row(2), 1), 10.), (ordered(span(1), 2), 20.)];
    let items = [last.to_vec(), vec![(span(1), 30.), (first, 15.)]].concat();
    let expected = [[100., 0.], [0., 0.], [0., 30.], [100., 30.]];
    check(GridPacking::Sparse, items, &expected);
}

/// Lines count back from the start of a grid without a template, so an item can be before it. The
/// boxes are Chromium's and Firefox's.
#[test]
fn a_column_before_the_first_is_found_without_a_template() {
    use GridLine::{Auto, Line};
    let mut grid = style(Display::Grid);
    grid.grid_container.auto_tracks[0] = vec![GridTrackSize::Length(px(70.))];
    let items = [(Line(1), 10.), (Line(-2), 20.), (Auto, 30.)].map(|(column, height)| {
        let mut item = at([Auto; 2], [column, Auto]);
        item.size[1] = px(height);
        node(item, vec![])
    });
    let root = node(grid, items.into());
    for tree in [
        solve(&root, u32::MAX),
        solve(&root, 1),
        solve_in_turn(&root),
    ] {
        let expected = [
            [70., 0., 70., 10.],
            [0., 10., 70., 20.],
            [70., 10., 70., 30.],
        ];
        assert_eq!(boxes(&tree)[1..], expected);
    }
}

/// The items of a grid without a template take as many columns and rows as they name or need side
/// by side, also before the first. The boxes are Chromium's and Firefox's.
#[test]
fn a_grid_without_a_template_gets_the_tracks_that_its_items_need() {
    use GridLine::{Auto, Line, Span};
    let in_row = |row| at([Line(row), Auto], [Auto; 2]);
    let check = |edit: fn(&mut BoxStyle), items: [(BoxStyle, [f32; 2]); 3], expected| {
        let mut grid = style(Display::Grid);
        grid.size[0] = px(300.);
        edit(&mut grid);
        let items = items.map(|(s, size)| {
            let mut content = style(Display::Block);
            content.size = size.map(px);
            node(s, vec![node(content, vec![])])
        });
        let root = node(grid, items.into());
        for tree in [
            solve(&root, u32::MAX),
            solve(&root, 1),
            solve_in_turn(&root),
        ] {
            let all = boxes(&tree);
            let items = all[1..].iter().step_by(2).copied();
            assert_eq!(items.collect::<Vec<_>>(), expected);
        }
        let work = [u32::MAX, 1].map(|budget| work(&root, budget));
        assert!(work[0] < work[1], "the general solver placed them");
    };
    // The row that a dialog's buttons name from the end is before that of its title.
    let title = at([Line(1), Line(2)], [Line(1), Line(-1)]);
    let header = [
        (title, [100., 10.]),
        (in_row(-2), [40., 20.]),
        (in_row(-2), [60., 30.]),
    ];
    let expected = [
        [0., 30., 170., 10.],
        [0., 0., 170., 30.],
        [170., 0., 130., 30.],
    ];
    check(|_| {}, header, expected);
    let sizes = |grid: &mut BoxStyle| {
        grid.grid_container.auto_tracks = [70., 25.].map(|v| vec![GridTrackSize::Length(px(v))]);
    };
    let named = [
        (column(3), [40., 10.]),
        (in_row(-3), [60., 20.]),
        (column(-2), [80., 30.]),
    ];
    let expected = [
        [210., 0., 70., 25.],
        [0., 0., 70., 25.],
        [0., 25., 70., 25.],
    ];
    check(sizes, named, expected);
    let flexible = |grid: &mut BoxStyle| {
        grid.grid_container.auto_tracks[0] = vec![GridTrackSize::Fr(1.)];
        grid.gap = [px(6.); 2];
    };
    let wide = item([Span(2), Auto], [Auto; 2]);
    let spanned = [
        (wide, [40., 10.]),
        (span(1), [60., 20.]),
        (span(1), [200., 30.]),
    ];
    let expected = [
        [0., 0., 300., 10.],
        [0., 16., 94., 30.],
        [100., 16., 200., 30.],
    ];
    check(flexible, spanned, expected);
}
