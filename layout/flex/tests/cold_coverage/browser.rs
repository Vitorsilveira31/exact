//! Boxes measured in Chromium 159: both solvers give them.

use super::*;

/// A box and its children.
struct Tree(BoxStyle, Vec<Tree>);

fn insert(tree: &mut SimpleTree, parent: Option<NodeKey>, Tree(style, kids): &Tree) -> NodeKey {
    let node = tree.insert(parent, style.clone());
    for kid in kids {
        insert(tree, Some(node), kid);
    }
    node
}

/// Appends the width, height, x and y of each box in tree order, from the root's corner.
fn boxes(t: &CanonicalTree, id: FragmentId, at: LayoutPoint, out: &mut Vec<[f64; 4]>) {
    let f = &t.fragments[id.0 as usize];
    out.push([f.size.width, f.size.height, at.x, at.y].map(|v| v.to_f64()));
    let mut kids: Vec<_> = f.children.iter().collect();
    kids.sort_by_key(|c| t.fragments[c.fragment.0 as usize].node.index);
    for c in kids {
        let at = LayoutPoint {
            x: at.x + c.offset.x,
            y: at.y + c.offset.y,
        };
        boxes(t, c.fragment, at, out);
    }
}

fn check(case: &str, tree: Tree, expected: &[[f64; 4]]) {
    let build = || {
        let mut out = SimpleTree::default();
        let root = insert(&mut out, None, &tree);
        (out, root)
    };
    let (cold, general, _) = solve(build);
    for (solver, t) in [("cold", &cold), ("general", &general)] {
        let mut got = vec![];
        boxes(t, t.root, LayoutPoint::default(), &mut got);
        assert_eq!(got, expected, "{case}, {solver}");
    }
}

fn px(v: f32) -> LengthValue {
    LengthValue::Px(v)
}

fn pct(v: f32) -> LengthValue {
    LengthValue::Percent(v)
}

const AUTO: LengthValue = LengthValue::Auto;

/// A flex container that does not shrink, edited by `edit`.
fn flex(edit: impl Fn(&mut BoxStyle), kids: Vec<Tree>) -> Tree {
    let mut style = BoxStyle {
        display: Display::Flex,
        flex_shrink: 0.,
        align_content: AlignContent::FlexStart,
        ..Default::default()
    };
    edit(&mut style);
    Tree(style, kids)
}

fn column(edit: impl Fn(&mut BoxStyle), kids: Vec<Tree>) -> Tree {
    flex(
        |s| {
            s.flex_direction = FlexDirection::Column;
            edit(s);
        },
        kids,
    )
}

fn wrapping(edit: impl Fn(&mut BoxStyle), kids: Vec<Tree>) -> Tree {
    column(
        |s| {
            s.flex_wrap = FlexWrap::Wrap;
            edit(s);
        },
        kids,
    )
}

fn sized(width: f32, height: f32) -> Tree {
    flex(|s| s.size = [px(width), px(height)], vec![])
}

#[test]
fn a_wrapping_column_breaks_at_its_own_height_while_its_content_is_measured() {
    // Each page is a column. The wrapping column in it holds two boxes 20 px wide.
    let case = |name: &str, page: LengthValue, edit: fn(&mut BoxStyle), h: [f64; 4]| {
        let [first, second, column, all] = h;
        let inner = wrapping(
            edit,
            vec![sized(20., first as f32), sized(20., second as f32)],
        );
        check(
            name,
            self::column(|s| s.size = [px(300.), page], vec![inner]),
            &[
                [300., all, 0., 0.],
                [300., column, 0., 0.],
                [20., first, 0., 0.],
                [20., second, 20., 0.],
            ],
        );
    };
    let maximum = |s: &mut BoxStyle| s.max_size[1] = px(70.);
    case("maximum", AUTO, maximum, [32., 50., 50., 50.]);
    let height = |s: &mut BoxStyle| {
        s.size[1] = px(20.);
        s.flex_basis = px(0.);
    };
    case("height", AUTO, height, [8., 16., 16., 16.]);
    // A percentage does not resolve while the content is measured, so the content that the
    // automatic minimum or the maximum reads is one line tall.
    let height = |s: &mut BoxStyle| {
        s.size[1] = pct(1.);
        s.padding[2] = px(8.);
        s.flex_shrink = 1.;
    };
    case("percent height", px(150.), height, [46., 112., 158., 150.]);
    let maximum = |s: &mut BoxStyle| s.max_size[1] = pct(0.5);
    case("percent maximum", px(36.), maximum, [8., 12., 18., 36.]);
}

