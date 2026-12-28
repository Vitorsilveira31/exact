use super::*;

/// How much of a pixel is inside a box, by many samples.
fn inside(shape: &Shape, x: f64, y: f64) -> bool {
    let [left, top, right, bottom] = shape.edges.map(f64::from);
    let corners = [(left, top), (right, top), (right, bottom), (left, bottom)];
    let curves = corners.iter().enumerate().all(|(i, (corner_x, corner_y))| {
        let [rx, ry] = [shape.corners.x[i], shape.corners.y[i]].map(f64::from);
        let across = (rx - (x - corner_x).abs()) / rx;
        let down = (ry - (y - corner_y).abs()) / ry;
        rx == 0. || across <= 0. || down <= 0. || across * across + down * down <= 1.
    });
    curves && x > left && x < right && y > top && y < bottom
}

/// The largest difference, in steps of 1/255, between a shadow's pixels and a Gaussian summed
/// over the box.
fn furthest(caster: Shape, blur: f32) -> f64 {
    let shadow = Shadow::new(caster, blur, Shape::default(), 0, [0, 0, 0, 255]);
    let mask = shadow.mask.mask();
    let [left, top, right, bottom] = shadow.edges();
    let [width, height] = [(right - left) as usize, (bottom - top) as usize];
    const PARTS: usize = 4;
    let deviation = f64::from(blur) / 2.;
    // The box in parts of a pixel, and one pass of the Gaussian across it.
    let at = |start: f32, part: usize| f64::from(start) + (part as f64 + 0.5) / PARTS as f64;
    let weight = |from: f64, to: f64| {
        let apart = (from - to) / deviation;
        (-apart * apart / 2.).exp() / deviation / (2. * std::f64::consts::PI).sqrt() / PARTS as f64
    };
    let rows: Vec<Vec<bool>> = (0..height * PARTS)
        .map(|y| {
            let y = at(top, y);
            let row = (0..width * PARTS).map(|x| inside(&caster, at(left, x), y));
            row.collect()
        })
        .collect();
    let mut most = 0f64;
    let each = |side: usize| (0..side).step_by((side / 23).max(1));
    for x in each(width) {
        let across: Vec<f64> = (0..width * PARTS)
            .map(|part| weight(f64::from(left) + x as f64 + 0.5, at(left, part)))
            .collect();
        let sums: Vec<f64> = rows
            .iter()
            .map(|row| {
                let inside = row.iter().zip(&across).filter(|(inside, _)| **inside);
                inside.map(|(_, weight)| weight).sum()
            })
            .collect();
        for y in each(height) {
            let middle = f64::from(top) + y as f64 + 0.5;
            let sum = sums.iter().enumerate();
            let sum: f64 = sum
                .map(|(row, sum)| sum * weight(middle, at(top, row)))
                .sum();
            let [column, row] = shadow.at(x as i32, y as i32);
            let held = mask.coverage[(row * mask.width + column) as usize];
            most = most.max((f64::from(held) - sum * 255.).abs());
        }
    }
    most
}

#[test]
fn a_shadow_is_its_box_blurred_by_a_gaussian() {
    let shape = |edges: [f32; 4], radii: [f32; 4]| Shape {
        edges,
        corners: Corners { x: radii, y: radii },
    };
    for (caster, blur) in [
        (shape([10., 20., 110., 60.], [0.; 4]), 8.),
        (shape([10.5, 20.25, 190., 84.], [12.; 4]), 12.),
        (shape([0., 0., 90., 90.], [45.; 4]), 20.),
        (shape([3., 3., 160., 70.], [20., 4., 0., 9.]), 6.),
        // A box smaller than its blur, and a blur of more than a cell to a pixel.
        (shape([0., 0., 9., 5.], [2.; 4]), 30.),
        (shape([0., 0., 300., 120.], [16.; 4]), 150.),
    ] {
        let most = furthest(caster, blur);
        // Half a step is the rounding, and the sum over parts of a pixel is not exact either.
        let bound = if blur < 100. { 1.5 } else { 2. };
        assert!(most < bound, "{caster:?} {blur}: {most}");
    }
}

