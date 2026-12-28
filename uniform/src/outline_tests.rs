use super::*;

const PLAIN: Matrix = [1., 0., 0., 1., 0., 0.];
const ALL: [i32; 4] = [0, 0, 64, 64];

fn shape(segments: &[Seg]) -> Shape {
    Shape {
        geometry: Geometry::Path(segments.to_vec()),
        fill: exact_vector::record::Paint::None,
        fill_opacity: 1.,
        even_odd: false,
        stroke: exact_vector::record::Paint::None,
        stroke_opacity: 1.,
        width: 1.,
        cap: Cap::Butt,
        join: Join::Miter,
        miter: 4.,
        dashes: vec![],
        dash_offset: 0.,
    }
}

/// How many pixels a stroke covers in all.
fn area_of(shape: &Shape) -> f64 {
    let mask = Outline::stroke(shape, PLAIN, ALL).rasterize();
    let whole = |mask: Mask| {
        mask.coverage
            .iter()
            .map(|part| u64::from(*part))
            .sum::<u64>()
    };
    mask.map_or(0., |mask| whole(mask) as f64 / 255.)
}

#[track_caller]
fn assert_area(shape: &Shape, expected: f64) {
    let area = area_of(shape);
    assert!((area - expected).abs() < 0.05, "{area} is not {expected}");
}

/// The part of pixel (x, y) that is within `radius` of the points, from 32 by 32 samples.
fn within(points: &[Point], radius: f64, x: u32, y: u32) -> f64 {
    let far = |at: Point| {
        let far = points.windows(2).map(|pair| {
            let (from, to) = (pair[0], pair[1]);
            let (along, length) = direction(from, to).unwrap_or(([0.; 2], 0.));
            let by = plus(at, from, -1.);
            let gone = (by[0] * along[0] + by[1] * along[1]).clamp(0., length);
            let [x, y] = plus(by, along, -gone);
            (x * x + y * y).sqrt()
        });
        far.fold(f64::INFINITY, f64::min)
    };
    let (x, y) = (f64::from(x), f64::from(y));
    let middle = far([x + 0.5, y + 0.5]) - radius;
    if middle.abs() > 0.75 {
        // No edge reaches the pixel.
        return if middle < 0. { 1. } else { 0. };
    }
    let samples = (0..1024).map(|i| {
        let part = |i: u32| (f64::from(i) + 0.5) / 32.;
        far([x + part(i % 32), y + part(i / 32)])
    });
    samples.filter(|far| *far <= radius).count() as f64 / 1024.
}

#[test]
fn a_round_stroke_covers_what_is_within_half_its_width() {
    let long = Seg::Cubic(2., 30., 38., 34., 30., 8.);
    // It turns within less than half the width.
    let tight = Seg::Cubic(24., 20., 24., 23., 12., 22.);
    for (curve, width) in [(long, 5.), (tight, 9.)] {
        let ends = [Seg::Move(6., 7.), Seg::Line(20., 9.), Seg::Line(12., 16.)];
        let mut drawn = shape(&[ends[0], ends[1], curve, ends[2]]);
        (drawn.cap, drawn.join, drawn.width) = (Cap::Round, Join::Round, width);
        let points: Vec<Point> = contours(&drawn.geometry.segments(), 1.)[0]
            .points
            .iter()
            .map(|(point, _)| *point)
            .collect();
        let mask = Outline::stroke(&drawn, PLAIN, ALL).rasterize().unwrap();
        for (i, &part) in mask.coverage.iter().enumerate() {
            let (x, y) = (i as u32 % mask.width, i as u32 / mask.width);
            let at = [mask.left as u32 + x, mask.top as u32 + y];
            let expected = within(&points, f64::from(width) / 2., at[0], at[1]);
            let part = f64::from(part) / 255.;
            assert!(
                (part - expected).abs() < 0.02,
                "{at:?}: {part} is not {expected}"
            );
        }
    }
}

#[test]
fn joins_and_caps_add_what_svg_says() {
    let corner = [
        Seg::Move(10., 30.),
        Seg::Line(30., 30.),
        Seg::Line(30., 10.),
    ];
    let mut drawn = shape(&corner);
    drawn.width = 4.;
    // Two arms of 20 by 4 share a square of half the width, and a tip of that size completes them.
    let pi = std::f64::consts::PI;
    for (join, tip) in [(Join::Miter, 4.), (Join::Bevel, 2.), (Join::Round, pi)] {
        drawn.join = join;
        assert_area(&drawn, 160. - 4. + tip);
    }
    // A right angle's tip is the square root of two widths long.
    drawn.join = Join::Miter;
    for (limit, tip) in [(1.42, 4.), (1.41, 2.)] {
        drawn.miter = limit;
        assert_area(&drawn, 160. - 4. + tip);
    }
    for (cap, ends) in [(Cap::Square, 16.), (Cap::Round, 4. * pi)] {
        drawn.cap = cap;
        assert_area(&drawn, 160. - 4. + 2. + ends);
    }
    // A closed square has four joins and no caps.
    let square = [
        Seg::Move(10., 10.),
        Seg::Line(30., 10.),
        Seg::Line(30., 30.),
        Seg::Line(10., 30.),
        Seg::Close,
    ];
    let mut drawn = shape(&square);
    (drawn.width, drawn.cap) = (4., Cap::Square);
    assert_area(&drawn, 24. * 24. - 16. * 16.);
}