#[test]
fn a_wrapping_column_beside_a_positioned_box_breaks_at_its_maximum() {
    let placed = flex(
        |s| {
            s.position = Position::Absolute;
            s.margin[2] = AUTO;
        },
        vec![],
    );
    let maximum = |s: &mut BoxStyle| s.max_size[1] = px(70.);
    let inner = wrapping(maximum, vec![sized(20., 16.), sized(20., 60.)]);
    check(
        "maximum",
        column(|s| s.size[0] = px(300.), vec![placed, inner]),
        &[
            [300., 60., 0., 0.],
            [0., 0., 0., 0.],
            [300., 60., 0., 0.],
            [20., 16., 0., 0.],
            [20., 60., 20., 0.],
        ],
    );
}

#[test]
fn an_item_of_a_wrapping_column_sizes_its_line_at_its_used_height() {
    // The second item takes the 60 px the first leaves, which hold one of its two boxes.
    for align in [AlignItems::FlexStart, AlignItems::Stretch] {
        let grows = |s: &mut BoxStyle| {
            s.flex_grow = 1.;
            s.flex_basis = px(0.);
            s.min_size[1] = px(0.);
        };
        let page = |s: &mut BoxStyle| {
            s.size = [px(300.), px(100.)];
            s.align_items = align;
        };
        let inner = wrapping(grows, vec![sized(30., 40.), sized(50., 40.)]);
        check(
            &format!("{align:?}"),
            wrapping(page, vec![sized(10., 40.), inner]),
            &[
                [300., 100., 0., 0.],
                [10., 40., 0., 0.],
                [80., 60., 0., 40.],
                [30., 40., 0., 40.],
                [50., 40., 30., 40.],
            ],
        );
    }
    // The height of an item in a column of automatic height is not definite: percentages of
    // it do not resolve, for its width as for its height.
    let full = flex(|s| s.size = [px(50.), pct(1.)], vec![sized(50., 16.)]);
    let page = |s: &mut BoxStyle| {
        s.size[0] = px(300.);
        s.align_items = AlignItems::FlexStart;
    };
    check(
        "indefinite height",
        wrapping(page, vec![wrapping(|_| {}, vec![sized(30., 16.), full])]),
        &[
            [300., 32., 0., 0.],
            [50., 32., 0., 0.],
            [30., 16., 0., 0.],
            [50., 16., 0., 16.],
            [50., 16., 0., 16.],
        ],
    );
}

#[test]
fn an_item_fits_its_width_again_when_percentages_inside_it_resolve() {
    // The item is 0 tall, and so is the wrapping column in it, which breaks at that height.
    let inner = |s: &mut BoxStyle| {
        s.size[1] = pct(1.);
        s.flex_basis = px(0.);
        s.min_size[1] = px(0.);
    };
    let inner = wrapping(inner, vec![sized(200., 16.), sized(8., 0.)]);
    let page = |s: &mut BoxStyle| {
        s.size = [px(300.), px(400.)];
        s.align_items = AlignItems::FlexStart;
    };
    check(
        "resolved to zero",
        column(page, vec![column(|_| {}, vec![inner])]),
        &[
            [300., 400., 0., 0.],
            [208., 0., 0., 0.],
            [208., 0., 0., 0.],
            [200., 16., 0., 0.],
            [8., 0., 200., 0.],
        ],
    );
}

#[test]
fn a_wrapping_column_keeps_its_lines_at_an_indefinite_height() {
    // The margin takes 3 px from the 32 px of the first two boxes.
    let page = |height: LengthValue| {
        let last = flex(
            |s| {
                s.size = [px(20.), px(0.)];
                s.margin[2] = px(-3.);
            },
            vec![],
        );
        let start = |s: &mut BoxStyle| s.align_items = AlignItems::FlexStart;
        let inner = wrapping(start, vec![sized(30., 16.), sized(50., 16.), last]);
        column(|s| s.size = [px(300.), height], vec![inner])
    };
    check(
        "indefinite",
        page(AUTO),
        &[
            [300., 29., 0., 0.],
            [300., 29., 0., 0.],
            [30., 16., 0., 0.],
            [50., 16., 0., 16.],
            [20., 0., 0., 32.],
        ],
    );
    check(
        "definite",
        page(px(400.)),
        &[
            [300., 400., 0., 0.],
            [300., 29., 0., 0.],
            [30., 16., 0., 0.],
            [50., 16., 30., 0.],
            [20., 0., 30., 16.],
        ],
    );
}

