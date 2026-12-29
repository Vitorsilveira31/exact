//! Columns and rows whose items' sizes depend on a width found from their content.

use super::*;

/// A text of `self.0` words, each 40 px wide on a 16 px line.
struct Text(i32);
impl MeasureLeaf for Text {
    fn natural_block_is_final(&self) -> bool {
        true
    }
    fn measure(&self, known: [Option<LayoutUnit>; 2]) -> Result<LeafMetrics, LeafFailure> {
        let word = px(40.).raw();
        let width = known[0].map_or(word * self.0, LayoutUnit::raw);
        let lines = |width: i32| {
            let on_a_line = (width / word).max(1);
            px(16. * ((self.0 + on_a_line - 1) / on_a_line) as f32)
        };
        let height = lines(width);
        let mut m = LeafMetrics::fixed([LayoutUnit::from_raw(width), known[1].unwrap_or(height)]);
        if known[0].is_none() {
            m.contributions[0].min_content = px(40.);
        }
        m.contributions[1] = MinMaxSizes::fixed(height);
        Ok(m)
    }
}

/// A flex box that neither shrinks nor has a minimum size.
fn flex(direction: FlexDirection, edit: impl Fn(&mut BoxStyle)) -> BoxStyle {
    let mut s = BoxStyle {
        display: Display::Flex,
        flex_direction: direction,
        flex_shrink: 0.,
        min_size: [LengthValue::Px(0.); 2],
        ..Default::default()
    };
    edit(&mut s);
    s
}
pub(super) fn row(edit: impl Fn(&mut BoxStyle)) -> BoxStyle {
    flex(FlexDirection::Row, edit)
}
pub(super) fn column(edit: impl Fn(&mut BoxStyle)) -> BoxStyle {
    flex(FlexDirection::Column, edit)
}
pub(super) fn root() -> (SimpleTree, NodeKey) {
    let mut tree = SimpleTree::default();
    let root = tree.insert(None, row(|s| s.size[0] = LengthValue::Px(300.)));
    (tree, root)
}
pub(super) fn text(
    tree: &mut SimpleTree,
    parent: NodeKey,
    words: i32,
    edit: impl Fn(&mut BoxStyle),
) {
    let mut style = row(edit);
    style.display = Display::Block;
    style.leaf_sizing = LeafSizing::BlockText;
    let leaf = tree.insert(Some(parent), style);
    tree.set_measured_leaf(leaf, tree.epoch(leaf), Some(std::rc::Rc::new(Text(words))))
        .unwrap();
}

/// The root's height, on which both solvers agree with every other box.
fn height(build: impl Fn() -> (SimpleTree, NodeKey)) -> LayoutUnit {
    let (fast, reference, _) = solve(build);
    assert_eq!(shapes(&fast), shapes(&reference));
    reference.fragments[reference.root.0 as usize].size.height
}

#[test]
fn a_column_narrowed_by_its_maximum_is_as_tall_as_its_wrapped_text() {
    let build = || {
        let (mut tree, root) = root();
        let outer = tree.insert(Some(root), column(|_| ()));
        let narrow = tree.insert(
            Some(outer),
            column(|s| s.max_size[0] = LengthValue::Px(50.)),
        );
        text(&mut tree, narrow, 2, |_| ());
        (tree, root)
    };
    assert_eq!(height(build), px(32.));
}

#[test]
fn a_column_is_as_tall_as_its_items_at_the_width_of_the_widest() {
    // The growing item is 30 px wide by itself, where its two words take two lines. The
    // 120 px text beside it in the column gives it room for one.
    let build = || {
        let (mut tree, root) = root();
        let outer = tree.insert(Some(root), row(|_| ()));
        let both = tree.insert(Some(outer), column(|_| ()));
        text(&mut tree, both, 3, |_| ());
        let line = tree.insert(Some(both), row(|_| ()));
        let grown = tree.insert(
            Some(line),
            column(|s| {
                s.size[0] = LengthValue::Px(30.);
                s.flex_grow = 1.;
            }),
        );
        text(&mut tree, grown, 2, |_| ());
        (tree, root)
    };
    assert_eq!(height(build), px(32.));
}

