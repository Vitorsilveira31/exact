//! An edit of a box's own edges, where its container had sized the box by them.
use super::*;

/// A container that gives a box its size gives it no less than the box's padding, border and
/// scrollbar gutters. New ones change that size, though the box may keep the one it was given.
#[test]
fn new_edges_change_the_size_that_a_container_gave_the_box() {
    let sides = |[top, right, bottom, left]: [i32; 4]| LayoutSides {
        top: units(top),
        right: units(right),
        bottom: units(bottom),
        left: units(left),
    };
    let edges = |s: &BoxStyle, padding: [f32; 4], border, gutter| BoxStyle {
        padding: padding.map(px),
        border: sides(border),
        scrollbar_gutter: sides(gutter),
        ..s.clone()
    };
    let none = [0; 4];
    let edited = |s: &BoxStyle, gutter: [i32; 4]| {
        let wider = gutter.map(|side| side * 2);
        [
            edges(s, [9., 0., 0., 0.], none, gutter),
            edges(s, [0., 0., 9., 0.], none, gutter),
            edges(s, [0., 9., 0., 5.], none, gutter),
            edges(s, [0.; 4], [9, 0, 0, 0], gutter),
            edges(s, [0.; 4], none, wider),
            edges(s, [0.; 4], none, none),
        ]
    };
    let auto = LengthValue::Auto;
    let displays = [Display::Block, Display::Flex, Display::Grid];
    let gutters = [none, [0, 12, 12, 0], [12, 0, 0, 12]];
    for around in displays {
        for inside in displays {
            for gutter in gutters {
                for (height, room, content) in [
                    (auto, 0., 0.),
                    (auto, 0., 7.),
                    (auto, 15., 0.),
                    (auto, 60., 7.),
                    (px(12.), 0., 0.),
                    (px(30.), 15., 7.),
                ] {
                    for inset in [Some([px(4.), px(4.)]), Some([px(4.), auto]), None] {
                        let mut scrolls = style(inside);
                        (scrolls.overflow, scrolls.size[1]) = ([Overflow::Scroll; 2], height);
                        scrolls.box_sizing = BoxSizing::BorderBox;
                        if let Some([top, bottom]) = inset {
                            scrolls.position = Position::Absolute;
                            scrolls.inset = [top, px(4.), bottom, px(4.)];
                        }
                        let mut container = sized(px(100.), px(room));
                        (container.display, container.position) = (around, Position::Relative);
                        let start = edges(&scrolls, [0.; 4], none, gutter);
                        let tree = || {
                            let content = node(sized(auto, px(content)), vec![]);
                            let scroller = node(start.clone(), vec![content]);
                            node(container.clone(), vec![scroller])
                        };
                        for next in edited(&scrolls, gutter) {
                            let edits = [Edit::Style(1, next), Edit::Style(1, start.clone())];
                            assert_fresh(tree(), &edits);
                        }
                    }
                }
            }
        }
    }
}

/// Each column of a grid in vertical text is as high as its share of 220px. The first item's padding
/// is a percentage of that height, which the content of the second one changes.
#[test]
fn a_padding_in_vertical_text_follows_its_column() {
    let mut columns = grid(Display::Grid, 2);
    columns.grid = GridStyle {
        columns: vec![GridTrackSize::Auto; 2],
        rows: vec![GridTrackSize::Length(px(16.))],
    }
    .into();
    columns.writing.mode = WritingMode::VerticalRl;
    columns.size[0] = px(220.);
    let clips = BoxStyle {
        padding: [px(0.), px(0.), px(0.), LengthValue::Percent(0.05)],
        overflow: [Overflow::Hidden; 2],
        ..style(Display::Block)
    };
    let high = |height| sized(LengthValue::Auto, px(height));
    let columns = node(
        columns,
        vec![
            node(clips, vec![node(high(16.), vec![]); 2]),
            node(high(48.), vec![]),
        ],
    );
    let page = node(style(Display::Block), vec![columns]);
    assert_fresh(
        page,
        &[Edit::Style(5, high(16.)), Edit::Style(5, high(80.))],
    );
}

