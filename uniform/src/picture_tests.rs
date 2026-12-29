use super::*;

const RED: [u8; 4] = [255, 0, 0, 255];
const BLUE: [u8; 4] = [0, 0, 255, 255];
const CLEAR: [u8; 4] = [0; 4];

/// What an image that names "photo" says, with this fit.
pub(super) fn shown(fit: u32) -> exact_painted::Picture {
    exact_painted::Picture {
        kind: 0,
        source: "photo".into(),
        fit,
        tinted: false,
        extend: 0,
    }
}

fn photo(size: [u32; 2], pixels: Vec<u8>) -> Picture {
    Picture {
        size,
        pixels: pixels.into(),
    }
}

pub fn having(photo: &Picture) -> Pictures {
    let mut pictures = Pictures::default();
    pictures.insert("photo", photo.size);
    pictures
}

/// The left half red and the right half blue.
pub fn halves(width: u32, height: u32) -> Picture {
    let row = [RED, BLUE].map(|colour| colour.repeat(width as usize / 2));
    photo([width, height], row.concat().repeat(height as usize))
}

pub fn image(rectangle: exact_painted::Frame, fit: u32) -> Drawing {
    Drawing {
        rectangle,
        paint: None,
        figure: Some(Box::new(Figure::Picture(shown(fit)))),
        ..boxed(Paint::default())
    }
}

/// The picture's raster in a box of `size` that starts at `start`.
fn raster(photo: &Picture, start: [f32; 2], size: [f32; 2], fit: u32) -> Vec<[u8; 4]> {
    let drawing = image((start[0], start[1], size[0], size[1]), fit);
    let page = lower(
        &[drawing],
        &[],
        &having(photo),
        &Vectors::default(),
        Scheme::Light,
        1.,
    )
    .unwrap();
    let [Item::Image(image)] = page.items[..] else {
        panic!("not one picture: {:?}", page.items)
    };
    let pixels = image.key.resample(photo);
    let pixels: Vec<[u8; 4]> = pixels.as_chunks().0.to_vec();
    assert_eq!(pixels.len() as u32, image.key.size[0] * image.key.size[1]);
    pixels
}

#[test]
fn a_picture_at_its_own_size_keeps_its_pixels() {
    let pixels: Vec<u8> = (0..6 * 5)
        .flat_map(|at| [at * 7, 255 - at, at * 3 + 9, 255])
        .collect();
    let pictures = photo([6, 5], pixels.clone());
    let drawn = raster(&pictures, [3., 4.], [6., 5.], 1);
    assert_eq!(drawn.as_flattened(), pixels);
}

#[test]
fn a_translucent_picture_is_multiplied_by_its_alpha() {
    // A clear pixel's colour does not reach the one beside it.
    let pictures = photo([2, 1], vec![200, 100, 50, 128, 255, 255, 255, 0]);
    let drawn = raster(&pictures, [0.; 2], [2., 1.], 1);
    assert_eq!(drawn, [[100, 50, 25, 128], CLEAR]);
    assert_eq!(raster(&pictures, [0.; 2], [1., 1.], 1), [[50, 25, 13, 64]]);
}

#[test]
fn a_picture_fits_its_box_as_object_fit_says() {
    let rows = |fit| {
        let drawn = raster(&halves(4, 2), [0.; 2], [8., 8.], fit);
        let row = |y: usize| [drawn[y * 8], drawn[y * 8 + 2], drawn[y * 8 + 5]];
        [row(0), row(2), row(3)]
    };
    let across = [RED, RED, BLUE];
    // 8 by 8; 8 by 4; 16 by 8, of which the middle shows; 4 by 2; and 4 by 2.
    let none = [[CLEAR; 3], [CLEAR; 3], [CLEAR, RED, BLUE]];
    assert_eq!(rows(1), [across; 3]);
    assert_eq!(rows(2), [[CLEAR; 3], across, across]);
    // Four times its size, an eighth of the picture's other colour shows at these places.
    assert_eq!(rows(3), [[RED, [223, 0, 32, 255], [32, 0, 223, 255]]; 3]);
    assert_eq!(rows(4), none);
    assert_eq!(rows(5), none);
    // Smaller than the picture, scale-down is contain.
    let [contain, down] = [2, 5].map(|fit| raster(&halves(40, 20), [0.; 2], [8., 8.], fit));
    assert_eq!(contain, down);
}

#[test]
fn an_opaque_picture_stays_opaque_at_every_size() {
    for size in [3., 7.25, 19.5, 40., 97.75] {
        for (natural, start) in [([40, 30], 0.), ([7, 90], 0.4)] {
            for fit in [1, 3] {
                let pictures = halves(natural[0] / 2 * 2, natural[1]);
                let drawn = raster(&pictures, [start; 2], [size, size * 0.7], fit);
                assert!(
                    drawn.iter().all(|pixel| pixel[3] == 255),
                    "{size} {natural:?}"
                );
            }
        }
    }
}

/// Pictures 40 high, one below another, in a scroller 64 high. Each is 32 pixels wide or more.
fn album(count: usize) -> Page {
    let picture = |at: usize| Drawing {
        within: Some(5),
        ..image((0., at as f32 * 40., 32. + at as f32, 40.), 1)
    };
    let scroller = Clipper {
        node: 5,
        within: None,
        clip: (0., 0., 64., 64.),
        content: Some((64., count as f32 * 40.)),
    };
    let pictures: Vec<_> = (0..count).map(picture).collect();
    lower(
        &pictures,
        &[scroller],
        &having(&halves(4, 2)),
        &Vectors::default(),
        Scheme::Light,
        1.,
    )
    .unwrap()
}