#[test]
fn a_percentage_width_set_by_an_edit_reads_the_width_of_the_widest_item() {
    // A column holds a 120 px text and an empty row, which an edit makes as wide as the
    // column. It went wrong only in a tree that already had a percentage, so
    // another box has one.
    let solvers = [flex_factory as SolverFactory, general_flex_factory];
    for (factory, whole) in solvers.into_iter().flat_map(|f| [(f, true), (f, false)]) {
        let (mut tree, root) = root();
        let half = row(|s| s.max_size[0] = LengthValue::Percent(0.5));
        tree.insert(Some(root), half);
        let both = tree.insert(Some(root), column(|_| ()));
        let line = tree.insert(Some(both), row(|_| ()));
        text(&mut tree, line, 3, |_| ());
        let empty = tree.insert(Some(both), row(|_| ()));
        let full = row(|s| s.size[0] = LengthValue::Percent(1.));
        let edited = edits::relaid_by(factory, whole, tree, root, &[(empty, full)]);
        let (_, size, _) = edited.iter().find(|s| s.0 == empty).unwrap();
        assert_eq!(size.width, px(120.));
    }
}

#[test]
fn a_stretched_item_shorter_at_the_width_of_the_line_shortens_its_column() {
    // The two words take two lines at 30 px and one at the 200 px of the box below them.
    let build = || {
        let (mut tree, root) = root();
        let both = tree.insert(Some(root), column(|s| s.min_size[0] = LengthValue::Auto));
        let line = tree.insert(Some(both), row(|_| ()));
        text(&mut tree, line, 2, |s| {
            s.size[0] = LengthValue::Px(30.);
            s.flex_grow = 1.;
        });
        tree.insert(Some(both), row(|s| s.size[0] = LengthValue::Px(200.)));
        (tree, root)
    };
    assert_eq!(height(build), px(16.));
}

#[test]
fn a_negative_margin_leaves_a_wrapping_row_as_wide_as_its_widest_item() {
    let build = || {
        let (mut tree, root) = root();
        let outer = tree.insert(Some(root), row(|_| ()));
        let wrapping = tree.insert(Some(outer), row(|s| s.flex_wrap = FlexWrap::Wrap));
        tree.insert(Some(wrapping), row(|s| s.margin[1] = LengthValue::Px(-3.)));
        text(&mut tree, wrapping, 1, |_| ());
        (tree, root)
    };
    let (fast, reference, _) = solve(build);
    assert_eq!(shapes(&fast), shapes(&reference));
    // The wrapping row comes third from last, before the two boxes around it.
    let wrapping = shapes(&reference).into_iter().rev().nth(2).unwrap();
    assert_eq!(wrapping.1.width, px(40.));
}

#[test]
fn a_wrapping_column_measures_its_items_at_its_own_width() {
    let build = || {
        let (mut tree, root) = root();
        let wrapping = tree.insert(
            Some(root),
            column(|s| {
                s.flex_wrap = FlexWrap::Wrap;
                s.size[0] = LengthValue::Px(120.);
            }),
        );
        text(&mut tree, wrapping, 5, |_| ());
        (tree, root)
    };
    assert_eq!(height(build), px(32.));
}

#[test]
fn a_percentage_height_reads_the_height_its_parent_stretched_to() {
    // The 16 px box makes the line's height. The column stretches to it, in a row whose own
    // height is indefinite.
    let mut tree = SimpleTree::default();
    let root = tree.insert(None, column(|s| s.size[0] = LengthValue::Px(300.)));
    let line = tree.insert(Some(root), row(|_| ()));
    tree.insert(Some(line), row(|s| s.size = [LengthValue::Px(16.); 2]));
    let stretched = tree.insert(Some(line), column(|_| ()));
    let half = [LengthValue::Px(20.), LengthValue::Percent(0.5)];
    let half = tree.insert(Some(stretched), row(|s| s.size = half));
    let layout = turn(tree, root, flex_factory, true);
    let half = layout.fragments.iter().find(|f| f.node == half).unwrap();
    assert_eq!(half.size.height, px(8.));
}

