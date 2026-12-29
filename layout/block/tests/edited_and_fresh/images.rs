//! Images that load, or change, after a layout.
use super::wrapping_columns::Uneven;
use super::*;

/// The source of an image that has not loaded.
pub const UNLOADED: i32 = 1000;

/// The source of an image of tens of these sizes.
pub const fn loaded(width: i32, height: i32) -> i32 {
    UNLOADED + 100 * width + height
}

/// The source of an image whose natural size is no whole number of layout units, so that its
/// ratio is not that of its rounded size.
const fn uneven(width: i32, height: i32) -> i32 {
    UNEVEN + loaded(width, height)
}
const UNEVEN: i32 = 100_000;

/// The source of an image that is higher by a hundredth of a pixel, which its rounded size loses.
const fn higher(width: i32, height: i32) -> i32 {
    2 * UNEVEN + loaded(width, height)
}

/// The source of an image of so many tens of pixels, three of them to a layout pixel.
const fn dense(width: i32, height: i32) -> i32 {
    3 * UNEVEN + loaded(width, height)
}

/// The source of a drawing that has this ratio and no size.
pub const fn drawing(width: i32, height: i32) -> i32 {
    4 * UNEVEN + loaded(width, height)
}

/// The source of a video, which has this size where nothing gives another, and no ratio.
pub const fn video(width: i32, height: i32) -> i32 {
    5 * UNEVEN + loaded(width, height)
}

