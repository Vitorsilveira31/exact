//! What a desktop host draws of a shape that follows state.
use exact_core_engine::{CoreEngine, HostInputs, VectorNodeRow};
use exact_engine_api::{
    Acknowledgement, Answered, Engine, Event, Measurement, Metrics, Question, StyledPlatform, Verdict, Viewport,
};
use exact_vector::{
    lower::lower_catalogue,
    record::*,
    shapes::{Drawing, Element},
    Catalogue,
};
use std::sync::Arc;

#[path = "loops/desktop.rs"]
mod chart;

struct Text;
impl StyledPlatform for Text {
    fn measure(&self, _: &Measurement<'_>) -> Metrics {
        Metrics { width: 40., height: 17., baseline: 17. }
    }
}

fn open(source: &str) -> (Drawing, CoreEngine) {
    let plan = contract::compile(source).unwrap_or_else(|e| panic!("{source}: {e:?}"));
    let (drawings, refusals) = lower_catalogue(&plan, None, Catalogue::Desktop);
    assert!(refusals.is_empty(), "{refusals:?}");
    let drawing = Drawing::read(&drawings[0].encode().unwrap()).unwrap();
    let viewport = Viewport { width: 390., height: 844., font: 17. };
    let column = exact_kernel_style::style::metrics::Column::Ios;
    let mut engine = CoreEngine::new(plan, 1, HostInputs { viewport, platform: Box::new(Text), column }).unwrap();
    engine.open("/").unwrap();
    (drawing, engine)
}

fn elements(rows: &[VectorNodeRow], parent: impl Fn(u32) -> Option<u32>) -> Vec<Element<'_>> {
    let mut elements = Vec::new();
    for VectorNodeRow { node, site, shape, .. } in rows {
        elements.push(Element { node: *node, parent: parent(*node), site: *site, shape });
    }
    elements
}

/// The one drawing of an app with what its shapes have at launch, as a desktop host reads it.
fn drawing(source: &str) -> Arc<Record> {
    let (drawing, engine) = open(source);
    let (_, rows) = engine.image_and_vector_rows().unwrap();
    drawing.now(&elements(&rows, |_| None)).record
}

fn app(shape: &str) -> String {
    format!(
        "component App:\n  state on = true\n  state n = 3\n  state d = \"M1 1L9 9H2\"\n  view:\n    svg width=24 height=24 viewBox=\"0 0 24 24\" stroke=\"#000\":\n      {shape}\n"
    )
}

#[test]
fn a_bound_shape_equals_the_literal_one() {
    for (bound, literal) in [
        ("circle cx=9 cy=9 r=n", "circle cx=9 cy=9 r=3"),
        ("circle cx=n cy=9 r=n", "circle cx=3 cy=9 r=3"),
        ("ellipse cx=9 cy=9 rx=n ry=(n + 1)", "ellipse cx=9 cy=9 rx=3 ry=4"),
        ("rect x=n y=2 width=(n * 4) height=9 rx=2", "rect x=3 y=2 width=12 height=9 rx=2"),
        ("line x1=n y1=1 x2=9 y2=n", "line x1=3 y1=1 x2=9 y2=3"),
        ("path d=d", "path d=\"M1 1L9 9H2\""),
        ("polygon points=`${n},1 9,9 1,9`", "polygon points=\"3,1 9,9 1,9\""),
        (
            "path d=\"M1 1H9\" stroke-width=n stroke-opacity=(n / 6)",
            "path d=\"M1 1H9\" stroke-width=3 stroke-opacity=0.5",
        ),
        ("path d=\"M1 1H9\" stroke-opacity=n", "path d=\"M1 1H9\""),
        ("circle r=9 stroke-dasharray=`${n} 1 2`", "circle r=9 stroke-dasharray=\"3 1 2\""),
        ("circle r=9 stroke-dasharray=(on ? \"none\" : \"4 2\")", "circle r=9"),
        (
            "circle r=9 stroke-dasharray=\"4 2\" stroke-dashoffset=n",
            "circle r=9 stroke-dasharray=\"4 2\" stroke-dashoffset=3",
        ),
        (
            "circle r=9 pathLength=100 stroke-dasharray=`${n * 10} 100` stroke-dashoffset=n",
            "circle r=9 pathLength=100 stroke-dasharray=\"30 100\" stroke-dashoffset=3",
        ),
        ("path d=d pathLength=1 stroke-dasharray=1", "path d=\"M1 1L9 9H2\" pathLength=1 stroke-dasharray=1"),
    ] {
        let (bound, literal) = (drawing(&app(bound)), drawing(&app(literal)));
        assert!(literal.rows.is_empty() && !bound.rows.is_empty());
        let (mut bound, literal) = (bound.nodes[0].clone(), &literal.nodes[0]);
        // With a `pathLength` the outline counts as 1/256 of a unit longer.
        let (shape, exact) = (bound.shape.as_mut().unwrap(), literal.shape.as_ref().unwrap());
        assert_eq!(shape.dashes.len(), exact.dashes.len());
        let dashes = shape.dashes.iter_mut().chain([&mut shape.dash_offset]);
        for (dash, exact) in dashes.zip(exact.dashes.iter().chain([&exact.dash_offset])) {
            assert!((*dash - exact).abs() <= exact.abs() * 0.0005, "{dash} for {exact}");
            *dash = *exact;
        }
        assert_eq!(&bound, literal);
    }
}