#[test]
fn a_wrapping_column_takes_items_of_fixed_width_on_the_fast_path() {
    // Three items of 32 px break into two lines of a 70 px column.
    let build = || {
        let column = BoxStyle {
            flex_direction: FlexDirection::Column,
            flex_wrap: FlexWrap::Wrap,
            size: [LengthValue::Px(300.), LengthValue::Px(70.)],
            ..container()
        };
        let (mut tree, root) = flat(column, &[]);
        for _ in 0..3 {
            let boxed = tree.insert(
                Some(root),
                BoxStyle {
                    display: Display::Flex,
                    flex_direction: FlexDirection::Column,
                    size: [LengthValue::Percent(0.5), LengthValue::Auto],
                    ..Default::default()
                },
            );
            let text = tree.insert(
                Some(boxed),
                BoxStyle {
                    display: Display::Block,
                    leaf_sizing: LeafSizing::BlockText,
                    ..Default::default()
                },
            );
            tree.set_measured_leaf(text, tree.epoch(text), Some(std::rc::Rc::new(Words)))
                .unwrap();
        }
        (tree, root)
    };
    let (fast, reference, took_fast) = solve(build);
    assert_eq!(shapes(&fast), shapes(&reference));
    assert_eq!(shapes(&fast).last().unwrap().2[2].x, px(150.));
    assert!(took_fast);
}

#[test]
fn a_percentage_padding_adds_to_a_width_found_from_the_content() {
    // 10% of 300 px beside a 40 px word.
    for direction in [FlexDirection::Row, FlexDirection::Column] {
        let build = || {
            let mut tree = SimpleTree::default();
            let root = tree.insert(
                None,
                flex(direction, |s| {
                    s.size[0] = LengthValue::Px(300.);
                    s.align_items = AlignItems::FlexStart;
                }),
            );
            let padded = tree.insert(
                Some(root),
                row(|s| s.padding[1] = LengthValue::Percent(0.1)),
            );
            text(&mut tree, padded, 1, |_| ());
            (tree, root)
        };
        let (fast, reference, _) = solve(build);
        assert_eq!(shapes(&fast), shapes(&reference), "{direction:?}");
        let padded = shapes(&reference).into_iter().rev().nth(1).unwrap();
        assert_eq!(padded.1.width, px(70.), "{direction:?}");
    }
}

#[test]
fn a_column_item_with_a_negative_margin_inside_holds_its_widest_text() {
    // The row's max-content sum is 37 px, less than its 40 px word.
    let mut tree = SimpleTree::default();
    let sized = |s: &mut BoxStyle| {
        s.size[0] = LengthValue::Px(300.);
        s.align_items = AlignItems::FlexEnd;
    };
    let root = tree.insert(None, column(sized));
    let wrapping = tree.insert(Some(root), row(|s| s.flex_wrap = FlexWrap::Wrap));
    text(&mut tree, wrapping, 1, |_| ());
    let narrowing = row(|s| s.margin[1] = LengthValue::Px(-3.));
    tree.insert(Some(wrapping), narrowing);
    let layout = shapes(&turn(tree, root, general_flex_factory, false));
    let wrapping = layout.iter().find(|s| s.0 == wrapping).unwrap();
    assert_eq!(wrapping.1.width, px(40.));
}

