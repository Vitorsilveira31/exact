use super::*;

/// The colour at `at` along the line, premultiplied, straight from the stops.
fn ideal(stops: &[(f64, [f64; 4])], at: f64) -> [f64; 4] {
    let next = stops.iter().position(|(stop, _)| *stop > at);
    match next {
        Some(0) => stops[0].1,
        None => stops[stops.len() - 1].1,
        Some(next) => {
            let ((start, from), (end, to)) = (stops[next - 1], stops[next]);
            std::array::from_fn(|i| from[i] + (to[i] - from[i]) * (at - start) / (end - start))
        }
    }
}

/// The largest difference between what a gradient's pixels hold and the colour that CSS gives the
/// middle of each, in steps of 1/255.
fn furthest([x, y, width, height]: [f32; 4], line: [f32; 4], stops: &[(f32, u32)]) -> f64 {
    let shape = Shape {
        edges: [x, y, x + width, y + height],
        ..Shape::default()
    };
    let gradient = Gradient::new(shape, line, stops, 0);
    let ramp = gradient.ramp.mask();
    let stops: Vec<_> = stops
        .iter()
        .map(|(at, colour)| {
            let [red, green, blue, alpha] = colour.to_be_bytes().map(f64::from);
            let part = alpha / 255.;
            (
                f64::from(*at),
                [red * part, green * part, blue * part, alpha],
            )
        })
        .collect();
    let end = |i: usize| f64::from(line[i]) * f64::from([width, height][i % 2]);
    let along = [end(2) - end(0), end(3) - end(1)];
    let mut most = 0f64;
    // Some hundred rows and columns of a large box.
    let each = |side: f32| (0..side as i32).step_by((side as usize / 97).max(1));
    for down in each((y + height).ceil() - y.floor()) {
        for right in each((x + width).ceil() - x.floor()) {
            let from = [
                f64::from(right) + 0.5 - f64::from(x.fract()) - end(0),
                f64::from(down) + 0.5 - f64::from(y.fract()) - end(1),
            ];
            let at = (from[0] * along[0] + from[1] * along[1])
                / (along[0] * along[0] + along[1] * along[1]);
            let entry = gradient.entry(right, down);
            for (row, colour) in ideal(&stops, at).into_iter().enumerate() {
                let held = ramp.coverage[row * ramp.width as usize + entry as usize];
                most = most.max((f64::from(held) - colour).abs());
            }
        }
    }
    most
}

#[test]
fn a_gradients_pixels_hold_the_colours_at_their_middles() {
    let two = [(0., 0x000000ff), (1., 0xffffffff)];
    let clear = [(0.1, 0x0a62d600), (0.35, 0xffb000ff), (0.9, 0x22335580)];
    // Down, across, from corner to corner, and one that starts and ends outside the box.
    let lines = [
        [0.5, 0., 0.5, 1.],
        [1., 0.5, 0., 0.5],
        [0., 0., 1., 1.],
        [0.2, 1.3, 0.8, -0.3],
    ];
    let boxes = [
        [0., 0., 172., 80.],
        [12.5, 7.25, 173.5, 61.],
        [3., 4., 9., 7.],
        [0., 0., 1290., 2796.],
        [0., 40., 780., 9000.],
    ];
    for (size, line) in boxes
        .iter()
        .flat_map(|size| lines.map(|line| (*size, line)))
    {
        // Half a step is the rounding of the entry itself.
        let most = furthest(size, line, &two);
        assert!(most < 0.75, "{size:?} {line:?}: {most}");
        let most = furthest(size, line, &clear);
        assert!(most < 1.25, "{size:?} {line:?}: {most}");
    }
}

#[test]
fn a_gradient_is_drawn_over_the_background_and_under_the_border() {
    let colour = 0x000000ff;
    let drawing = Drawing {
        decor: Some(Box::new(Decor {
            shadows: vec![],
            gradient: Some(exact_painted::Gradient {
                line: [0.5, 0., 0.5, 1.],
                stops: [
                    vec![(0., 0xff0000ff), (1., 0x00ff00ff)],
                    vec![(0., 0x0000ffff), (1., 0xffffffff)],
                ],
            }),
        })),
        ..boxed(Paint {
            background_light: 0x112233ff,
            background_dark: 0x112233ff,
            top_dark: colour,
            right_dark: colour,
            bottom_dark: colour,
            left_dark: colour,
            ..bordered(2.)
        })
    };
    for (scheme, first) in [(Scheme::Light, [255, 0, 0]), (Scheme::Dark, [0, 0, 255])] {
        let page = lower(
            std::slice::from_ref(&drawing),
            &[],
            &Pictures::default(),
            &Vectors::default(),
            scheme,
            1.,
        );
        let [Item::Quad(_), Item::Gradient(gradient), Item::Quad(border)] =
            &page.unwrap().items[..]
        else {
            panic!("a background, a gradient and a border");
        };
        assert_eq!(border.outer, gradient.shape);
        let ramp = gradient.ramp.mask();
        let entry = |row: u32| ramp.coverage[(row * ramp.width) as usize];
        assert_eq!([entry(0), entry(1), entry(2)], first);
    }
}