fn cast(shadow: exact_painted::Shadow) -> Page {
    let drawing = Drawing {
        decor: Some(Box::new(Decor {
            gradient: None,
            shadows: vec![shadow; 2],
        })),
        ..boxed(filled())
    };
    let (pictures, vectors) = (Pictures::default(), Vectors::default());
    lower(&[drawing], &[], &pictures, &vectors, Scheme::Dark, 2.).unwrap()
}

#[test]
fn a_shadow_is_under_its_box_and_cut_out_of_it() {
    let shadow = exact_painted::Shadow {
        inset: false,
        offset: [1., 4.],
        blur: 10.,
        spread: 3.,
        colours: [0x11111111, 0x22222222],
    };
    let page = cast(shadow);
    let [Item::Shadow(_), Item::Shadow(first), Item::Quad(quad)] = &page.items[..] else {
        panic!("two shadows and a box");
    };
    assert_eq!((first.of, first.colour), (quad.outer, [0x22; 4]));
    // The box is at 20 and 40, 200 by 80. Its shadow reaches three deviations and a pixel more.
    assert_eq!(first.edges(), [-15., 11., 259., 165.]);
    // Without a blur it is a box less the other.
    let sharp = cast(exact_painted::Shadow { blur: 0., ..shadow });
    let [Item::Quad(sharp), ..] = &sharp.items[..] else {
        panic!("a box");
    };
    assert_eq!(sharp.outer.edges, [16., 42., 228., 134.]);
    assert_eq!(sharp.hole, quad.outer);
    // One that is all under its box is not there.
    let none = cast(exact_painted::Shadow {
        spread: -50.,
        ..shadow
    });
    assert_eq!(none.items.len(), 1);
}

#[test]
fn boxes_of_two_sizes_share_a_shadows_mask() {
    let mask = |width: f32| {
        let shape = Shape {
            edges: [10.5, 10., 10.5 + width, 90.],
            ..Shape::default()
        };
        let shadow = Shadow::new(shape, 8., shape, 0, [0; 4]);
        (shadow.mask, shadow.again)
    };
    let ((narrow, few), (wide, many)) = (mask(200.), mask(900.));
    assert_eq!(narrow, wide);
    assert_eq!(many[0] - few[0], 700);
}

#[test]
fn a_shadow_inside_a_box_is_over_its_background_and_under_its_border() {
    let shadow = exact_painted::Shadow {
        inset: true,
        offset: [0., 4.],
        blur: 10.,
        spread: 3.,
        colours: [0x11111111, 0x22222222],
    };
    let page = |shadow| {
        let drawing = Drawing {
            decor: Some(Box::new(Decor {
                gradient: None,
                shadows: vec![shadow],
            })),
            ..boxed(Paint {
                background_light: 0xffffffff,
                ..bordered(2.)
            })
        };
        let (pictures, vectors) = (Pictures::default(), Vectors::default());
        lower(&[drawing], &[], &pictures, &vectors, Scheme::Light, 1.).unwrap()
    };
    let items = page(shadow).items;
    let [Item::Quad(_), Item::Shadow(inner), Item::Quad(border)] = &items[..] else {
        panic!("a background, a shadow and a border");
    };
    // The box is at 10 and 20, 100 by 40, and the shadow is of the edges of its padding box.
    assert_eq!((inner.of, inner.inset), (border.hole, true));
    assert_eq!(inner.of.edges, [12., 22., 108., 58.]);
    // What lets the light in is 3 smaller on each side and 4 lower.
    let mask = inner.mask.mask();
    let held = |x: i32, y: i32| {
        let [column, row] = inner.at(x - inner.origin[0], y - inner.origin[1]);
        mask.coverage[(row * mask.width + column) as usize]
    };
    let sides = [held(60, 29) as i32 - 128, held(60, 58) as i32 - 128];
    assert!(sides.iter().all(|side| side.abs() < 14), "{sides:?}");
    // Far outside the mask there is no light.
    assert_eq!([held(-500, 40), held(60, 900)], [0, 0]);
    // A spread that leaves no light fills the box.
    let dark = page(exact_painted::Shadow {
        spread: 60.,
        ..shadow
    });
    let [_, Item::Quad(dark), _] = &dark.items[..] else {
        panic!("a box");
    };
    assert_eq!((dark.outer, dark.hole), (inner.of, Shape::default()));
}