/// An item whose content is smaller than its minimum takes no part in the shrinking (CSS
/// Flexbox 1 §9.7 step 2), so the others shrink more. That shows where a shrink factor is
/// less than 1. The sizes are Chromium's.
#[test]
fn an_item_under_its_minimum_leaves_the_shrinking_to_the_others() {
    let px = LengthValue::Px;
    let auto = LengthValue::Auto;
    let [row_, column_] = [0, 1];
    // The axis, the line's size and its items: words, shrink factor, basis, minimum and maximum.
    let cases = [
        (
            row_,
            80.,
            [40., 40., 120.],
            [
                (4, 0.4, auto, auto, auto),
                (1, 1., auto, auto, auto),
                (1, 1., auto, px(120.), auto),
            ],
        ),
        // Content as wide as the minimum takes part.
        (
            row_,
            100.,
            [72., 40., 120.],
            [
                (4, 0.4, auto, auto, auto),
                (1, 1., auto, auto, auto),
                (3, 1., auto, px(120.), auto),
            ],
        ),
        (
            row_,
            60.,
            [80., 90., 40.],
            [
                (6, 0.4, px(400.), px(30.), px(80.)),
                (1, 0.4, auto, px(90.), auto),
                (3, 0.3, px(180.), auto, auto),
            ],
        ),
        (
            column_,
            20.,
            [48., 128., 45.609375],
            [
                (3, 0.3, auto, px(48.), auto),
                (5, 0., px(128.), px(48.), auto),
                (4, 0.4, px(180.), px(0.), auto),
            ],
        ),
    ];
    for (case, (a, line, expected, items)) in cases.into_iter().enumerate() {
        let (fast, reference, took_fast) = solve(|| {
            let mut tree = SimpleTree::default();
            let style = flex([FlexDirection::Row, FlexDirection::Column][a], |s| {
                s.size[0] = px(200.);
                s.size[a] = px(line);
            });
            let root = tree.insert(None, style);
            for (words, shrink, basis, min, max) in items {
                let item = column(|s| {
                    (s.flex_shrink, s.flex_basis) = (shrink, basis);
                    (s.min_size[a], s.max_size[a]) = (min, max);
                });
                let item = tree.insert(Some(root), item);
                text(&mut tree, item, words, |_| {});
            }
            (tree, root)
        });
        assert_eq!(shapes(&fast), shapes(&reference), "case {case}");
        assert_eq!(took_fast, a == 0, "case {case}");
        let children = &fast.fragments[fast.root.0 as usize].children;
        let sizes: Vec<_> = (children.iter())
            .map(|c| fast.fragments[c.fragment.0 as usize].size)
            .map(|size| [size.width, size.height][a].to_f64())
            .collect();
        assert_eq!(sizes, expected, "case {case}");
    }
}

/// An item under its minimum has no part in the rounding of a shrinking line either: the last
/// item gives up the one layout unit that is missing. The sizes are Chromium's.
#[test]
fn an_item_under_its_minimum_leaves_the_last_unit_to_the_others() {
    let unit = 1. / 64.;
    for a in [0, 1] {
        let (fast, reference, _) = solve(|| {
            let mut tree = SimpleTree::default();
            let style = flex([FlexDirection::Row, FlexDirection::Column][a], |s| {
                s.size[a] = LengthValue::Px(401. - unit);
            });
            let root = tree.insert(None, style);
            for (size, least) in [(Some(200.), 0.), (None, 1.), (Some(200.), 0.)] {
                let item = column(|s| {
                    s.flex_shrink = 1.;
                    s.flex_basis = size.map_or(LengthValue::Auto, LengthValue::Px);
                    s.min_size[a] = LengthValue::Px(least);
                });
                let item = tree.insert(Some(root), item);
                tree.insert(Some(item), column(|_| {}));
            }
            (tree, root)
        });
        assert_eq!(shapes(&fast), shapes(&reference), "{a}");
        let children = &fast.fragments[fast.root.0 as usize].children;
        let sizes: Vec<_> = (children.iter())
            .map(|c| fast.fragments[c.fragment.0 as usize].size)
            .map(|size| [size.width, size.height][a].to_f64())
            .collect();
        assert_eq!(sizes, [200., 1., 200. - f64::from(unit)], "{a}");
    }
}

/// An item over its maximum shrinks from the width of its content (CSS Flexbox 1 §9.7), which
/// decides what the others give up. The widths are Chromium's.
#[test]
fn an_item_over_its_maximum_shrinks_from_the_width_of_its_content() {
    // The row's width and its items: words, shrink factor, minimum and maximum.
    let none = f32::INFINITY;
    let cases: [(f32, &[(i32, f32, f32, f32)], &[f64]); 6] = [
        (
            390.,
            &[(10, 1., 0., 300.), (10, 1., 0., none)],
            &[195., 195.],
        ),
        (
            300.,
            &[(10, 1., 0., 300.), (3, 1., 0., none)],
            &[230.765625, 69.234375],
        ),
        (
            200.,
            &[(10, 0.4, 0., 100.), (4, 0.3, 0., none)],
            &[100., 100.],
        ),
        (
            200.,
            &[(5, 1., 0., 100.), (5, 2., 0., 120.), (2, 1., 0., none)],
            &[100., 50., 50.],
        ),
        (
            500.,
            &[(10, 1., 0., 300.), (10, 1., 0., 300.), (1, 0., 0., none)],
            &[230., 230., 40.],
        ),
        (150., &[(4, 1., 120., 130.), (6, 1., 0., 90.)], &[120., 30.]),
    ];
    for (width, items, expected) in cases {
        let (fast, reference, took_fast) = solve(|| {
            let mut tree = SimpleTree::default();
            let root = tree.insert(None, row(|s| s.size[0] = LengthValue::Px(width)));
            for &(words, shrink, min, max) in items {
                let item = row(|s| {
                    s.flex_shrink = shrink;
                    s.min_size[0] = LengthValue::Px(min);
                    if max < none {
                        s.max_size[0] = LengthValue::Px(max);
                    }
                });
                let item = tree.insert(Some(root), item);
                text(&mut tree, item, words, |_| {});
            }
            (tree, root)
        });
        assert_eq!(shapes(&fast), shapes(&reference), "{width} {items:?}");
        assert!(took_fast, "{width} {items:?}");
        let children = &fast.fragments[fast.root.0 as usize].children;
        let widths = children
            .iter()
            .map(|c| fast.fragments[c.fragment.0 as usize].size.width);
        let widths: Vec<_> = widths.map(LayoutUnit::to_f64).collect();
        assert_eq!(widths, expected, "{width} {items:?}");
    }
}