#[test]
fn a_line_that_turns_straight_back_has_a_round_end_but_no_tip() {
    let mut drawn = shape(&[
        Seg::Move(10., 10.),
        Seg::Line(30., 10.),
        Seg::Line(20., 10.),
    ]);
    drawn.width = 4.;
    assert_area(&drawn, 80.);
    drawn.join = Join::Round;
    assert_area(&drawn, 80. + 2. * std::f64::consts::PI);
}

#[test]
fn a_part_of_no_length_shows_its_caps() {
    let mut drawn = shape(&[Seg::Move(10., 10.), Seg::Close]);
    drawn.width = 4.;
    for (cap, area) in [
        (Cap::Butt, 0.),
        (Cap::Square, 16.),
        (Cap::Round, 4. * std::f64::consts::PI),
    ] {
        drawn.cap = cap;
        assert_area(&drawn, area);
    }
    // One that only moves draws nothing.
    let mut drawn = shape(&[Seg::Move(10., 10.)]);
    drawn.cap = Cap::Square;
    assert_area(&drawn, 0.);
}

/// Where the dashes of a horizontal line start and end.
fn dashed(length: f32, lengths: &[f32], offset: f32) -> Vec<[f64; 2]> {
    let line = [Seg::Move(0., 0.), Seg::Line(length, 0.)];
    let ends = |dash: Contour| [dash.points[0].0[0], dash.points.last().unwrap().0[0]];
    let dashes = dashes(&contours(&line, 1.)[0], lengths, offset);
    dashes.into_iter().map(ends).collect()
}

#[test]
fn dashes_start_in_the_list_where_their_offset_says() {
    assert_eq!(dashed(10., &[3., 2.], 0.), [[0., 3.], [5., 8.]]);
    assert_eq!(dashed(10., &[3., 2.], 1.), [[0., 2.], [4., 7.], [9., 10.]]);
    assert_eq!(dashed(10., &[3., 2.], 4.), [[1., 4.], [6., 9.]]);
    assert_eq!(dashed(10., &[3., 2.], -1.), [[1., 4.], [6., 9.]]);
    // Dots.
    assert_eq!(dashed(5., &[0., 2.], 0.), [[0., 0.], [2., 2.], [4., 4.]]);
}

#[test]
fn a_dash_runs_on_over_the_start_of_a_closed_part() {
    let square = [
        Seg::Move(0., 0.),
        Seg::Line(10., 0.),
        Seg::Line(10., 10.),
        Seg::Line(0., 10.),
        Seg::Close,
    ];
    let contour = &contours(&square, 1.)[0];
    let points = |dash: &Contour| -> Vec<Point> { dash.points.iter().map(|p| p.0).collect() };
    let cut = dashes(contour, &[8., 4.], 4.);
    let over = [[0., 8.], [0., 0.], [4., 0.]];
    assert_eq!(points(&cut[0]), over);
    assert_eq!(cut.len(), 3);
    // A dash longer than the part leaves it whole.
    assert_eq!(
        dashes(contour, &[100., 4.], 0.),
        std::slice::from_ref(contour)
    );
}

#[test]
fn a_stretched_stroke_is_wider_where_it_is_stretched() {
    let drawn = shape(&[Seg::Move(2., 1.), Seg::Line(2., 5.), Seg::Line(6., 5.)]);
    let mask = Outline::stroke(&drawn, [4., 0., 0., 1., 0., 0.], ALL)
        .rasterize()
        .unwrap();
    // The upright arm is 4 wide and the level one 1 high.
    assert_eq!(
        [mask.left, mask.top, mask.width as i32, mask.height as i32],
        [6, 1, 18, 5]
    );
    assert_eq!(mask.coverage[..6], [255, 255, 255, 255, 0, 0]);
}

#[test]
fn only_what_is_within_the_box_is_drawn() {
    let square = [
        Seg::Move(-5., -5.),
        Seg::Line(99., -5.),
        Seg::Line(99., 99.),
        Seg::Line(-5., 99.),
    ];
    let mask = Outline::fill(&shape(&square), PLAIN, [0, 0, 3, 2])
        .rasterize()
        .unwrap();
    assert_eq!([mask.left, mask.top], [0, 0]);
    assert_eq!(mask.coverage, [255; 6]);
}
