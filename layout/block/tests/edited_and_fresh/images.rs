//! Images that load, or change, after a layout.
use super::*;

/// The source of an image that has not loaded.
const UNLOADED: i32 = 1000;

/// The source of an image of tens of these sizes.
const fn loaded(width: i32, height: i32) -> i32 {
    UNLOADED + 100 * width + height
}

/// [`Words`], or an image from [`UNLOADED`] on.
pub fn source(n: i32) -> Option<Rc<dyn MeasureLeaf>> {
    if n < UNLOADED {
        return Some(Rc::new(Words(n)));
    }
    let size = [(n - UNLOADED) / 100, n % 100].map(|v| 10 * v);
    let mut image = LeafMetrics::fixed(size.map(units));
    image.has_natural_size = n != UNLOADED;
    image.ratio = (n != UNLOADED).then(|| f64::from(size[0]) / f64::from(size[1]));
    Some(Rc::new(image))
}

/// Every size, limit and flex property that can let an image keep its box or follow its source.
#[test]
fn a_box_follows_an_image_that_loads_and_is_replaced_by_one_of_another_ratio() {
    let auto = LengthValue::Auto;
    let sizes = [auto, px(30.), LengthValue::Percent(0.5)];
    let places: [fn(&mut BoxStyle); 6] = [
        |_| {},
        |s| s.max_size[0] = LengthValue::Percent(1.),
        |s| s.flex_grow = 1.,
        |s| s.flex_basis = px(25.),
        |s| s.aspect_ratio = Some(AspectRatio::new(3., 1.)),
        |s| (s.position, s.inset[1]) = (Position::Absolute, px(4.)),
    ];
    let mut around = vec![style(Display::Block), column(), grid(Display::Grid, 2)];
    for align in [AlignItems::Stretch, AlignItems::Center] {
        let mut row = flex(FlexDirection::Row);
        row.align_items = align;
        around.push(row);
    }
    for container in around {
        for width in sizes {
            for height in [auto, px(16.), LengthValue::Percent(0.5)] {
                for (which, place) in places.iter().enumerate() {
                    let mut s = sized(width, height);
                    place(&mut s);
                    let ratio_from_host = s.aspect_ratio.is_none();
                    s.leaf_sizing = LeafSizing::Replaced { ratio_from_host };
                    let image = Node(s, UNLOADED, vec![]);
                    // As an item, and in one that its column grows or shrinks.
                    for (inside, room) in [(false, auto), (true, auto), (true, px(40.))] {
                        let mut inner = container.clone();
                        inner.position = Position::Relative;
                        inner.size[1] = room;
                        let mut item = image.clone();
                        if inside {
                            let mut grown = style(Display::Block);
                            grown.flex_grow = 1.;
                            item = node(grown, vec![text(style(Display::Block), 4), item]);
                        }
                        let at = if inside { 4 } else { 2 };
                        let inner = node(inner, vec![item, text(style(Display::Block), 3)]);
                        let root = node(column(), vec![inner, text(style(Display::Block), 2)]);
                        let edits = [
                            Edit::Text(at, loaded(6, 3)),
                            Edit::Text(at + 1, 5),
                            Edit::Text(at, loaded(3, 6)),
                            Edit::Text(at, loaded(90, 2)),
                            Edit::Undone(vec![Edit::Text(at, UNLOADED)]),
                            Edit::Text(at, UNLOADED),
                        ];
                        let result = std::panic::catch_unwind(|| assert_fresh(root, &edits));
                        let display = (container.display, container.align_items);
                        assert!(
                            result.is_ok(),
                            "{display:?} {width:?} {height:?} {which} {inside} {room:?}"
                        );
                    }
                }
            }
        }
    }
}