/// The automatic minimum of an item is over its flex basis (CSS Flexbox 1 §4.5), and breaks the
/// line or takes from the others. The places and widths are Chromium's.
#[test]
fn an_item_wider_than_its_flex_basis_has_the_width_of_its_longest_word() {
    // The row's width, whether it wraps, its items' words, factors, basis and maximum, and their
    // places and widths.
    let none = f32::INFINITY;
    type Item = (i32, [f32; 2], f32, f32);
    let cases: [(f32, bool, &[Item], &[[f64; 3]]); 4] = [
        (
            200.,
            false,
            &[(3, [0., 1.], 20., none), (10, [0., 1.], 50., none)],
            &[[0., 0., 40.], [40., 0., 50.]],
        ),
        (
            100.,
            true,
            &[
                (2, [1., 1.], 0., none),
                (3, [1., 1.], 10., none),
                (1, [0., 0.], 30., none),
            ],
            &[[0., 0., 45.], [45., 0., 55.], [0., 48., 40.]],
        ),
        (
            60.,
            false,
            &[(2, [0., 1.], 30., none), (2, [0., 1.], 50., none)],
            &[[0., 0., 40.], [40., 0., 40.]],
        ),
        (
            90.,
            true,
            &[
                (5, [0., 1.], 20., 30.),
                (5, [0., 1.], 20., none),
                (5, [0., 1.], 60., none),
            ],
            &[[0., 0., 30.], [30., 0., 40.], [0., 80., 60.]],
        ),
    ];
    for (width, wraps, items, expected) in cases {
        let (fast, reference, took_fast) = solve(|| {
            let mut tree = SimpleTree::default();
            let line = row(|s| {
                s.size[0] = LengthValue::Px(width);
                if wraps {
                    s.flex_wrap = FlexWrap::Wrap;
                }
            });
            let root = tree.insert(None, line);
            for &(words, [grow, shrink], basis, max) in items {
                let item = row(|s| {
                    (s.flex_grow, s.flex_shrink) = (grow, shrink);
                    s.flex_basis = LengthValue::Px(basis);
                    s.min_size[0] = LengthValue::Auto;
                    if max < none {
                        s.max_size[0] = LengthValue::Px(max);
                    }
                });
                let item = tree.insert(Some(root), item);
                text(&mut tree, item, words, |s| s.flex_shrink = 1.);
            }
            (tree, root)
        });
        assert_eq!(shapes(&fast), shapes(&reference), "{width} {items:?}");
        let children = &fast.fragments[fast.root.0 as usize].children;
        let boxes = children.iter().map(|c| {
            let at = [c.offset.x, c.offset.y];
            let width = fast.fragments[c.fragment.0 as usize].size.width;
            [at[0], at[1], width].map(LayoutUnit::to_f64)
        });
        assert_eq!(boxes.collect::<Vec<_>>(), expected, "{width} {items:?}");
        assert!(took_fast, "{width} {items:?}");
    }
}