#[test]
fn a_value_that_no_shape_can_have_clears_that_shape_alone() {
    let drawn = |shape: &str| {
        let record = drawing(&app(&format!("{shape}\n      circle r=2")));
        let [first, second] = &record.nodes[..] else { panic!("two shapes") };
        assert!(!second.shape.as_ref().unwrap().geometry.segments().is_empty());
        let shape = first.shape.clone().unwrap();
        (!shape.geometry.segments().is_empty(), shape.width)
    };
    assert_eq!(drawn("circle r=n"), (true, 1.0));
    assert_eq!(drawn("circle r=(n - 3)"), (false, 1.0));
    assert_eq!(drawn("circle r=(n * 100000)"), (false, 1.0));
    assert_eq!(drawn("path d=(on ? \"\" : d)"), (false, 1.0));
    assert_eq!(drawn("path d=\"M0 0H9\" stroke-width=(n * 30)"), (true, 0.0));
}

#[test]
fn a_stroke_of_more_than_1000_dashes_is_solid() {
    for shape in [
        r#"path d="M0 0H9" stroke-dasharray=(n / 1000)"#,
        r#"path d=(on ? "M0 0H6000" : d) stroke-dasharray="6 4""#,
        r#"path d="M0 0H9" pathLength=6000 stroke-dasharray=n"#,
    ] {
        let record = drawing(&app(shape));
        let stroke = record.nodes[0].shape.as_ref().unwrap();
        assert_eq!((&stroke.dashes[..], stroke.width), (&[][..], 1.0), "{shape}");
    }
}

/// Each shape in paint order with its colours, below the transforms and opacities of its groups.
fn painted(record: &Record, colours: impl Fn(u16) -> (u32, u32)) -> Vec<(Shape, Vec<([f32; 6], f32)>)> {
    let paint = |paint| match paint {
        Paint::Row(row) => {
            let (light, dark) = colours(row);
            Paint::Color { light, dark }
        }
        paint => paint,
    };
    let mut painted = Vec::new();
    for node in &record.nodes {
        let Some(mut shape) = node.shape.clone() else { continue };
        (shape.fill, shape.stroke) = (paint(shape.fill), paint(shape.stroke));
        let mut around = Vec::new();
        let mut at = Some(node);
        while let Some(node) = at {
            let place = (node.transform.unwrap_or([1., 0., 0., 1., 0., 0.]), node.opacity);
            around.extend((place != ([1., 0., 0., 1., 0., 0.], 1.)).then_some(place));
            at = node.parent.map(|p| &record.nodes[usize::from(p)]);
        }
        painted.push((shape, around));
    }
    painted
}

