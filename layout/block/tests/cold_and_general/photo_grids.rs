//! Grids of photos: equal columns, and items as wide as their column whose ratio gives them a height.
//! The boxes are Chromium's. It sizes the columns again from the widths that the ratios give the items
//! in their rows (CSS Grid 2 §12.1, step 3), also where a row does not stretch an item. Firefox does not.
use super::*;

fn tile(width: f32, height: f32) -> BoxStyle {
    let mut s = style(Display::Block);
    s.size[0] = LengthValue::Percent(1.);
    s.aspect_ratio = Some(AspectRatio::new(width, height));
    s
}

fn fitting_tile() -> BoxStyle {
    BoxStyle {
        size: [LengthValue::Auto; 2],
        ..tile(1., 1.)
    }
}

fn of_height(height: f32) -> BoxStyle {
    let mut s = style(Display::Block);
    s.size[1] = px(height);
    s
}

fn grid(columns: usize, gap: f32) -> BoxStyle {
    let mut s = style(Display::Grid);
    s.grid.columns = vec![GridTrackSize::Fr(1.); columns];
    s.gap = [px(gap); 2];
    s
}

fn empty(styles: impl IntoIterator<Item = BoxStyle>) -> Vec<Node> {
    styles.into_iter().map(|s| node(s, vec![])).collect()
}

/// Two photos beside a box that makes their row higher than they are.
fn beside(height: f32) -> Node {
    let items = [fitting_tile(), tile(1., 1.), of_height(height)];
    node(grid(3, 2.), empty(items))
}

fn flex(direction: FlexDirection) -> BoxStyle {
    let mut s = style(Display::Flex);
    s.flex_direction = direction;
    s
}

#[test]
fn a_higher_box_in_the_row_of_photos_widens_their_columns() {
    let wide = [
        [0., 0., 320., 150.],
        [0., 0., 150., 150.],
        [152., 0., 150., 150.],
        [304., 0., 16., 150.],
    ];
    let within = |s: BoxStyle| node(s, vec![beside(150.)]);
    for around in [style(Display::Block), flex(FlexDirection::Column)] {
        let boxes = [&[[0., 0., 320., 150.]], &wide[..]].concat();
        assert_boxes(within(around), &boxes);
    }
    // Only an automatic minimum follows the ratio.
    let mut items = [fitting_tile(), tile(1., 1.), of_height(150.)];
    items[0].min_size[0] = px(0.);
    let narrow = [
        [0., 0., 320., 150.],
        [0., 0., 83., 83.],
        [85., 0., 150., 150.],
        [237., 0., 83., 150.],
    ];
    assert_boxes(node(grid(3, 2.), empty(items)), &narrow);
}

#[test]
fn photos_keep_their_columns_equal_to_a_part_of_a_unit() {
    let of = |v: i32| v as f32 / 64.;
    let mut boxes = vec![[0., 0., 320., of(8115)]];
    boxes.extend((0..6).map(|i| [of(i % 5 * 4122), of(i / 5 * 4122), of(3994), of(3994)]));
    let photos = || node(grid(5, 2.), empty(vec![tile(1., 1.); 6]));
    assert_boxes(photos(), &boxes);
}

/// A grid of empty photos asks for no width, unless a flex container gives it a height.
#[test]
fn empty_photos_have_a_width_only_from_a_height() {
    let mut row = flex(FlexDirection::Row);
    let photos = |s| node(s, empty(vec![tile(1., 1.); 4]));
    let gaps = [
        [0., 0., 320., 2.],
        [0., 0., 2., 2.],
        [0., 0., 0., 0.],
        [2., 0., 0., 0.],
        [0., 2., 0., 0.],
        [2., 2., 0., 0.],
    ];
    assert_boxes(node(row.clone(), vec![photos(grid(2, 2.))]), &gaps);
    let square = [0., 0., 50., 50.];
    let one = |s| node(s, empty([fitting_tile()]));
    row.size[1] = px(50.);
    let boxes = [[0., 0., 320., 50.], square, square];
    assert_boxes(node(row, vec![one(grid(1, 0.))]), &boxes);
    let mut based = grid(1, 0.);
    (based.flex_basis, based.align_self) = (px(50.), AlignSelf::Start);
    let column = flex(FlexDirection::Column);
    assert_boxes(node(column, vec![one(based)]), &boxes);
}