/// An item narrower than its content is laid out at that width only, not at its content's first.
#[test]
fn a_line_that_shrinks_its_item_costs_what_one_with_room_does() {
    let px = LengthValue::Px;
    let work = |width| {
        declined::check(|| {
            let mut tree = SimpleTree::default();
            let root = tree.insert(None, row(|s| s.size[0] = px(width)));
            let mut at = root;
            for level in 1..=4 {
                let limited = row(|s| {
                    (s.flex_shrink, s.min_size[0]) = (1., LengthValue::Auto);
                    s.max_size[0] = px(2000.);
                    if level == 4 {
                        s.flex_wrap = FlexWrap::Wrap;
                    }
                });
                at = tree.insert(Some(at), limited);
            }
            for _ in 0..4 {
                tree.insert(Some(at), row(|s| s.size = [px(90.), px(10.)]));
            }
            (tree, root)
        })
    };
    assert_eq!(work(200.), work(1000.));
}

/// The width that a line of indefinite width gives an item is indefinite. The column takes the
/// fast path at it, since nothing in it reads a percentage of that width.
#[test]
fn an_item_that_keeps_its_width_in_a_line_of_indefinite_width_takes_the_fast_path() {
    let steps = |definite| {
        let mut tree = SimpleTree::default();
        let line = tree.insert(None, row(|_| ()));
        let limited = column(|s| s.max_size[0] = LengthValue::Px(2000.));
        let item = tree.insert(Some(line), limited);
        tree.insert(Some(item), row(|s| s.size = [LengthValue::Px(90.); 2]));
        let space = ConstraintSpace {
            fixed: [Some((px(600.), Definite(definite))), None],
            ..Default::default()
        };
        declined::works_in(space, tree, line, &[])[0].1
    };
    assert_eq!(steps(false), steps(true));
}

/// A text of three words that counts how often its widths are asked for.
struct Asked(std::rc::Rc<std::cell::Cell<u32>>);
impl MeasureLeaf for Asked {
    fn natural_block_is_final(&self) -> bool {
        true
    }
    fn measure(&self, known: [Option<LayoutUnit>; 2]) -> Result<LeafMetrics, LeafFailure> {
        self.0.set(self.0.get() + u32::from(known[0].is_none()));
        Text(3).measure(known)
    }
}

/// In a row as wide as its content, an item that is a container of a given width counts at that
/// width: its automatic minimum is no more (CSS Flexbox 1 §4.5). Its text is asked for its own
/// widths only where the item starts from a flex basis, which that minimum can raise.
#[test]
fn an_item_of_a_given_width_is_not_asked_for_its_content_width() {
    let px = LengthValue::Px;
    let cases = [
        (px(100.), LengthValue::Auto, 100., false),
        (px(20.), LengthValue::Auto, 20., false),
        (px(100.), px(10.), 40., true),
        (px(20.), px(10.), 20., true),
        (LengthValue::Auto, LengthValue::Auto, 120., true),
    ];
    for display in [Display::Flex, Display::Block] {
        for (width, basis, expected, asks) in cases {
            let asked = std::rc::Rc::default();
            let build = || {
                let (mut tree, root) = root();
                let fitted = tree.insert(Some(root), row(|_| ()));
                let item = column(|s| {
                    s.display = display;
                    (s.size[0], s.flex_basis) = (width, basis);
                    s.min_size[0] = LengthValue::Auto;
                });
                let item = tree.insert(Some(fitted), item);
                let style = BoxStyle {
                    display: Display::Block,
                    leaf_sizing: LeafSizing::BlockText,
                    ..Default::default()
                };
                let text = tree.insert(Some(item), style);
                let source = std::rc::Rc::new(Asked(std::rc::Rc::clone(&asked)));
                tree.set_measured_leaf(text, tree.epoch(text), Some(source))
                    .unwrap();
                (tree, root)
            };
            let case = format!("{display:?} {width:?} {basis:?}");
            let (fast, reference, took_fast) = solve(build);
            assert!(took_fast, "{case}");
            assert_eq!(shapes(&fast), shapes(&reference), "{case}");
            let children = &fast.fragments[fast.root.0 as usize].children;
            let fitted = children.iter().next().unwrap().fragment;
            let width = fast.fragments[fitted.0 as usize].size.width;
            assert_eq!(width, super::px(expected), "{case}");
            asked.set(0);
            let (tree, root) = build();
            turn(tree, root, counted, true);
            assert_eq!(asked.get() > 0, asks, "{case}");
        }
    }
}