/// [`Words`], [`Uneven`], [`after_resizes::Offered`] or [`after_resizes::Plain`] ones, or an image from [`UNLOADED`] on.
pub fn source(n: i32) -> Option<Rc<dyn MeasureLeaf>> {
    if let Some(uneven) = Uneven::of(n) {
        return Some(Rc::new(uneven));
    }
    if n == natural_heights::TAKING {
        return Some(Rc::new(natural_heights::Taking));
    }
    if n >= heights_in_grids::SHORT {
        return Some(Rc::new(heights_in_grids::Short(
            n - heights_in_grids::SHORT,
        )));
    }
    if n >= after_resizes::PLAIN {
        return Some(Rc::new(after_resizes::Plain(n - after_resizes::PLAIN)));
    }
    if n >= after_resizes::OFFERED {
        let words = after_resizes::Offered::new(n - after_resizes::OFFERED);
        return Some(Rc::new(words));
    }
    if n < UNLOADED {
        return Some(Rc::new(Words(n)));
    }
    let (kind, n) = (n / UNEVEN, n % UNEVEN);
    let size = [(n - UNLOADED) / 100, n % 100].map(|v| 10 * v);
    let units = |v| LayoutUnit::from_raw(64 * v / if kind == 3 { 3 } else { 1 });
    let mut image = LeafMetrics::fixed(size.map(units));
    image.has_natural_size = kind < 4 && n != UNLOADED;
    let ratio = || match (kind, size.map(f64::from)) {
        (0 | 3 | 4, [w, h]) => w / h,
        (1, [w, h]) => w / h * (1. + 1e-7),
        (_, [w, h]) => w / (h + 0.01),
    };
    image.ratio = (kind < 5 && n != UNLOADED).then(ratio);
    if kind == 4 {
        image.size = [LayoutUnit::ZERO; 2];
        image.contributions = image.size.map(MinMaxSizes::fixed);
    }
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
    let mut around = vec![style(Display::Block), grid(Display::Grid, 2)];
    for direction in [FlexDirection::Row, FlexDirection::Column] {
        for align in [AlignItems::Stretch, AlignItems::Center] {
            let mut container = flex(direction);
            container.align_items = align;
            around.push(container);
        }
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

/// The column asks the row for its height and then for its layout, and the row asks the image other
/// questions in each. The records of the settled page hold both, so the page follows the image.
#[test]
fn an_image_loads_in_a_row_that_its_column_asks_twice() {
    let mut s = sized(LengthValue::Percent(0.5), LengthValue::Auto);
    let ratio_from_host = true;
    s.leaf_sizing = LeafSizing::Replaced { ratio_from_host };
    let row = node(flex(FlexDirection::Row), vec![Node(s, UNLOADED, vec![])]);
    assert_fresh(node(column(), vec![row]), &[Edit::Text(2, loaded(6, 3))]);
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

/// A row that shrinks an image holds it to the width that its ratio gives a definite height (CSS
/// Flexbox 1 §4.5). Stretching the row, or a column around a row of a maximum height, makes its
/// height definite and changes nothing else. The widths are Chromium's.
#[test]
fn a_stretched_row_shrinks_an_image_to_another_width() {
    for (natural, width, in_column, [content, stretched]) in [
        (loaded(1, 4), 100., false, [12.5, 16.]),
        (loaded(1, 4), 60., false, [10., 28.]),
        (loaded(2, 2), 100., false, [20., 40.]),
        (loaded(4, 2), 60., false, [40., 40.]),
        (loaded(1, 4), 60., true, [10., 7.5]),
        (loaded(4, 2), 100., true, [40., 20.]),
    ] {
        let mut picture = sized(px(40.), LengthValue::Auto);
        picture.leaf_sizing = LeafSizing::Replaced {
            ratio_from_host: true,
        };
        let picture = Node(picture, natural, vec![]);
        let mut row = flex(FlexDirection::Row);
        let mut around = column();
        let sized = if in_column { &mut around } else { &mut row };
        sized.size[0] = px(width);
        let words = text(style(Display::Block), 7);
        let item = if in_column {
            row.max_size[1] = px(10.);
            node(around, vec![node(row, vec![picture, words])])
        } else {
            node(row, vec![picture, words])
        };
        let [start, stretch] =
            [AlignItems::FlexStart, AlignItems::Stretch].map(|align_items| BoxStyle {
                align_items,
                ..flex(FlexDirection::Row)
            });
        let edits = [stretch, start.clone()].map(|s| Edit::Style(0, s));
        let root = node(start, vec![item]);
        assert_fresh(root.clone(), &edits);
        let space = ConstraintSpace::root(
            [Available::Definite(units(320)), Available::MaxContent],
            EnvRevision(0),
        );
        let widths: Vec<_> = (turns(&space, &root, &edits, Lay::Edited).0.iter())
            .map(|boxes| boxes[2 + usize::from(in_column)].2.width.raw() as f32 / 64.)
            .collect();
        assert_eq!(
            widths,
            [content, stretched, content],
            "{natural} {width} {in_column}"
        );
    }
}

/// The fast path leaves a row of such an image to the general solver after it has begun it.
#[test]
fn an_image_of_an_uneven_ratio_is_as_wide_after_an_edit_as_in_a_fresh_layout() {
    for align in [AlignSelf::Center, AlignSelf::Stretch] {
        let mut s = style(Display::Block);
        s.align_self = align;
        s.leaf_sizing = LeafSizing::Replaced {
            ratio_from_host: true,
        };
        let mut outer = flex(FlexDirection::Row);
        outer.size[1] = px(150.);
        let row = node(
            flex(FlexDirection::Row),
            vec![Node(s, loaded(6, 3), vec![])],
        );
        let edits =
            [uneven(4, 3), loaded(6, 3), higher(4, 3), uneven(5, 7)].map(|n| Edit::Text(3, n));
        assert_fresh(block(vec![node(outer, vec![row])]), &edits);
    }
}

/// The size of an image with a width or a height follows from the ratio of its pixels, also where
/// its natural size is no whole number of layout units. The fast path finds it with as much work as
/// for whole pixels. The numbers are Chromium's; Firefox has the same in its own layout units.
#[test]
fn an_image_of_three_pixels_to_a_point_follows_the_ratio_of_its_pixels() {
    let auto = LengthValue::Auto;
    let [half, all] = [0.5, 1.].map(LengthValue::Percent);
    let row = |align_items, flex_wrap| BoxStyle {
        align_items,
        flex_wrap,
        ..flex(FlexDirection::Row)
    };
    let mut start = grid(Display::Grid, 1);
    start.grid_container.justify_items = GridAlignment::Standard(AlignSelf::Start);
    let containers = [
        row(AlignItems::FlexStart, FlexWrap::Wrap),
        row(AlignItems::Stretch, FlexWrap::Nowrap),
        row(AlignItems::Center, FlexWrap::Nowrap),
        BoxStyle {
            align_items: AlignItems::FlexStart,
            ..column()
        },
        start,
        style(Display::Block),
    ];
    // The size of an image of 100 by 70 pixels and of one of 70 by 100, above a text of 200.
    let shapes = [
        ([px(20.), auto], auto, Some([[20., 14.], [20., 28.5625]])),
        ([auto, px(20.)], auto, Some([[28.5625, 20.], [14., 20.]])),
        ([half, auto], auto, Some([[100., 70.], [100., 142.84375]])),
        ([half, auto], all, Some([[100., 70.], [100., 142.84375]])),
        ([auto, auto], all, None),
        ([auto, auto], auto, None),
    ];
    for container in containers {
        for (size, most, expected) in shapes {
            let mut s = sized(size[0], size[1]);
            s.max_size[0] = most;
            s.leaf_sizing = LeafSizing::Replaced {
                ratio_from_host: true,
            };
            let mut fitted = column();
            [fitted.margin[1], fitted.margin[3]] = [auto; 2];
            let page = |width| BoxStyle {
                size: [px(width), auto],
                ..column()
            };
            let root = |source| {
                let line = node(container.clone(), vec![Node(s.clone(), source, vec![])]);
                let below = text(style(Display::Block), 5);
                node(page(300.), vec![node(fitted.clone(), vec![line, below])])
            };
            let edits = [
                Edit::Text(3, loaded(6, 3)),
                Edit::Text(3, dense(7, 10)),
                Edit::Style(0, page(97.)),
                Edit::Text(3, dense(10, 10)),
                Edit::Undone(vec![Edit::Text(3, loaded(3, 6))]),
                Edit::Text(4, 2),
                Edit::Text(3, dense(10, 7)),
                Edit::Text(3, UNLOADED),
                Edit::Text(3, dense(12, 5)),
            ];
            let what = (container.display, container.align_items, size, most);
            let fresh = std::panic::catch_unwind(|| assert_fresh(root(dense(10, 7)), &edits));
            assert!(fresh.is_ok(), "{what:?}");
            let Some(expected) = expected else {
                continue;
            };
            let space = ConstraintSpace {
                available: [Available::Definite(units(320)), Available::MaxContent],
                percent_basis: [Some(units(320)), None],
                new_formatting_context: true,
                ..Default::default()
            };
            for ([w, h], expected) in [[10, 7], [7, 10]].into_iter().zip(expected) {
                let lay = |source, how| turns(&space, &root(source), &[], how);
                for how in [Lay::Fresh, Lay::FreshInSteps] {
                    let size = lay(dense(w, h), how).0[0][3].2;
                    let size = [size.width, size.height].map(LayoutUnit::to_f64);
                    assert_eq!(size, expected, "{what:?}");
                }
                let work = |source| lay(source, Lay::Fresh).1;
                assert_eq!(work(dense(w, h)), work(loaded(w, h)), "{what:?}");
            }
        }
    }
}

/// Half of a height that the column takes from its content is no height: the image has its natural
/// size, or the width that a limit leaves. The numbers are Chromium's; the natural size of its host
/// can be a layout unit less. Firefox has the same in its own layout units.
#[test]
fn an_image_of_three_pixels_to_a_point_ignores_a_percentage_of_an_unknown_height() {
    let auto = LengthValue::Auto;
    let half = LengthValue::Percent(0.5);
    let start = BoxStyle {
        align_items: AlignItems::FlexStart,
        ..column()
    };
    // The width, its limit and the height of the column, and what they make of 100 by 70 and of
    // 70 by 100 pixels.
    for (width, most, room, natural, expected) in [
        (
            auto,
            auto,
            auto,
            1,
            [[33.3125, 23.328125], [23.3125, 33.3125]],
        ),
        (auto, px(20.), auto, 0, [[20., 14.], [19.984375, 28.5625]]),
        (half, auto, auto, 0, [[150., 105.], [150., 214.28125]]),
        (auto, auto, px(50.), 0, [[35.703125, 25.], [17.5, 25.]]),
    ] {
        for (source, expected) in [dense(10, 7), dense(7, 10)].into_iter().zip(expected) {
            let mut s = sized(width, half);
            s.max_size[0] = most;
            s.leaf_sizing = LeafSizing::Replaced {
                ratio_from_host: true,
            };
            let column = BoxStyle {
                size: [px(300.), room],
                ..start.clone()
            };
            let root = node(
                style(Display::Block),
                vec![node(column, vec![Node(s, source, vec![])])],
            );
            for how in [Lay::Fresh, Lay::FreshInSteps] {
                let space = ConstraintSpace {
                    available: [Available::Definite(units(320)), Available::MaxContent],
                    percent_basis: [Some(units(320)), None],
                    new_formatting_context: true,
                    ..Default::default()
                };
                let size = turns(&space, &root, &[], how).0[0][2].2;
                for (size, expected) in [size.width, size.height].into_iter().zip(expected) {
                    let past = size.raw() - (expected * 64.) as i32;
                    assert!(
                        (0..=natural).contains(&past),
                        "{most:?} {room:?} {size:?} {expected}"
                    );
                }
            }
        }
    }
}

/// The same where limits, percentages of a height that may not be known, padding, a ratio in the
/// style or the line around it decide a size of the image.
#[test]
fn an_image_of_three_pixels_to_a_point_follows_its_limits() {
    let auto = LengthValue::Auto;
    let [half, all] = [0.5, 1.].map(LengthValue::Percent);
    let row = |align_items| BoxStyle {
        align_items,
        ..flex(FlexDirection::Row)
    };
    let mut centred = column();
    centred.align_items = AlignItems::Center;
    let containers = [
        row(AlignItems::FlexStart),
        row(AlignItems::Stretch),
        centred,
        column(),
        grid(Display::Grid, 1),
        style(Display::Block),
    ];
    let sizes = [
        [px(20.), auto],
        [auto, px(20.)],
        [half, auto],
        [auto, half],
        [half, half],
        [auto, auto],
    ];
    // The least and the greatest width, and the same of the height.
    let limits = [
        [auto; 4],
        [px(25.), auto, auto, auto],
        [auto, px(17.), auto, auto],
        [auto, half, auto, auto],
        [auto, auto, px(23.), auto],
        [auto, auto, auto, px(11.)],
        [auto, all, auto, all],
    ];
    let plain = |_: &mut BoxStyle| {};
    let changes: [fn(&mut BoxStyle); 5] = [
        plain,
        |s| s.padding = [px(3.); 4],
        |s| (s.padding, s.box_sizing) = ([px(3.); 4], BoxSizing::BorderBox),
        |s| s.aspect_ratio = Some(AspectRatio::new(3., 1.)),
        |s| (s.flex_grow, s.flex_basis) = (1., px(10.)),
    ];
    for container in containers {
        for size in sizes {
            for limit in limits {
                for (which, change) in changes.iter().enumerate() {
                    let mut s = sized(size[0], size[1]);
                    (s.min_size, s.max_size) = ([limit[0], limit[2]], [limit[1], limit[3]]);
                    change(&mut s);
                    let ratio_from_host = s.aspect_ratio.is_none();
                    s.leaf_sizing = LeafSizing::Replaced { ratio_from_host };
                    let of_height = |height| BoxStyle {
                        size: [auto, height],
                        ..container.clone()
                    };
                    let inner = node(of_height(auto), vec![Node(s, dense(10, 7), vec![])]);
                    let mut fitted = style(Display::Block);
                    fitted.size[0] = LengthValue::Keyword(SizeKeyword::FitContent);
                    let words = text(style(Display::Block), 3);
                    let root = node(
                        row(AlignItems::FlexStart),
                        vec![node(fitted, vec![inner, words])],
                    );
                    let edits = [
                        Edit::Text(3, dense(7, 10)),
                        Edit::Style(2, of_height(px(50.))),
                        Edit::Text(3, UNLOADED),
                        Edit::Text(3, dense(4, 1)),
                    ];
                    let fresh = std::panic::catch_unwind(|| assert_fresh(root, &edits));
                    let what = (container.display, container.align_items, size, limit);
                    assert!(fresh.is_ok(), "{what:?} {which}");
                }
            }
        }
    }
}

/// Chromium takes a width back from the rounded height, which can be a unit less.
#[test]
fn an_image_of_an_uneven_ratio_is_as_wide_as_in_chromium_but_for_a_unit() {
    let row = |align| BoxStyle {
        align_items: align,
        ..flex(FlexDirection::Row)
    };
    let mut fitted = style(Display::Block);
    fitted.size[0] = LengthValue::Keyword(SizeKeyword::FitContent);
    let mut column = flex(FlexDirection::Column);
    column.align_items = AlignItems::Center;
    let mut start = grid(Display::Grid, 1);
    start.grid_container.justify_items = GridAlignment::Standard(AlignSelf::Start);
    let block = style(Display::Block);
    for container in [
        block.clone(),
        fitted,
        row(AlignItems::Stretch),
        row(AlignItems::Center),
        column,
        start,
    ] {
        for (source, limit, widths) in [
            (uneven(4, 3), LengthValue::Auto, 40 * 64..=40 * 64),
            (higher(4, 3), LengthValue::Auto, 40 * 64 - 1..=40 * 64),
            (uneven(4, 3), px(30.), 30 * 64 - 2..=30 * 64),
        ] {
            let mut s = block.clone();
            s.max_size[0] = limit;
            s.leaf_sizing = LeafSizing::Replaced {
                ratio_from_host: true,
            };
            let image = Node(s, source, vec![]);
            let root = node(block.clone(), vec![node(container.clone(), vec![image])]);
            let space = ConstraintSpace {
                available: [Available::Definite(units(320)), Available::MaxContent],
                percent_basis: [Some(units(320)), None],
                new_formatting_context: true,
                ..Default::default()
            };
            for how in [Lay::Fresh, Lay::FreshInSteps] {
                let (boxes, _) = turns(&space, &root, &[], how);
                let width = boxes[0].last().unwrap().2.width.raw();
                assert!(
                    widths.contains(&width),
                    "{source} {limit:?} {:?} {:?}: {width}",
                    container.flex_direction,
                    container.align_items
                );
            }
        }
    }
}

/// An image that has not loaded takes its width from the 30px of the row it is in, and its height from
/// its ratio, as in Firefox. While the column around the row is measured the row has no width of its
/// own, and the image has none either: the column is laid out again once its width is given.
#[test]
fn an_image_in_a_row_that_is_shown_follows_the_width_of_the_row() {
    let image = BoxStyle {
        aspect_ratio: Some(AspectRatio::new(2., 1.)),
        leaf_sizing: LeafSizing::Replaced {
            ratio_from_host: false,
        },
        ..style(Display::Block)
    };
    let around = |display| BoxStyle {
        align_items: AlignItems::FlexStart,
        size: [LengthValue::Auto, px(80.)],
        ..style(display)
    };
    let fitted = BoxStyle {
        align_items: AlignItems::FlexEnd,
        ..column()
    };
    let tree = |display| {
        let shown = node(around(display), vec![Node(image.clone(), UNLOADED, vec![])]);
        let below = node(sized(px(30.), px(70.)), vec![]);
        let inner = node(column(), vec![shown, below]);
        node(
            fitted.clone(),
            vec![node(flex(FlexDirection::Row), vec![inner])],
        )
    };
    for before in [Display::None, Display::Block] {
        let edits = [Display::Flex, before, Display::Flex].map(|d| Edit::Style(3, around(d)));
        assert_fresh(tree(before), &edits);
        let space = ConstraintSpace::root(
            [Available::Definite(units(320)), Available::MaxContent],
            EnvRevision(0),
        );
        let boxes = turns(&space, &tree(before), &edits, Lay::Edited).0;
        for turn in [1, 3] {
            assert_eq!(
                boxes[turn][4].2,
                LayoutSize {
                    width: units(30),
                    height: units(15)
                }
            );
        }
    }
}

/// Before it loads, an image with a ratio of its own and a percentage width gives way to the text
/// beside it, as its automatic minimum is zero. The boxes are Chromium's and Firefox's.
#[test]
fn an_image_that_has_not_loaded_shrinks_where_its_width_is_a_percentage() {
    let auto = LengthValue::Auto;
    let row = |width| BoxStyle {
        align_self: AlignSelf::FlexStart,
        flex_shrink: 0.,
        size: [width, auto],
        ..flex(FlexDirection::Row)
    };
    let column = BoxStyle {
        flex_direction: FlexDirection::Column,
        ..row(px(60.))
    };
    for (width, around, expected) in [
        (1., row(auto), [0, 16]),
        (0.5, row(auto), [0, 16]),
        (1., row(px(60.)), [20, 40]),
        (0.5, row(px(60.)), [20, 40]),
        (1., row(px(600.)), [560, 1120]),
        (0.5, row(px(600.)), [300, 600]),
        (1., column.clone(), [60, 120]),
        (0.5, column, [30, 60]),
    ] {
        let mut image = BoxStyle {
            aspect_ratio: Some(AspectRatio::new(1., 2.)),
            leaf_sizing: LeafSizing::Replaced {
                ratio_from_host: false,
            },
            ..sized(LengthValue::Percent(width), auto)
        };
        let text = node(sized(px(40.), px(16.)), vec![]);
        let text = node(style(Display::Block), vec![text]);
        let outer = BoxStyle {
            size: [px(120.), px(150.)],
            ..flex(FlexDirection::Row)
        };
        for least in [auto, LengthValue::Keyword(SizeKeyword::MinContent)] {
            image.min_size[1] = least;
            let leaf = Node(image.clone(), UNLOADED, vec![]);
            let tree = node(
                outer.clone(),
                vec![node(around.clone(), vec![leaf, text.clone()])],
            );
            let edits = [Edit::Text(2, loaded(12, 6)), Edit::Text(2, UNLOADED)];
            assert_fresh(tree.clone(), &edits);
            let after = turns(&ConstraintSpace::default(), &tree, &edits, Lay::Edited).0;
            for turn in [0, 2] {
                let size = after[turn][2].2;
                assert_eq!([size.width, size.height], expected.map(units));
            }
        }
    }
}

/// A resized column hands the inner column over at its content height, which is then definite.
/// A stretched image takes its automatic minimum from that height, so the row is laid out again.
#[test]
fn a_resize_gives_an_image_the_minimum_of_a_height_that_becomes_definite() {
    let image = |size, source| {
        let mut s = style(Display::Block);
        s.size = size;
        s.leaf_sizing = LeafSizing::Replaced {
            ratio_from_host: true,
        };
        Node(s, source, vec![])
    };
    let page = |width| BoxStyle {
        size: [px(width), px(400.)],
        ..flex(FlexDirection::Column)
    };
    let half = image([LengthValue::Percent(0.5), px(75.)], UNLOADED);
    let wide = image([px(130.), LengthValue::Auto], loaded(6, 3));
    let row = node(flex(FlexDirection::Row), vec![half, wide]);
    let mut inner = flex(FlexDirection::Column);
    inner.align_items = AlignItems::FlexStart;
    let root = node(page(220.), vec![node(inner, vec![row])]);
    let edits = [500., 300.].map(|width| Edit::Style(0, page(width)));
    assert_fresh(root, &edits);
}

/// A flex basis bounds the width that an image gives a row around it, also with a keyword as a
/// limit of its height (CSS Flexbox 1 §9.9.3). The widths are those of Chromium.
#[test]
fn a_flex_basis_bounds_the_width_of_an_image_with_a_height_limit() {
    let hidden = |s: &mut BoxStyle| s.overflow = [Overflow::Hidden; 2];
    let rigid = |s: &mut BoxStyle| s.flex_shrink = 0.;
    let limits = [
        SizeKeyword::MinContent,
        SizeKeyword::MaxContent,
        SizeKeyword::FitContent,
        SizeKeyword::Stretch,
    ];
    for keyword in limits.map(LengthValue::Keyword) {
        for limit in [[keyword, px(1000.)], [LengthValue::Auto, keyword]] {
            for (basis, width, change) in [
                (47., px(81.), &hidden as &dyn Fn(&mut BoxStyle)),
                (100., LengthValue::Auto, &rigid),
            ] {
                let mut s = sized(width, LengthValue::Auto);
                (s.min_size[1], s.max_size[1]) = (limit[0], limit[1]);
                s.flex_basis = px(basis);
                s.leaf_sizing = LeafSizing::Replaced {
                    ratio_from_host: true,
                };
                change(&mut s);
                let mut row = flex(FlexDirection::Row);
                row.position = Position::Absolute;
                let row = node(row, vec![Node(s, loaded(8, 4), vec![])]);
                let below = text(style(Display::Block), 1);
                let tree = node(style(Display::Block), vec![row, below]);
                assert_fresh(tree.clone(), &[Edit::Text(3, 2)]);
                for how in [Lay::Fresh, Lay::FreshInSteps] {
                    let boxes = turns(&ConstraintSpace::default(), &tree, &[], how).0;
                    // The absolute row comes after the text.
                    let widths = [2, 3].map(|i| boxes[0][i].2.width);
                    assert_eq!(widths, [units(basis as i32); 2], "{limit:?}");
                }
            }
        }
    }
}

/// An image with a width in percent, or one to fill the row, gives the row around it its natural
/// width, and another where the row stretches it. A box that gives the row a height then asks for
/// that width again.
#[test]
fn an_image_aligned_otherwise_gives_a_row_another_width() {
    let image = |width, align| {
        let mut s = sized(width, LengthValue::Auto);
        s.max_size[0] = LengthValue::Percent(0.5);
        s.align_self = align;
        s.leaf_sizing = LeafSizing::Replaced {
            ratio_from_host: true,
        };
        s
    };
    let mut column = flex(FlexDirection::Column);
    column.align_items = AlignItems::Center;
    let mut start = grid(Display::Grid, 0);
    start.align_items = AlignItems::Center;
    let stretch = LengthValue::Keyword(SizeKeyword::Stretch);
    for around in [column, flex(FlexDirection::Row), start] {
        for width in [LengthValue::Percent(0.5), stretch] {
            let leaf = Node(image(width, AlignSelf::Auto), loaded(16, 8), vec![]);
            let row = node(flex(FlexDirection::Row), vec![leaf]);
            let row = node(
                flex(FlexDirection::Row),
                vec![node(around.clone(), vec![row])],
            );
            let [start, auto] =
                [AlignSelf::FlexStart, AlignSelf::Auto].map(|a| Edit::Style(4, image(width, a)));
            let edits = [
                start,
                auto,
                Edit::Text(4, loaded(4, 3)),
                Edit::Text(4, loaded(30, 15)),
            ];
            assert_fresh(node(style(Display::Block), vec![row]), &edits);
        }
    }
}

/// An image with both sizes given loads without a layout of the boxes around it, however many
/// there are. A row that shrinks it is the exception: loaded, an image does not shrink below the
/// width that its ratio gives its height (CSS Flexbox 1 §4.5), so the row is laid out again. The
/// widths there are Chromium's.
#[test]
fn an_image_with_both_sizes_loads_without_a_layout_around_it() {
    let charges = |around: &BoxStyle, count| {
        let mut image = sized(px(40.), px(40.));
        image.flex_shrink = 0.;
        image.leaf_sizing = LeafSizing::Replaced {
            ratio_from_host: true,
        };
        let mut inside = vec![Node(image, UNLOADED, vec![])];
        inside.extend((0..count).map(|_| text(style(Display::Block), 3)));
        let tree = block(vec![node(around.clone(), inside)]);
        let loads = [loaded(5, 4), loaded(2, 9), UNLOADED].map(|n| Edit::Text(2, n));
        assert_fresh(tree, &loads)[0][1..].to_vec()
    };
    let row = flex(FlexDirection::Row);
    for around in [
        style(Display::Block),
        grid(Display::Grid, 2),
        flex(FlexDirection::Column),
        row.clone(),
    ] {
        for align_items in [AlignItems::Stretch, AlignItems::Center] {
            let around = BoxStyle {
                align_items,
                ..around.clone()
            };
            let few = charges(&around, 2);
            assert!(few.iter().all(|&charge| charge < 10), "{few:?}");
            assert_eq!(few, charges(&around, 20));
        }
    }

    let mut image = sized(px(40.), px(40.));
    image.leaf_sizing = LeafSizing::Replaced {
        ratio_from_host: true,
    };
    let beside = node(
        style(Display::Block),
        vec![node(sized(px(600.), px(9.)), vec![])],
    );
    let row = BoxStyle {
        size: [px(200.), LengthValue::Auto],
        ..row
    };
    let tree = block(vec![node(row, vec![Node(image, UNLOADED, vec![]), beside])]);
    let loads = [loaded(5, 4), loaded(3, 4)].map(|n| Edit::Text(2, n));
    assert_fresh(tree.clone(), &loads);
    let after = turns(&ConstraintSpace::default(), &tree, &loads, Lay::Edited).0;
    let widths = [0, 1, 2].map(|turn| after[turn][2].2.width.to_f64());
    assert_eq!(widths, [0., 40., 30.]);
}

/// An edit can let the height that a box is given set its content width: it stretches an image, by
/// the image's own style or by its row's, wraps a column, or gives a box a ratio. The box stays as
/// large as it is, and hides what happens in it, so that only its content width can tell.
#[test]
fn an_edit_that_lets_the_height_of_a_box_give_its_width_reaches_the_boxes_around_it() {
    let start = |mut s: BoxStyle| {
        s.align_items = AlignItems::FlexStart;
        s
    };
    let image = |align_self| BoxStyle {
        leaf_sizing: LeafSizing::Replaced {
            ratio_from_host: true,
        },
        align_self,
        ..style(Display::Block)
    };
    let shown = |align_self, source| Node(image(align_self), source, vec![]);
    let tall = || vec![shown(AlignSelf::Auto, loaded(6, 9))];
    let two = [loaded(6, 4), loaded(5, 7)].map(|source| shown(AlignSelf::Auto, source));
    let mut wrapped = start(column());
    wrapped.flex_wrap = FlexWrap::Wrap;
    let mut shaped = style(Display::Block);
    shaped.aspect_ratio = Some(AspectRatio::new(2., 1.));
    let row = || flex(FlexDirection::Row);
    let cases = [
        (
            shown(AlignSelf::FlexStart, loaded(6, 9)),
            image(AlignSelf::Auto),
        ),
        (node(start(row()), tall()), row()),
        (node(start(column()), tall()), row()),
        (node(start(column()), two.into()), wrapped),
        (
            node(style(Display::Block), vec![text(style(Display::Block), 1)]),
            shaped,
        ),
    ];
    let hides = BoxStyle {
        overflow: [Overflow::Hidden; 2],
        ..row()
    };
    let widest = BoxStyle {
        size: [
            LengthValue::Keyword(SizeKeyword::MaxContent),
            LengthValue::Auto,
        ],
        ..row()
    };
    let high = BoxStyle {
        size: [LengthValue::Auto, px(40.)],
        ..row()
    };
    for (inner, after) in cases {
        let items = vec![shown(AlignSelf::FlexStart, loaded(1, 1)), inner];
        let widest = node(widest.clone(), vec![node(hides.clone(), items)]);
        let high = node(high.clone(), vec![widest]);
        assert_fresh(
            node(style(Display::Block), vec![high]),
            &[Edit::Style(5, after)],
        );
    }
}

/// While the content width of a row is found, an image of `width: stretch` has none of its own: it
/// follows the height of the row, as one of automatic width does. The width is Chromium's.
#[test]
fn a_stretched_image_follows_the_height_of_a_box_that_becomes_a_row() {
    let image = BoxStyle {
        leaf_sizing: LeafSizing::Replaced {
            ratio_from_host: true,
        },
        size: [
            LengthValue::Keyword(SizeKeyword::Stretch),
            LengthValue::Auto,
        ],
        max_size: [LengthValue::Percent(0.5), LengthValue::Auto],
        flex_shrink: 0.,
        ..style(Display::Block)
    };
    let row = flex(FlexDirection::Row);
    let high = BoxStyle {
        size: [LengthValue::Auto, px(15.)],
        ..column()
    };
    let grid = node(
        grid(Display::Grid, 0),
        vec![Node(image, loaded(4, 3), vec![])],
    );
    let tree = block(vec![node(high, vec![node(row.clone(), vec![grid])])]);
    let edits = [Edit::Style(3, row)];
    assert_fresh(tree.clone(), &edits);
    let after = turns(&ConstraintSpace::default(), &tree, &edits, Lay::Edited).0;
    assert_eq!(after[1][3].2.width.to_f64(), 20.);
}

/// The general solver answers for the width of the inner row once the image is stretched, where
/// the fast path answered before. The row's own width at the height it is given next is another.
/// At 20px it is Chromium's.
#[test]
fn a_row_with_an_image_that_was_stretched_follows_its_next_height() {
    let image = |align_self| BoxStyle {
        leaf_sizing: LeafSizing::Replaced {
            ratio_from_host: true,
        },
        max_size: [LengthValue::Percent(1.), LengthValue::Auto],
        align_self,
        ..style(Display::Block)
    };
    let low = BoxStyle {
        size: [LengthValue::Auto, px(15.)],
        ..column()
    };
    let rigid = BoxStyle {
        flex_shrink: 0.,
        ..flex(FlexDirection::Row)
    };
    let start = BoxStyle {
        align_items: AlignItems::FlexStart,
        ..flex(FlexDirection::Row)
    };
    let square = Node(image(AlignSelf::FlexStart), loaded(6, 6), vec![]);
    let inner = node(flex(FlexDirection::Row), vec![square]);
    let tree = block(vec![node(low, vec![node(rigid.clone(), vec![inner])])]);
    let heights: [fn(&mut BoxStyle); 3] = [
        |s| s.max_size[1] = px(20.),
        |s| s.size[1] = px(20.),
        |s| s.min_size[1] = px(80.),
    ];
    for (n, limit) in heights.into_iter().enumerate() {
        let mut limited = rigid.clone();
        limit(&mut limited);
        let edits = [
            Edit::Style(3, start.clone()),
            Edit::Style(4, image(AlignSelf::Stretch)),
            Edit::Style(2, limited),
        ];
        assert_fresh(tree.clone(), &edits);
        let after = turns(&ConstraintSpace::default(), &tree, &edits, Lay::Edited).0;
        assert!(n == 2 || after[3][3].2.width == units(20));
    }
}

/// An image whose width is given is laid out from its style and the box around it, before it loads
/// and after, and where another one takes its place. A resize between those edits changes the box.
#[test]
fn an_image_of_given_width_follows_its_source_and_the_box_around_it() {
    let auto = LengthValue::Auto;
    let [half, most] = [0.5, 0.8].map(LengthValue::Percent);
    let limits: [fn(&mut BoxStyle, LengthValue); 5] = [
        |_, _| {},
        |s, most| s.max_size[0] = most,
        |s, most| s.min_size[0] = most,
        |s, _| s.max_size[1] = px(25.),
        |s, _| s.min_size[1] = px(45.),
    ];
    let absolute: fn(&mut BoxStyle) = |s| (s.position, s.inset[0]) = (Position::Absolute, px(4.));
    // A column as wide as its content, in the middle of the grid.
    let cells = BoxStyle {
        justify_content: JustifyContent::Center,
        ..style(Display::Grid)
    };
    for around in [style(Display::Block), flex(FlexDirection::Column), cells] {
        // As wide as its column, or as its content.
        for align_self in [AlignSelf::Stretch, AlignSelf::FlexStart] {
            for size in [
                [px(90.), auto],
                [half, auto],
                [px(90.), px(30.)],
                [half, half],
            ] {
                for limit in limits {
                    for place in [|_: &mut BoxStyle| {}, absolute] {
                        let mut image = sized(size[0], size[1]);
                        image.leaf_sizing = LeafSizing::Replaced {
                            ratio_from_host: true,
                        };
                        limit(&mut image, most);
                        place(&mut image);
                        let around = BoxStyle {
                            position: Position::Relative,
                            align_self,
                            ..around.clone()
                        };
                        let beside = text(style(Display::Block), 7);
                        let inside = vec![Node(image.clone(), UNLOADED, vec![]), beside];
                        let page = |width| BoxStyle {
                            size: [px(width), auto],
                            ..column()
                        };
                        let root = node(page(200.), vec![node(around, inside)]);
                        let edits = [
                            Edit::Text(2, loaded(6, 3)),
                            Edit::Style(0, page(70.)),
                            Edit::Text(2, loaded(3, 6)),
                            Edit::Style(0, page(140.)),
                            Edit::Text(3, 2),
                            Edit::Text(2, UNLOADED),
                            Edit::Style(0, page(200.)),
                            Edit::Text(2, uneven(3, 5)),
                        ];
                        let result = std::panic::catch_unwind(|| assert_fresh(root, &edits));
                        assert!(result.is_ok(), "{align_self:?} {image:?}");
                    }
                }
            }
        }
    }
}

/// The set height of the column around an image gives the image another width through its ratio,
/// and the column that width. The numbers are Chromium's and Firefox's.
#[test]
fn a_column_around_an_image_of_two_percentages_follows_a_resize() {
    let image = BoxStyle {
        leaf_sizing: LeafSizing::Replaced {
            ratio_from_host: true,
        },
        ..sized(LengthValue::Percent(0.5), LengthValue::Percent(1.))
    };
    let around = BoxStyle {
        align_items: AlignItems::FlexEnd,
        ..column()
    };
    let root = |width| BoxStyle {
        size: [px(width), px(400.)],
        ..column()
    };
    for (source, expected) in [(loaded(15, 10), [75., 37.5]), (loaded(30, 10), [150., 75.])] {
        for before in [100., 200., 800.] {
            let inner = node(column(), vec![Node(image.clone(), source, vec![])]);
            let tree = node(root(before), vec![node(around.clone(), vec![inner])]);
            let edits = [Edit::Style(0, root(300.))];
            assert_fresh(tree.clone(), &edits);
            let after = turns(&ConstraintSpace::default(), &tree, &edits, Lay::Edited).0;
            let widths = [2, 3].map(|n| after[1][n].2.width.to_f64());
            assert_eq!(widths, expected, "{source} from {before}");
        }
    }
}

/// A row keeps its height when its column gets one, and an image that it stretches then takes its
/// width from that height, also in a line that is too short. The numbers are Chromium's and
/// Firefox's.
#[test]
fn an_image_in_a_row_takes_its_width_from_the_height_that_its_column_sets() {
    let image = BoxStyle {
        leaf_sizing: LeafSizing::Replaced {
            ratio_from_host: true,
        },
        ..style(Display::Block)
    };
    let root = |height| BoxStyle {
        size: [px(300.), height],
        ..column()
    };
    let auto = LengthValue::Auto;
    for (grow, beside) in [(0., 0.), (0., 100.), (1., 0.), (1., 100.)] {
        for room in [auto, px(40.)] {
            let row = BoxStyle {
                size: [room, auto],
                flex_grow: grow,
                ..flex(FlexDirection::Row)
            };
            for source in [UNLOADED, loaded(6, 3)] {
                let kids = vec![
                    Node(image.clone(), source, vec![]),
                    node(sized(px(20.), px(beside)), vec![]),
                ];
                let tree = node(root(auto), vec![node(row.clone(), kids)]);
                let edits = [
                    Edit::Text(2, loaded(6, 3)),
                    Edit::Style(0, root(px(200.))),
                    Edit::Text(2, UNLOADED),
                    Edit::Text(2, loaded(6, 3)),
                    Edit::Style(0, root(auto)),
                ];
                assert_fresh(tree.clone(), &edits);
                let after = turns(&ConstraintSpace::default(), &tree, &edits, Lay::Edited).0;
                let high = if grow == 1. {
                    200.
                } else {
                    f64::from(beside).max(30.)
                };
                for (turn, width) in [(1, 60.), (2, 2. * high), (4, 2. * high), (5, 60.)] {
                    let used = after[turn][2].2.width.to_f64();
                    assert_eq!(used, width, "{grow} {beside} {room:?} {source} {turn}");
                }
            }
        }
    }
}

/// A row from a flex basis of zero has a definite height, which the image in it follows once the
/// text beside it is too long for the line, and no longer once it is short again.
#[test]
fn an_image_in_a_row_from_a_basis_of_zero_follows_an_edit_beside_it() {
    let auto = LengthValue::Auto;
    let row = |basis| BoxStyle {
        flex_basis: basis,
        ..flex(FlexDirection::Row)
    };
    let mut image = sized(px(44.), auto);
    image.leaf_sizing = LeafSizing::Replaced {
        ratio_from_host: true,
    };
    let page = |words, source| {
        let content = block(vec![text(style(Display::Block), words)]);
        let items = vec![content, Node(image.clone(), source, vec![])];
        block(vec![node(column(), vec![node(row(px(0.)), items)])])
    };
    let edits = [
        Edit::Text(4, 9),
        Edit::Text(4, 5),
        Edit::Text(5, loaded(3, 3)),
        Edit::Style(2, row(auto)),
        Edit::Text(4, 9),
        Edit::Style(2, row(px(0.))),
        Edit::Text(5, UNLOADED),
        Edit::Text(5, loaded(4, 2)),
        Edit::Text(4, 1),
    ];
    for words in [1, 5, 9] {
        for source in [UNLOADED, loaded(4, 2)] {
            assert_fresh(page(words, source), &edits);
            assert_kept(&page(words, source), &edits);
        }
    }
}

/// A height that a row gets later can change the width of an image that it stretches: one that
/// follows the image's height, or a least width that does where the line is too short. The block
/// around the row gives it no height. Both solvers know the same of each.
#[test]
fn a_row_does_not_prove_its_height_where_an_image_takes_its_width_from_it() {
    let (auto, full) = (LengthValue::Auto, LengthValue::Percent(1.));
    let cases = [
        (auto, auto, auto, false),
        (auto, px(10.), auto, false),
        (full, auto, auto, true),
        (px(80.), auto, auto, true),
        (px(80.), auto, px(40.), false),
        (px(80.), px(10.), px(40.), true),
        (full, px(10.), px(40.), true),
    ];
    for source in [UNLOADED, loaded(6, 3)] {
        for (width, least, room, proved) in cases {
            let mut image = sized(width, auto);
            image.min_size[0] = least;
            image.leaf_sizing = LeafSizing::Replaced {
                ratio_from_host: true,
            };
            let mut row = flex(FlexDirection::Row);
            row.size[0] = room;
            let tree = block(vec![node(row, vec![Node(image, source, vec![])])]);
            let space = ConstraintSpace {
                available: [Available::Definite(units(320)), Available::MaxContent],
                percent_basis: [Some(units(320)), None],
                ..Default::default()
            };
            for lay in [Lay::Fresh, Lay::FreshInSteps] {
                PROOFS.take();
                turns(&space, &tree, &[], lay);
                let row = [HeightProof::Unproved, HeightProof::Measured][usize::from(proved)];
                let marks = PROOFS.take().remove(0);
                let what = format!("{source} {width:?} {least:?} {room:?}");
                assert_eq!(marks[..2], [HeightProof::Measured, row], "{what}");
            }
        }
    }
}

/// A grid stretches an image only where a style says `stretch`. The height of the row then gives the
/// image a width, so a definite height can change the columns.
#[test]
fn a_grid_that_stretches_an_image_has_no_natural_height() {
    const STRETCH: GridAlignment = GridAlignment::Standard(AlignSelf::Stretch);
    let cases: [(fn(&mut BoxStyle, &mut BoxStyle), bool); 6] = [
        (|_, _| {}, true),
        (|_, image| image.align_self = AlignSelf::Center, true),
        (|_, image| image.align_self = AlignSelf::Stretch, false),
        (|grid, _| grid.align_items = AlignItems::Stretch, false),
        (|_, image| image.grid_item.align_self = STRETCH, false),
        (|grid, _| grid.grid_container.align_items = STRETCH, false),
    ];
    for width in [LengthValue::Auto, LengthValue::Percent(1.)] {
        for (n, (change, natural)) in cases.into_iter().enumerate() {
            let mut image = sized(width, LengthValue::Auto);
            image.leaf_sizing = LeafSizing::Replaced {
                ratio_from_host: true,
            };
            let mut s = style(Display::Grid);
            change(&mut s, &mut image);
            let mut tree = SimpleTree::default();
            let grid = tree.insert(None, s.clone());
            let image = tree.insert(Some(grid), image);
            tree.set_measured_leaf(image, tree.epoch(image), source(loaded(6, 3)))
                .unwrap();
            let arena = FragmentArena::default();
            let is_natural = natural_height_item(&tree, &arena, grid, &s);
            assert_eq!(is_natural, natural, "case {n}, {width:?}");
        }
    }
}

/// A column of texts, with `beside` among them, on a page that gives the column its width.
fn article(beside: Node, texts: usize) -> Node {
    let mut inside = vec![text(style(Display::Block), 9), beside];
    inside.extend((0..texts).map(|_| text(style(Display::Block), 9)));
    let mut list = column();
    list.max_size[0] = px(200.);
    list.margin = [px(0.), LengthValue::Auto, px(0.), LengthValue::Auto];
    node(column(), vec![node(column(), vec![node(list, inside)])])
}

/// An image at its own height in a row that wraps.
fn wrapped_image() -> Node {
    let mut image = style(Display::Block);
    image.max_size[0] = LengthValue::Percent(1.);
    image.leaf_sizing = LeafSizing::Replaced {
        ratio_from_host: true,
    };
    let mut wraps = flex(FlexDirection::Row);
    (wraps.flex_wrap, wraps.align_items) = (FlexWrap::Wrap, AlignItems::FlexStart);
    node(wraps, vec![Node(image, loaded(6, 3), vec![])])
}

/// The first edits beside the image leave the column to the general solver, whose record holds the
/// content widths of each text. The column read them for its own width, which the later edits leave
/// as it was, so they cost no more than on a page that the fast path records.
#[test]
fn an_edit_that_keeps_its_height_costs_beside_an_image_what_it_does_beside_a_text() {
    let words = block(vec![text(style(Display::Block), 9)]);
    let [image, words] = [wrapped_image(), words].map(|beside| {
        let edits = [14, 8, 7, 8, 7, 8].map(|n| Edit::Text(3, n));
        assert_fresh(article(beside, 40), &edits)[0][4..].to_vec()
    });
    assert!(
        image
            .iter()
            .zip(&words)
            .all(|(image, words)| image <= words),
        "{image:?} {words:?}"
    );
}

/// Each of these columns, or its text, has the widths of the text give a box or a place, so an
/// edit that leaves the column its own widths can still move something.
#[test]
fn an_edit_of_a_text_beside_an_image_shows_where_more_than_the_columns_width_reads_it() {
    let [unbroken, broken] = wrapping_columns::UNBROKEN;
    let lists: [fn(&mut BoxStyle); 7] = [
        |_| {},
        |s| s.align_items = AlignItems::Center,
        |s| (s.flex_wrap, s.size[1]) = (FlexWrap::Wrap, px(90.)),
        |s| s.flex_direction = FlexDirection::Row,
        |s| (s.position, s.max_size[0]) = (Position::Absolute, LengthValue::Auto),
        |s| s.align_self = AlignSelf::FlexStart,
        |s| s.size[0] = LengthValue::Keyword(SizeKeyword::FitContent),
    ];
    let texts: [fn(&mut BoxStyle); 7] = [
        |_| {},
        |s| s.align_self = AlignSelf::FlexEnd,
        |s| s.margin[1] = LengthValue::Auto,
        |s| s.min_size[0] = LengthValue::Keyword(SizeKeyword::MaxContent),
        |s| s.max_size[0] = LengthValue::Keyword(SizeKeyword::MinContent),
        |s| s.position = Position::Absolute,
        |s| s.aspect_ratio = Some(AspectRatio::new(3., 1.)),
    ];
    for (which, change) in lists.iter().enumerate() {
        for (what, change_text) in texts.iter().enumerate() {
            for words in [2, 9] {
                for in_a_row in [false, true] {
                    let mut page = article(wrapped_image(), 1);
                    let list = &mut page.2[0].2[0];
                    change(&mut list.0);
                    change_text(&mut list.2[0].0);
                    list.2[0].1 = words;
                    list.2[2].1 = words + 1;
                    if in_a_row {
                        let row = flex(FlexDirection::Row);
                        let beside = block(vec![text(style(Display::Block), 2)]);
                        let inner = page.2.remove(0);
                        page.2 = vec![
                            node(row, vec![inner, beside]),
                            text(style(Display::Block), 7),
                        ];
                    }
                    let at = if in_a_row { 4 } else { 3 };
                    let edits = [14, 3, 2, 3, unbroken, broken, 1, 4, 2].map(|n| Edit::Text(at, n));
                    let result = std::panic::catch_unwind(|| assert_fresh(page, &edits));
                    assert!(result.is_ok(), "{which} {what} {words} {in_a_row}");
                }
            }
        }
    }
}

/// The ratio gives an image the height at its maximum width, and then the width at that height,
/// which can be a little less. Another image can come out as high and not as wide, or as wide and
/// not as high. So can one whose natural size is the same in whole units. The sizes are Chromium's.
#[test]
fn an_image_in_a_column_is_as_large_after_an_edit_as_in_a_fresh_layout() {
    let auto = LengthValue::Auto;
    // At 40 px, each with its width and height in layout units.
    let as_wide = [
        (loaded(45, 31), [2559, 1763]),
        (loaded(74, 51), [2559, 1764]),
    ];
    let as_high = [(loaded(120, 3), [2560, 64]), (loaded(119, 3), [2538, 64])];
    let natural = [
        (loaded(120, 4), [76800, 2560]),
        (higher(120, 4), [76780, 2560]),
    ];
    let limited = (px(40.), auto);
    let in_percent = (LengthValue::Percent(1.), px(40.));
    for (images, (limit, width)) in [
        (as_wide, limited),
        (as_wide, in_percent),
        (as_high, limited),
        (as_high, in_percent),
        (natural, (auto, auto)),
        (natural, (px(2000.), auto)),
    ] {
        for (from, to) in [(0, 1), (1, 0)].map(|(from, to)| (images[from], images[to])) {
            let mut image = sized(auto, auto);
            image.max_size[0] = limit;
            image.leaf_sizing = LeafSizing::Replaced {
                ratio_from_host: true,
            };
            let list = BoxStyle {
                align_items: AlignItems::Center,
                size: [width, auto],
                ..column()
            };
            let beside = text(style(Display::Block), 2);
            let items = vec![Node(image, from.0, vec![]), beside];
            let root = node(style(Display::Block), vec![node(list, items)]);
            let edits = [Edit::Text(2, to.0), Edit::Text(3, 4), Edit::Text(2, from.0)];
            assert_kept(&root, &edits[..1]);
            assert_kept(&root, &edits[1..2]);
            assert_fresh(root.clone(), &edits);
            for (edited, size) in [from.1, to.1, to.1, from.1].into_iter().enumerate() {
                for how in [Lay::Edited, Lay::Fresh] {
                    let (_, _, layouts, _) =
                        job_after(&in_width(320), &root, &edits[..edited], how);
                    let shown = layouts.last().unwrap()[2].2;
                    assert_eq!([shown.width.raw(), shown.height.raw()], size);
                }
            }
        }
    }
}

/// An image that makes its cell higher costs what a text does there, and one as high as the image
/// before costs the same beside any number of cells.
#[test]
fn an_image_of_given_width_in_a_cell_is_replaced_at_the_cost_of_a_text() {
    let charges = |inside: &Node, count, edits: [i32; 2]| {
        let centred = BoxStyle {
            justify_content: JustifyContent::Center,
            ..style(Display::Grid)
        };
        let cells = (0..count).map(|_| node(centred.clone(), vec![inside.clone()]));
        let tree = block(vec![node(grid(Display::Grid, 1), cells.collect())]);
        let edits = edits.map(|n| Edit::Text(3, n));
        assert_kept(&tree, &edits);
        assert_fresh(tree, &edits)[0][1..].to_vec()
    };
    let mut image = sized(LengthValue::Percent(1.), LengthValue::Auto);
    image.max_size[0] = px(30.);
    image.leaf_sizing = LeafSizing::Replaced {
        ratio_from_host: true,
    };
    let image = Node(image, loaded(6, 3), vec![]);
    let words = text(style(Display::Block), 3);
    for count in [4, 40] {
        let images = charges(&image, count, [loaded(8, 4), loaded(3, 6)]);
        let words = charges(&words, count, [4, 12]);
        let near = |(image, words): (&u32, &u32)| 10 * image <= 11 * words;
        assert!(
            images.iter().zip(&words).all(near),
            "{count}: {images:?} {words:?}"
        );
    }
}

/// An image in a grid without columns of its own. The width of one given its height follows from its
/// ratio, which is not that of its rounded size.
#[test]
fn a_stretched_image_as_high_as_its_row_follows_its_ratio() {
    for source in [uneven(4, 2), uneven(5, 3), higher(4, 2), higher(3, 4)] {
        let mut image = style(Display::Block);
        image.leaf_sizing = LeafSizing::Replaced {
            ratio_from_host: true,
        };
        image.grid_item.align_self = GridAlignment::Standard(AlignSelf::Stretch);
        let grid = node(
            style(Display::Grid),
            vec![Node(image.clone(), source, vec![])],
        );
        let page = |width| sized(px(width), LengthValue::Auto);
        let root = node(page(200.), vec![grid]);
        assert_fresh(
            root,
            &[Edit::Style(0, page(300.)), Edit::Style(0, page(250.))],
        );
    }
}