/// A grid between the row and the photos passes the row's height on.
#[test]
fn a_height_reaches_photos_through_a_grid() {
    for photo in [fitting_tile(), tile(1., 1.)] {
        let mut row = flex(FlexDirection::Row);
        row.size[1] = px(50.);
        let photos = node(grid(1, 0.), empty([photo]));
        let square = [0., 0., 50., 50.];
        let boxes = [[0., 0., 320., 50.], square, square, square];
        let between = node(style(Display::Grid), vec![photos]);
        assert_boxes(node(row, vec![between]), &boxes);
    }
}

/// The ratios cost no layouts beyond those of boxes with a height, also in a column that stretches
/// the grid, and where the columns share a part of a unit.
#[test]
fn a_photo_is_laid_out_once() {
    let work = |around, item: BoxStyle| {
        let photos = node(grid(8, 2.), empty(vec![item; 64]));
        solve_and_charge(&node(around, vec![photos]), u32::MAX).1
    };
    for mut around in [style(Display::Block), flex(FlexDirection::Column)] {
        for width in [320., 320.1] {
            around.size[0] = px(width);
            let [photos, boxes] =
                [tile(1., 1.), of_height(38.)].map(|item| work(around.clone(), item));
            assert_eq!(photos, boxes);
        }
    }
}

/// The width of a photo follows from the height that its content has in the first columns, so an
/// edit in it sizes the columns again.
#[test]
fn an_edit_in_a_photo_that_widens_its_column_moves_the_column() {
    let page = |height| {
        let photo = node(tile(1., 1.), vec![node(of_height(height), vec![])]);
        node(grid(4, 0.), vec![photo])
    };
    for (height, next) in [(160., 144.), (144., 160.), (160., 20.), (20., 160.)] {
        assert_edit(page(height), &[0, 0], of_height(next));
    }
}

#[test]
fn edits_and_resizes_of_photo_grids_give_a_fresh_layout() {
    for around in [style(Display::Block), flex(FlexDirection::Column)] {
        let page = |height| node(around.clone(), vec![beside(height)]);
        for (height, next) in [(150., 30.), (30., 150.), (150., 200.)] {
            assert_edit(page(height), &[0, 2], of_height(next));
        }
        for height in [30., 150.] {
            for edited in [tile(4., 3.), fitting_tile(), of_height(20.)] {
                assert_edit(page(height), &[0, 1], edited);
            }
            for width in [200., 267., 319.] {
                let mut resized = around.clone();
                resized.size[0] = px(width);
                assert_edit(page(height), &[], resized);
            }
        }
    }
}

/// The last row of five is not full in six photos. A photo that clips or that its row does not
/// stretch takes no width from the row.
#[test]
fn resizes_share_the_part_of_a_unit_as_a_fresh_layout_does() {
    let clipped = BoxStyle {
        overflow: [Overflow::Hidden; 2],
        ..tile(1., 1.)
    };
    let aligned = BoxStyle {
        align_self: AlignSelf::Stretch,
        ..tile(1., 1.)
    };
    for last in [tile(1., 1.), clipped, aligned] {
        for count in [6, 10] {
            for width in [101., 267., 319., 358.] {
                let mut photos = vec![tile(1., 1.); count];
                photos[count - 1] = last.clone();
                let page = node(
                    style(Display::Block),
                    vec![node(grid(5, 2.), empty(photos))],
                );
                let mut resized = style(Display::Block);
                resized.size[0] = px(width);
                assert_edit(page, &[], resized);
            }
        }
    }
}

/// Where a grid has a greatest height, the row of a photo that clips can shrink to nothing.
#[test]
fn a_row_of_a_clipped_photo_shrinks_in_a_greatest_height() {
    let mut photo = tile(1., 1.);
    photo.overflow = [Overflow::Hidden; 2];
    let mut photos = grid(2, 0.);
    photos.grid.columns = vec![GridTrackSize::Length(px(40.)); 2];
    photos.max_size[1] = px(29.);
    let around = node(
        style(Display::Grid),
        vec![node(photos, empty(vec![photo; 4]))],
    );
    let mut row = flex(FlexDirection::Row);
    (row.size[0], row.size[1]) = (px(100.), px(120.));
    let mut resized = row.clone();
    resized.size[0] = px(90.);
    assert_edit(node(row, vec![around]), &[], resized);
}

/// A photo in the widest column holds it, and the other columns share the rest anew.
#[test]
fn a_photo_beside_other_boxes_holds_its_column() {
    let items = || empty([of_height(18.), tile(1., 1.), of_height(18.)]);
    let around = |width| {
        let mut around = style(Display::Block);
        around.size[0] = px(width);
        around
    };
    let [narrow, wide, next] = [166.65625, 166.671875, 333.328125];
    let boxes = [
        [0., 0., 500., wide],
        [0., 0., 500., wide],
        [0., 0., narrow, 18.],
        [narrow, 0., wide, wide],
        [next, 0., narrow, 18.],
    ];
    let page = |width| node(around(width), vec![node(grid(3, 0.), items())]);
    assert_boxes(page(500.), &boxes);
    assert_edit(page(400.), &[], around(500.));
}