/// Gives the pictures wanted at this position, and says how wide each is.
fn give(host: &mut Host, scrolled: i32) -> Vec<u32> {
    let size = Size {
        width: 64,
        height: 64,
    };
    let by = |node| [0, if node == 5 { scrolled } else { 0 }];
    let wanted = host.renderer.wanted(size, by);
    for key in &wanted {
        let pixels = key.resample(&halves(4, 2));
        host.renderer.give(*key, pixels);
    }
    wanted.iter().map(|key| key.size[0]).collect()
}

pub fn made(frame: &Frame) -> [usize; 2] {
    [
        count(frame, |c| matches!(c, Command::CreateTexture(..))),
        count(frame, |c| matches!(c, Command::Destroy(Kind::Texture, _))),
    ]
}

#[test]
fn pictures_are_written_a_part_at_a_time() {
    let mut host = Host::new();
    let boxes = [
        image((0., 0., 700., 800.), 1),
        image((0., 0., 300., 200.), 1),
    ];
    let page = lower(
        &boxes,
        &[],
        &having(&halves(4, 2)),
        &Vectors::default(),
        Scheme::Light,
        1.,
    )
    .unwrap();
    host.show(&page, 0);
    let widths = give(&mut host, 0);
    assert_eq!(widths.len(), 2);
    let mut rows: QuickMap<u32, Vec<[u32; 3]>> = QuickMap::default();
    while let Some(frame) = host.renderer.feed() {
        assert!(frame.bytes.len() <= 2 << 20);
        for command in &frame.commands {
            if let Command::WriteTexture(texture, region, ..) = command {
                let region = [region.width, region.y, region.y + region.height];
                rows.entry(texture.index).or_default().push(region);
            }
        }
        let valid = validate_native(&frame, &host.table, |_, _| Ok(())).unwrap();
        host.table.commit(valid);
    }
    let mut rows: Vec<_> = rows.into_values().collect();
    rows.sort();
    // 2 MB are 748 rows of 700 pixels, and the rest of the first part's room is for the second.
    let whole = |parts: &Vec<[u32; 3]>| {
        assert!(parts[0][1] == 0 && parts.windows(2).all(|two| two[0][2] == two[1][1]));
        [parts[0][0], parts[parts.len() - 1][2]]
    };
    assert_eq!(
        rows.iter().map(whole).collect::<Vec<_>>(),
        [[300, 200], [700, 800]]
    );
    assert!(rows.iter().any(|parts| parts.len() > 1));
    // They are drawn, and nothing is written again.
    let frame = host.draw(0);
    assert_eq!((made(&frame), uploads(&frame)), ([0, 0], 0));
    assert_eq!(drawn(&frame).len(), 2);
}

#[test]
fn a_picture_is_wanted_near_the_screen_and_let_go_far_from_it() {
    let mut host = Host::new();
    host.show(&album(20), 0);
    assert_eq!(drawn(&host.draw(0)), [], "drawn before the host gives it");
    // Two on the screen of 64, and two that start within another screen of it.
    assert_eq!(give(&mut host, 0), [32, 33, 34, 35]);
    assert_eq!(give(&mut host, 0), []);
    let frame = host.draw(0);
    assert_eq!((made(&frame), uploads(&frame)), ([4, 0], 4));
    assert_eq!(drawn(&frame), [(0, 1), (1, 2)]);

    // A scroll that brings none near makes and writes none.
    assert_eq!(give(&mut host, -32), [36]);
    host.draw(-32);
    assert_eq!(give(&mut host, -50), []);
    let frame = host.draw(-50);
    assert_eq!((made(&frame), frame.bytes.len()), ([0, 0], 16));

    // Far down, those near the top are let go, and are wanted again on the way back.
    assert_eq!(give(&mut host, -600).len(), 6);
    let frame = host.draw(-600);
    assert_eq!(
        (made(&frame), drawn(&frame)),
        ([6, 5], vec![(15, 16), (16, 17)])
    );
    assert_eq!(give(&mut host, 0), [32, 33, 34, 35]);
    host.draw(0);
}

#[test]
fn a_picture_the_host_does_not_have_leaves_its_box() {
    let mut drawing = image((0., 0., 32., 40.), 1);
    drawing.paint = Some(filled());
    let page = lower(
        &[drawing],
        &[],
        &Pictures::default(),
        &Vectors::default(),
        Scheme::Light,
        1.,
    )
    .unwrap();
    assert!(matches!(page.items[..], [Item::Quad(_)]));
}

#[test]
fn a_picture_is_inside_the_borders_of_its_box() {
    let mut drawing = image((10., 20., 100., 40.), 1);
    drawing.paint = Some(Paint {
        top_left_x: 10.,
        top_left_y: 10.,
        ..bordered(4.)
    });
    let page = lower(
        &[drawing],
        &[],
        &having(&halves(4, 2)),
        &Vectors::default(),
        Scheme::Light,
        1.,
    )
    .unwrap();
    let [Item::Quad(border), Item::Image(image)] = page.items[..] else {
        panic!("{:?}", page.items)
    };
    assert_eq!(image.shape, border.hole);
    assert_eq!(image.shape.edges, [14., 24., 106., 56.]);
}