#[test]
fn a_wrapping_column_counts_its_lines_with_items_at_their_max_content_width() {
    // Half of the second item's 200 px wraps its boxes into 48 px, which do not fit under
    // the first item.
    let half = flex(
        |s| {
            s.size[0] = pct(0.5);
            s.flex_wrap = FlexWrap::Wrap;
        },
        vec![sized(80., 24.), sized(120., 24.)],
    );
    let inner = wrapping(
        |s| s.size[1] = px(60.),
        vec![sized(200., 16.), flex(|_| {}, vec![half])],
    );
    check(
        "percentage inside",
        flex(|s| s.size[0] = px(10.), vec![inner]),
        &[
            [10., 60., 0., 0.],
            [400., 60., 0., 0.],
            [200., 16., 0., 0.],
            [200., 48., 200., 0.],
            [100., 48., 200., 0.],
            [80., 24., 200., 0.],
            [120., 24., 200., 24.],
        ],
    );
    // The first item's maximum wraps its boxes into 80 px, which leave no room for the
    // second in a line of 150 px.
    let capped = wrapping(
        |s| s.max_size[0] = px(50.),
        vec![flex(
            |s| s.flex_wrap = FlexWrap::Wrap,
            vec![sized(40., 40.), sized(40., 40.)],
        )],
    );
    let inner = wrapping(|s| s.size[1] = px(150.), vec![capped, sized(50., 96.)]);
    check(
        "maximum",
        flex(|s| s.size[0] = px(10.), vec![inner]),
        &[
            [10., 150., 0., 0.],
            [100., 150., 0., 0.],
            [50., 80., 0., 0.],
            [50., 80., 0., 0.],
            [40., 40., 0., 0.],
            [40., 40., 0., 40.],
            [50., 96., 50., 0.],
        ],
    );
}

#[test]
fn an_aligned_absolute_box_that_overflows_its_insets_stays_in_its_container() {
    let positioned = |align: AlignSelf, top: f32, bottom: f32, height: f32| {
        flex(
            |s| {
                s.position = Position::Absolute;
                s.align_self = align;
                s.grid_item.align_self = GridAlignment::Standard(align);
                s.inset = [px(top), AUTO, px(bottom), AUTO];
                s.size = [px(10.), px(height)];
            },
            vec![],
        )
    };
    let page = |edit: fn(&mut BoxStyle), kids: Vec<Tree>, tops: &[(f64, f64)]| {
        let mut expected = vec![[100., 40., 0., 0.]; 2];
        expected.extend(tops.iter().map(|&(height, y)| [10., height, 0., y]));
        let page = |s: &mut BoxStyle| {
            s.position = Position::Relative;
            s.size = [px(100.), px(40.)];
            edit(s);
        };
        check("absolute", flex(|_| {}, vec![flex(page, kids)]), &expected);
    };
    let kids = || {
        vec![
            positioned(AlignSelf::Center, 0., 10., 36.),
            positioned(AlignSelf::FlexEnd, 10., 0., 50.),
            positioned(AlignSelf::FlexEnd, 0., 20., 30.),
            positioned(AlignSelf::Auto, 0., 20., 30.),
            positioned(AlignSelf::Center, 10., 10., 30.),
        ]
    };
    let tops = [(36., 0.), (50., 0.), (30., 0.), (30., 0.), (30., 5.)];
    page(|_| {}, kids(), &tops);
    page(|s| s.display = Display::Block, kids(), &tops);
    // A scroll container reaches past the edge its content is scrolled to: the top one here.
    let kids = vec![
        positioned(AlignSelf::Center, 10., 10., 60.),
        positioned(AlignSelf::FlexEnd, 10., 0., 50.),
    ];
    let scrolls_up = |s: &mut BoxStyle| {
        s.overflow = [Overflow::Hidden; 2];
        s.flex_wrap = FlexWrap::WrapReverse;
    };
    page(scrolls_up, kids, &[(60., -20.), (50., -10.)]);
}