/// A column with a block that auto margins make as wide as its content, a grid of these columns.
fn board(columns: usize, least: f32, tiles: Vec<Node>) -> Node {
    let mut grid = grid(columns, 0.);
    let track = GridTrackSize::MinMax(Box::new((
        GridTrackSize::Length(px(least)),
        GridTrackSize::Fr(1.),
    )));
    grid.grid.columns.fill(track);
    let mut fitting = style(Display::Block);
    (fitting.margin[1], fitting.margin[3]) = (LengthValue::Auto, LengthValue::Auto);
    let mut around = flex(FlexDirection::Column);
    around.size[0] = px(1000.);
    node(around, vec![node(fitting, vec![node(grid, tiles)])])
}

/// The boxes of a [`board`] of these columns, before those of its tiles.
fn around_tiles(width: f32, height: f32) -> Vec<[f32; 4]> {
    vec![
        [0., 0., 1000., height],
        [(1000. - width) / 2., 0., width, height],
        [0., 0., width, height],
    ]
}

/// Every column is as wide as the widest text, wherever `order` puts it. The boxes are also Firefox's.
#[test]
fn the_widest_text_in_a_square_sizes_equal_columns() {
    let ordered = |order| BoxStyle {
        order,
        ..tile(1., 1.)
    };
    for (least, side) in [(0., 200.), (250., 250.)] {
        for orders in [[0, 0, 0], [2, -1, 2], [1, 1, 0]] {
            let mut tiles = Vec::from(orders.map(|order| text(ordered(order))));
            tiles.push(node(ordered(3), vec![]));
            let mut boxes = around_tiles(3. * side, 2. * side);
            boxes
                .extend((0..4).map(|i| [(i % 3) as f32 * side, (i / 3) as f32 * side, side, side]));
            assert_boxes(board(3, least, tiles), &boxes);
        }
    }
}

/// A square over two columns needs half of its width in each. The boxes are Chromium's.
#[test]
fn a_square_over_two_columns_halves_its_width_between_them() {
    let mut over = tile(1., 1.);
    over.grid_item.placement[0][1] = GridLine::Span(2);
    let mut boxes = around_tiles(200., 200.);
    boxes.push([0., 0., 200., 200.]);
    assert_boxes(board(2, 0., vec![text(over)]), &boxes);
}

/// A text in one of two columns sets the size of a fraction, and so the other's width. The boxes are
/// Chromium's.
#[test]
fn a_text_in_a_square_sizes_a_column_of_half_its_fraction() {
    let mut page = board(2, 0., vec![text(tile(1., 1.))]);
    page.2[0].2[0].0.grid.columns[0] = GridTrackSize::MinMax(Box::new((
        GridTrackSize::Length(px(0.)),
        GridTrackSize::Fr(2.),
    )));
    let mut boxes = around_tiles(300., 200.);
    boxes.push([0., 0., 200., 200.]);
    assert_boxes(page, &boxes);
}

/// What does not leave the width to the texts alone, in Chromium's boxes: a height of the grid, of
/// its rows or between its insets, and a box beside the squares that is higher than they are.
#[test]
fn a_higher_row_widens_the_columns_of_squares_with_texts() {
    let squares = || vec![text(tile(1., 1.)), text(tile(1., 1.))];
    let [mut high, mut rows] = [(); 2].map(|()| board(2, 0., squares()));
    high.2[0].2[0].0.size[1] = px(260.);
    rows.2[0].2[0].0.grid.rows = vec![GridTrackSize::Length(px(260.))];
    let beside = vec![text(tile(1., 1.)), node(of_height(260.), vec![])];
    let mut between_insets = board(2, 0., squares()).2.remove(0).2.remove(0);
    between_insets.0.position = Position::Absolute;
    (between_insets.0.inset[0], between_insets.0.inset[2]) = (px(0.), px(0.));
    let holder = BoxStyle {
        size: [px(1000.), px(260.)],
        ..style(Display::Block)
    };
    let mut boxes = around_tiles(520., 260.);
    boxes.extend([[0., 0., 260., 260.], [260., 0., 260., 260.]]);
    for page in [high, rows, board(2, 0., beside)] {
        assert_boxes(page, &boxes);
    }
    boxes.remove(0);
    boxes[0] = [0., 0., 1000., 260.];
    assert_boxes(node(holder, vec![between_insets]), &boxes);
}