/// A row whose cells share no baseline has it at a cell's lower content edge (CSS Tables 3 §3.10),
/// so an item beside the table moves with the cell's padding and border.
#[test]
fn new_edges_of_a_cell_move_the_baseline_of_its_table() {
    let mut table = grid(Display::Table, 1);
    table.part = Some(BoxPart::NestedTable);
    table.size[0] = px(40.);
    let line = BoxStyle {
        align_items: AlignItems::Baseline,
        ..flex(FlexDirection::Row)
    };
    for (display, part) in [
        (Display::Block, Some(BoxPart::TableCell)),
        (Display::TableCell, None),
    ] {
        for overflow in [Overflow::Visible, Overflow::Clip, Overflow::Hidden] {
            let cell = |padding, border| BoxStyle {
                padding: [px(0.), px(0.), px(padding), px(0.)],
                border: LayoutSides {
                    bottom: units(border),
                    ..Default::default()
                },
                min_size: [LengthValue::Auto, px(25.)],
                overflow: [overflow; 2],
                box_sizing: BoxSizing::BorderBox,
                part,
                ..style(display)
            };
            let table = node(table.clone(), vec![node(cell(0., 0), vec![])]);
            let beside = node(sized(px(20.), px(10.)), vec![]);
            let edits = [(9., 0), (9., 5), (0., 5), (0., 0)];
            assert_fresh(
                node(line.clone(), vec![table, beside]),
                &edits.map(|(padding, border)| Edit::Style(2, cell(padding, border))),
            );
        }
    }
}

/// A flex column adds the height of a table's caption to the table's flex basis, its height or the
/// height by its ratio, also where the caption takes what the padding of a cell gives up and the
/// content stays as high.
#[test]
fn a_caption_that_takes_the_padding_of_a_cell_lengthens_its_table() {
    let part = |part, height, padding| BoxStyle {
        part: Some(part),
        min_size: [LengthValue::Auto, height],
        padding: [px(0.), px(0.), px(padding), px(0.)],
        box_sizing: BoxSizing::BorderBox,
        ..style(Display::Block)
    };
    let cell = |padding| part(BoxPart::TableCell, LengthValue::Auto, padding);
    let caption = |height| part(BoxPart::TableCaption, px(height), 0.);
    let turn = |padding, height| {
        Edit::AtOnce(vec![
            Edit::Style(3, cell(padding)),
            Edit::Style(5, caption(height)),
        ])
    };
    let content = || node(sized(px(20.), px(10.)), vec![]);
    let auto = LengthValue::Auto;
    let square = Some(AspectRatio::new(1., 1.));
    for (flex_basis, height, aspect_ratio) in [
        (px(100.), auto, None),
        (auto, px(100.), None),
        (auto, auto, square),
    ] {
        let table = BoxStyle {
            part: Some(BoxPart::NestedTable),
            aspect_ratio,
            flex_basis,
            flex_shrink: 0.,
            size: [auto, height],
            box_sizing: BoxSizing::BorderBox,
            ..grid(Display::Table, 1)
        };
        let table = node(
            table,
            vec![
                node(part(BoxPart::TableCell, px(20.), 0.), vec![]),
                node(cell(10.), vec![content()]),
                node(caption(10.), vec![]),
            ],
        );
        let column = node(flex(FlexDirection::Column), vec![table, content()]);
        assert_fresh(column, &[turn(0., 20.), turn(10., 10.), turn(0., 20.)]);
    }
}

/// While the page has a height, the positioned box is higher than its padding. The grid keeps the
/// layouts it made without one, where the padding alone gives the box its height.
#[test]
fn the_padding_of_a_positioned_box_counts_when_its_page_loses_its_height() {
    let page = |height| {
        let mut s = style(Display::Grid);
        s.size = [px(300.), height];
        s
    };
    let around = |display| {
        let mut s = style(display);
        s.position = Position::Relative;
        s
    };
    let sticky = {
        let mut s = style(Display::Block);
        s.position = Position::Sticky;
        s
    };
    for display in [Display::Flex, Display::Grid] {
        let positioned = |top, border| BoxStyle {
            position: Position::Absolute,
            inset: [px(0.); 4],
            box_sizing: BoxSizing::BorderBox,
            padding: [px(top), px(0.), px(0.), px(0.)],
            border: LayoutSides {
                top: units(border),
                ..Default::default()
            },
            ..style(display)
        };
        for [from, to] in [[2., 12.], [12., 2.]] {
            for edited in [positioned(to, 0), positioned(from, to as i32)] {
                for outer in [Display::Block, Display::Grid] {
                    let boxes = vec![
                        node(around(outer), vec![node(positioned(from, 0), vec![])]),
                        node(sticky.clone(), vec![]),
                    ];
                    let edits = [
                        Edit::Style(0, page(LengthValue::Auto)),
                        Edit::Style(0, page(px(400.))),
                        Edit::Style(2, edited.clone()),
                        Edit::Style(0, page(LengthValue::Auto)),
                    ];
                    assert_fresh(node(page(px(400.)), boxes), &edits);
                }
            }
        }
    }
}
