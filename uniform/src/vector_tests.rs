use super::*;
use crate::{Page, Pictures, lower};
use exact_painted::{Figure, Vector};
use exact_vector::record::{Cap, Geometry, Join, Node, Row, Seg, try_encode};

fn shape(fill: Paint) -> exact_vector::record::Shape {
    exact_vector::record::Shape {
        geometry: Geometry::Rect {
            x: 0.,
            y: 0.,
            w: 5.,
            h: 10.,
            rx: 0.,
            ry: 0.,
        },
        fill,
        fill_opacity: 1.,
        even_odd: false,
        stroke: Paint::None,
        stroke_opacity: 1.,
        width: 2.,
        cap: Cap::Butt,
        join: Join::Miter,
        miter: 4.,
        dashes: vec![],
        dash_offset: 0.,
    }
}

fn node(parent: Option<u16>, opacity: f32, shape: Option<exact_vector::record::Shape>) -> Node {
    Node {
        parent,
        transform: None,
        opacity,
        shape,
    }
}

const RED: Paint = Paint::Color {
    light: 0xff0000ff,
    dark: 0x880000ff,
};

/// Drawing 40 at 10 by 10 units, whose left half is red.
fn half() -> Record {
    Record {
        view_box: Some([0., 0., 10., 10.]),
        nodes: vec![node(None, 1., Some(shape(RED)))],
        ..Record::default()
    }
}

fn part(site: u32) -> VectorPart {
    VectorPart {
        site,
        current: [0; 3],
        fill: [1, 0x00ff00ff, 0x008800ff],
        stroke: [1, 0, 0],
        metrics: [0.; 4],
        shape: String::new(),
    }
}

fn page(
    record: &Record,
    frame: exact_painted::Frame,
    parts: Vec<VectorPart>,
    scheme: Scheme,
) -> Result<Page, String> {
    let mut vectors = Vectors::default();
    vectors.insert(40, Drawing::read(&try_encode(record).unwrap()).unwrap());
    let mut drawing = crate::tests::boxed(Default::default());
    drawing.rectangle = frame;
    drawing.figure = Some(Box::new(Figure::Vector(Vector { site: 40, parts })));
    lower(&[drawing], &[], &Pictures::default(), &vectors, scheme, 2.)
}

/// The colour of each fill and stroke, and the pixels it covers fully: left, top, width, height.
fn drawn(page: Page) -> Vec<([u8; 4], [i32; 4])> {
    let boxes = page.items.into_iter().map(|item| {
        let Item::Outlined(outlined) = item else {
            panic!("{item:?}")
        };
        let mask = outlined.outline.rasterize().unwrap();
        assert!(
            mask.coverage.iter().all(|part| *part == 255),
            "{:?}",
            mask.coverage
        );
        let [x, y] = outlined.origin;
        (
            outlined.colour,
            [
                x + mask.left,
                y + mask.top,
                mask.width as i32,
                mask.height as i32,
            ],
        )
    });
    boxes.collect()
}

fn light(record: &Record, frame: exact_painted::Frame) -> Vec<([u8; 4], [i32; 4])> {
    drawn(page(record, frame, vec![part(40)], Scheme::Light).unwrap())
}

#[test]
fn a_view_box_fits_its_box_as_its_alignment_says() {
    let mut record = half();
    let mut at = |align, slice| {
        (record.align, record.slice) = (align, slice);
        light(&record, (10., 0., 40., 20.))[0].1
    };
    assert_eq!(at(Align::Fit(0, 0), false), [20, 0, 20, 40]);
    assert_eq!(at(Align::Fit(1, 1), false), [40, 0, 20, 40]);
    assert_eq!(at(Align::Fit(2, 2), false), [60, 0, 20, 40]);
    // Twice as large, it is cut at the box.
    assert_eq!(at(Align::Fit(1, 1), true), [20, 0, 40, 40]);
    assert_eq!(at(Align::None, false), [20, 0, 40, 40]);
    record.view_box = Some([0., 0., 0., 10.]);
    assert_eq!(light(&record, (10., 0., 40., 20.)), []);
    // Without a view box a unit is a point.
    record.view_box = None;
    assert_eq!(light(&record, (10., 0., 40., 20.))[0].1, [20, 0, 10, 20]);
}

#[test]
fn equal_vectors_have_one_outline_wherever_they_are() {
    let at = |x: f32| page(&half(), (x, 3.1, 10., 10.), vec![part(40)], Scheme::Light).unwrap();
    let outlined = |page: Page| match &page.items[..] {
        [Item::Outlined(outlined)] => outlined.clone(),
        items => panic!("{items:?}"),
    };
    let (here, there) = (outlined(at(10.1)), outlined(at(33.9)));
    assert_eq!(here.outline, there.outline);
    assert_eq!([here.origin, there.origin], [[20, 6], [68, 6]]);
}

