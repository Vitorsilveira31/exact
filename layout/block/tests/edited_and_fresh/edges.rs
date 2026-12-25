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