/// The automatic minimum of an image with both sizes is the width its height gives it, up to its
/// own width, whether it has loaded or not (CSS Flexbox 1 §4.5). Chromium's sizes.
#[test]
fn an_image_shrinks_to_the_width_that_its_height_gives_it() {
    let images = [UNLOADED, loaded(4, 2), loaded(6, 6), loaded(3, 9)];
    for (source, natural) in images
        .into_iter()
        .zip([None, Some(2.), Some(1.), Some(1. / 3.)])
    {
        for own in [None, Some(2.)] {
            let Some(ratio) = own.or(natural) else {
                continue;
            };
            for [width, height] in [[120., 71.], [60., 10.], [60., 40.]] {
                for basis in [width, 59., 5.] {
                    for room in [320., 20.] {
                        let mut s = sized(px(width), px(height));
                        s.aspect_ratio = own.map(|r| AspectRatio::new(r, 1.));
                        s.flex_basis = px(basis);
                        s.leaf_sizing = LeafSizing::Replaced {
                            ratio_from_host: own.is_none(),
                        };
                        let mut row = flex(FlexDirection::Row);
                        row.size[0] = px(room);
                        let tree = block(vec![node(row, vec![Node(s, source, vec![])])]);
                        let least = width.min(height * ratio);
                        let expected = basis.min(room).max(least);
                        for lay in [Lay::Fresh, Lay::FreshInSteps] {
                            let boxes = turns(&ConstraintSpace::default(), &tree, &[], lay).0;
                            let used = boxes[0][2].2.width.to_f64();
                            assert!(
                                (used - f64::from(expected)).abs() < 0.02,
                                "{source} {own:?} {width} by {height}, {basis} in {room}: {used}"
                            );
                        }
                    }
                }
            }
        }
    }
}

/// The layout of a grid item at its content height stands in its row with an image of a given
/// size in it, as with an empty box, so an edit of a text goes no further than there.
#[test]
fn an_edit_stays_in_a_grid_item_with_an_image() {
    let charges = |beside: Vec<Node>| {
        let words = (0..12).map(|_| text(style(Display::Block), 2)).collect();
        let first = block(vec![text(style(Display::Block), 5)]);
        let mut inside = vec![first, node(style(Display::Block), words)];
        inside.extend(beside);
        let tree = block(vec![node(grid(Display::Grid, 1), vec![block(inside)])]);
        assert_fresh(tree, &[6, 12, 11, 10].map(|words| Edit::Text(4, words)))[0].clone()
    };
    let mut image = sized(px(24.), px(24.));
    let empty = charges(vec![node(image.clone(), vec![])]);
    image.leaf_sizing = LeafSizing::Replaced {
        ratio_from_host: true,
    };
    let image = Node(image, loaded(4, 4), vec![]);
    assert_eq!(charges(vec![image.clone()]), empty);
    // A percentage height gives the item another layout in its row. The height that the edit
    // to 12 words changes takes it to the grid, whose records hold the two after it back.
    let half = node(sized(LengthValue::Auto, LengthValue::Percent(0.5)), vec![]);
    let after = &charges(vec![image, half])[3..];
    assert!(after.iter().all(|&charge| charge < 10), "{after:?}");
}

/// The maximum width of an image is what it adds to its container. Its height, rounded, would
/// give back less, and the row would break its line. The numbers are Chromium's and Firefox's.
#[test]
fn an_image_of_a_percentage_width_adds_its_whole_maximum_to_a_wrapping_row() {
    let mut narrow = sized(LengthValue::Percent(0.5), LengthValue::Auto);
    (narrow.min_size[0], narrow.max_size[0]) = (px(0.), px(30.));
    narrow.flex_shrink = 0.;
    narrow.leaf_sizing = LeafSizing::Replaced {
        ratio_from_host: true,
    };
    let image = |source| Node(narrow.clone(), source, vec![]);
    let mut wrapping = flex(FlexDirection::Row);
    wrapping.flex_wrap = FlexWrap::Wrap;
    let beside = node(sized(px(40.), px(50.)), vec![]);
    let row = node(wrapping, vec![image(loaded(90, 2)), beside]);
    let root = node(flex(FlexDirection::Row), vec![row]);
    assert_fresh(
        root.clone(),
        &[Edit::Text(2, UNLOADED), Edit::Text(2, loaded(90, 2))],
    );
    let space = ConstraintSpace {
        available: [Available::Definite(units(320)), Available::MaxContent],
        percent_basis: [Some(units(320)), None],
        ..Default::default()
    };
    let (boxes, _) = turns(&space, &root, &[], Lay::Fresh);
    let widths: Vec<_> = boxes[0].iter().map(|b| (b.1.x, b.2.width)).collect();
    let expected = [(0, 320), (0, 70), (0, 30), (30, 40)];
    assert_eq!(widths, expected.map(|(x, w)| (units(x), units(w))));
}