#[test]
fn a_shape_takes_its_colour_from_the_drawing_the_element_or_its_own_part() {
    let mut record = half();
    let mut colour = |paint, scheme, current| {
        record.nodes[0].shape.as_mut().unwrap().fill = paint;
        let root = VectorPart {
            current,
            ..part(40)
        };
        drawn(page(&record, (0., 0., 10., 10.), vec![root, part(41)], scheme).unwrap())[0].0
    };
    let none = [0; 3];
    assert_eq!(colour(RED, Scheme::Light, none), [255, 0, 0, 255]);
    assert_eq!(colour(RED, Scheme::Dark, none), [0x88, 0, 0, 255]);
    assert_eq!(colour(Paint::Current, Scheme::Dark, none), [255; 4]);
    assert_eq!(
        colour(Paint::Current, Scheme::Light, [1, 0x0000ffff, 0]),
        [0, 0, 255, 255]
    );
    record.rows = vec![Row {
        site: 41,
        what: Dynamic::Fill,
    }];
    record.nodes[0].shape.as_mut().unwrap().fill = Paint::Row(0);
    let page = page(
        &record,
        (0., 0., 10., 10.),
        vec![part(40), part(41)],
        Scheme::Dark,
    );
    assert_eq!(drawn(page.unwrap())[0].0, [0, 0x88, 0, 255]);
}

#[test]
fn transforms_and_opacities_of_groups_reach_what_is_in_them() {
    let mut record = half();
    let mut inner = record.nodes[0].clone();
    inner.parent = Some(0);
    inner.transform = Some([1., 0., 0., 1., 5., 0.]);
    let mut group = node(None, 0.5, None);
    group.transform = Some([0., 1., 1., 0., 0., 0.]);
    record.nodes = vec![group, inner];
    // The right half, turned about the diagonal, is the lower half.
    assert_eq!(
        light(&record, (0., 0., 10., 10.)),
        [([255, 0, 0, 128], [0, 10, 20, 10])]
    );
}

#[test]
fn the_values_of_state_reach_the_outline() {
    let mut record = half();
    record.rows = vec![
        Row {
            site: 41,
            what: Dynamic::StrokeWidth(0),
        },
        Row {
            site: 41,
            what: Dynamic::Dashes(0),
        },
        Row {
            site: 41,
            what: Dynamic::StrokeOpacity(0),
        },
    ];
    let shape = record.nodes[0].shape.as_mut().unwrap();
    (shape.fill, shape.stroke) = (Paint::None, RED);
    shape.geometry = Geometry::Path(vec![Seg::Move(0., 5.), Seg::Line(10., 5.)]);
    let state = VectorPart {
        metrics: [0., 4., 0.5, 0.],
        shape: ";6 100".into(),
        ..part(41)
    };
    let page = page(
        &record,
        (0., 0., 10., 10.),
        vec![part(40), state],
        Scheme::Light,
    );
    assert_eq!(drawn(page.unwrap()), [([255, 0, 0, 128], [0, 6, 12, 8])]);
}

#[test]
fn what_a_vector_cannot_draw_yet_is_refused() {
    let refused = |record: &Record, parts| {
        page(record, (0., 0., 10., 10.), parts, Scheme::Light).unwrap_err()
    };
    let mut record = half();
    let child = node(Some(0), 1., Some(shape(RED)));
    record.nodes = vec![node(None, 0.5, None), child.clone(), child];
    assert!(refused(&record, vec![part(40)]).contains("a vector's group with an opacity"));
    record.nodes = vec![node(None, 0.5, Some(shape(RED)))];
    assert!(page(&record, (0., 0., 10., 10.), vec![part(40)], Scheme::Light).is_ok());
    record.nodes[0].shape.as_mut().unwrap().stroke = RED;
    assert!(refused(&record, vec![part(40)]).contains("filled and stroked"));
    let mut record = half();
    record.nodes[0].shape.as_mut().unwrap().fill = Paint::Current;
    let platform = VectorPart {
        current: [2, 1, 1],
        ..part(40)
    };
    assert!(refused(&record, vec![platform]).contains("a platform colour"));
    // A vector whose drawing is not given.
    let mut drawing = crate::tests::boxed(Default::default());
    let parts = vec![part(9)];
    drawing.figure = Some(Box::new(Figure::Vector(Vector { site: 9, parts })));
    let (none, some) = (Pictures::default(), Vectors::default());
    let why = lower(&[drawing], &[], &none, &some, Scheme::Light, 1.).unwrap_err();
    assert!(why.contains("no drawing"), "{why}");
}