#[test]
fn a_loop_draws_the_shapes_of_the_items_it_has_now() {
    let (drawing, mut engine) = open(&chart::app());
    assert!(drawing.has_loops());
    let mut snapshot = exact_scene::Snapshot::default();
    let mut before = Vec::new();
    for (i, still) in chart::stills().iter().enumerate() {
        if i > 0 {
            let Ok(Answered::Node(Some(node))) = engine.sync(Question::Find { test_id: format!("show{i}") }) else {
                panic!("no button {i}")
            };
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
        }
        if let Some(revision) = engine.take_revision().unwrap() {
            snapshot.apply(&revision).unwrap();
            let header = &revision.header;
            let seen = Acknowledgement::new(header.session, header.revision, header.generation);
            assert_eq!(engine.acknowledge(seen), Verdict::Accepted);
        }
        let (_, rows) = engine.image_and_vector_rows().unwrap();
        let now = drawing.now(&elements(&rows, |node| snapshot.parent(node)));
        let colours = |row: u16| {
            let row = usize::from(row);
            let from = &rows[now.from[row].unwrap()];
            let (set, light, dark) = match now.record.rows[row].what {
                Dynamic::Fill => from.fill,
                Dynamic::Stroke => from.stroke,
                _ => from.current,
            };
            assert_eq!(set, 1);
            (light, dark)
        };
        let shown = painted(&now.record, colours);
        assert_eq!(shown, painted(&self::drawing(still), |_| panic!("a colour from state")), "state {i}");
        assert_ne!(shown, before, "each state differs from the one before");
        before = shown;
    }
}

#[test]
fn a_damaged_drawing_is_refused() {
    let plan = contract::compile(&app("circle r=n pathLength=9 stroke-dasharray=4")).unwrap();
    let (drawings, _) = lower_catalogue(&plan, None, Catalogue::Desktop);
    let bytes = drawings[0].encode().unwrap();
    assert!(Drawing::read(&bytes).is_ok());
    for end in 0..bytes.len() {
        assert!(Drawing::read(&bytes[..end]).is_err(), "{end}");
    }
    // The target of the row, then of the path length, names a shape that the record lacks.
    let row = bytes.len() - 2 - 6 - 2;
    for at in [row, bytes.len() - 6] {
        let mut wrong = bytes.clone();
        wrong[at] = 7;
        assert!(Drawing::read(&wrong).is_err(), "{at}");
    }
    // The first shape says whether its dashes move, after the 22 bytes of the record's own values.
    let mut wrong = bytes;
    wrong[25] ^= 128;
    assert_eq!(Drawing::read(&wrong).unwrap_err(), "moving dashes need a row of their shape");

    let plan = contract::compile(&chart::app()).unwrap();
    let (drawings, _) = lower_catalogue(&plan, None, Catalogue::Desktop);
    let bytes = drawings[0].encode().unwrap();
    for end in bytes.len() - drawings[0].parts.len() * 7 - 2..bytes.len() {
        assert!(Drawing::read(&bytes[..end]).is_err(), "{end}");
    }
    // The last part names another node, more nodes, or another element.
    for (at, value) in [(7, 0), (5, 0), (5, 2), (4, 0)] {
        let mut wrong = bytes.clone();
        let at = wrong.len() - at;
        wrong[at] = value;
        assert!(Drawing::read(&wrong).is_err(), "{at}");
    }
}

#[test]
fn a_baked_catalogue_gives_each_site_its_own_drawing() {
    let plan = contract::compile(
        r##"component App:
  state r = 3
  view:
    column:
      svg width=24 height=24 viewBox="0 0 24 24":
        circle cx=12 cy=12 r=r fill="#000"
      svg width=24 height=24 viewBox="0 0 24 24":
        rect width=12 height=8 fill="#f00"
      svg width=48 height=48 viewBox="0 0 24 24":
        circle cx=12 cy=12 r=r fill="#000"
"##,
    )
    .unwrap();
    let (lowered, refused) = lower_catalogue(&plan, None, Catalogue::Uikit);
    assert!(refused.is_empty() && lowered.iter().any(|drawing| !drawing.record.rows.is_empty()));
    let bytes = exact_vector::bake_uikit(&plan).unwrap();
    let read = Drawing::read_catalogue(&bytes).unwrap();
    assert_eq!(read.len(), lowered.len());
    for ((site, drawing), lowered) in read.iter().zip(&lowered) {
        assert_eq!(*site, lowered.site);
        assert_eq!(drawing.rows(), lowered.record.rows);
        let alone = Drawing::read(&lowered.encode().unwrap()).unwrap();
        assert_eq!(drawing.now(&[]).record, alone.now(&[]).record);
    }
    for cut in 0..bytes.len() {
        assert!(Drawing::read_catalogue(&bytes[..cut]).is_err(), "{cut} bytes");
    }
}
