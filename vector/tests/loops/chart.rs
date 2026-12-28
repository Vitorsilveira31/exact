// What `Loops.swift` reads: a chart with loops as a host's `vectors.bin`, the scene that the engine
// publishes for each step, and a drawing without loops of the same shapes.
use exact_core_engine::{CoreEngine, HostInputs};
use exact_core_plan::{native_tables::NativeTables, StyleColumn};
use exact_engine_api::{
    Acknowledgement, Answered, Engine, Event, Measurement, Metrics, Question, StyledPlatform, Verdict, Viewport,
};
use exact_scene::{Kind, Snapshot};
use std::{fmt::Write, fs, path::Path};

struct Series {
    id: &'static str,
    d: String,
    /// A place in `INKS`.
    ink: usize,
    visible: bool,
    width: u32,
    /// The key, the centre and the radius of each dot.
    dots: Vec<(&'static str, u32, u32, u32)>,
}

const INKS: [&str; 5] = ["#d62728", "#1f77b4", "#2ca02c", "#9467bd", "#ff7f0e"];

/// What an item draws, at the indentation of the shapes around its loop.
const SERIES: &str = r##"          path d=s.d stroke=INK stroke-width=s.width
          g fill=INK transform="translate(0 4)":
            circle cx=4 cy=4 r=3 stroke="#000000"
DOTS            MARK
          line x1=2 y1=50 x2=(s.width * 9) y2=50 stroke=INK stroke-dasharray="3 2"
"##;
const MARK: &str = "rect x=28 y=22 width=14 height=8 fill=INK";
const DOTS: &str = "            for p in s.dots key=p.id:\n              circle cx=p.x cy=p.y r=p.r\n";
const TICKS: &str = "        line x1=0 y1=58 x2=(s.width * 8) y2=58 stroke=INK\n";

/// The picture, with loops or with the shapes of `series`. The host reads only the group when the
/// drawing has no loop of its own.
fn drawing(series: Option<&[Series]>, clip: bool, ticks: bool) -> String {
    let mark = if clip && ticks {
        r##"if s.ink == 0:
                clipPath id="edge":
                  rect x=28 y=22 width=6 height=8
                rect x=28 y=22 width=14 height=8 fill=INK clip-path="url(#edge)"
              else:
                clipPath id="edge":
                  rect x=34 y=22 width=8 height=8
                rect x=28 y=22 width=14 height=8 fill=INK clip-path="url(#edge)""##
    } else {
        MARK
    };
    let each = |body: &str| match series {
        None => {
            let indent = body.len() - body.trim_start().len();
            let ink = (0..4).map(|i| format!("s.ink == {i} ? {:?} : ", INKS[i])).collect::<String>();
            let body = body
                .replace("MARK", &format!("if s.visible:\n              {mark}"))
                .replace("DOTS", DOTS)
                .replace("INK", &format!("({ink}{:?})", INKS[4]));
            let body: String = body.lines().map(|line| format!("  {line}\n")).collect();
            format!("{:indent$}for s in series key=s.id:\n{body}", "")
        }
        Some(series) => series.iter().map(|s| still(body, s, clip && ticks)).collect(),
    };
    let (window, clipped) = if clip {
        (
            "        clipPath id=\"window\":\n          rect x=3 y=2 width=71 height=52 rx=6\n",
            " clip-path=\"url(#window)\"",
        )
    } else {
        ("", "")
    };
    let drawing = format!(
        r##"svg width=240 height=180 viewBox="0 0 80 60" fill="none" testId="chart":
{window}        path d="M4 56H76" stroke="#888888"
        g opacity=0.5{clipped}:
          rect width=80 height=20 fill="#e0e0ff"
{}          rect x=36 width=8 height=60 fill="#ffe0b0"
{}        circle cx=40 cy=30 r=4 fill="#000000"
"##,
        each(SERIES),
        if ticks { each(TICKS) } else { String::new() },
    );
    if clip {
        drawing.replace(INKS[3], "-exact-system-red")
    } else {
        drawing
    }
}

fn still(body: &str, s: &Series, clipped: bool) -> String {
    let mark = if !s.visible {
        String::new()
    } else if clipped {
        let (x, width) = if s.ink == 0 { (28, 6) } else { (34, 8) };
        let id = s.id;
        format!(
            r##"clipPath id="edge{id}":
              rect x={x} y=22 width={width} height=8
            {MARK} clip-path="url(#edge{id})""##
        )
    } else {
        MARK.to_owned()
    };
    let dot = |&(_, x, y, r): &_| format!("            circle cx={x} cy={y} r={r}\n");
    body.replace("MARK", &mark)
        .replace("DOTS", &s.dots.iter().map(dot).collect::<String>())
        .replace("(s.width * 9)", &(s.width * 9).to_string())
        .replace("(s.width * 8)", &(s.width * 8).to_string())
        .replace("s.width", &s.width.to_string())
        .replace("INK", &format!("{:?}", INKS[s.ink]))
        .replace("s.d", &format!("{:?}", s.d))
}

/// The app: a chart, and a button for each list of series after the first.
fn app(steps: &[Vec<Series>], clip: bool, ticks: bool) -> String {
    let list = |series: &[Series]| {
        let dot = |&(id, x, y, r): &_| format!("Dot(id={id:?}, x={x}, y={y}, r={r})");
        let one = |s: &Series| {
            let dots = s.dots.iter().map(dot).collect::<Vec<_>>().join(", ");
            let Series { id, d, ink, visible, width, .. } = s;
            format!("Series(id={id:?}, d={d:?}, ink={ink}, visible={visible}, width={width}, dots=[{dots}])")
        };
        format!("[{}]", series.iter().map(one).collect::<Vec<_>>().join(", "))
    };
    let mut source = format!(
        "type Dot = {{ id: string, x: number, y: number, r: number }}\n\
         type Series = {{ id: string, d: string, ink: number, visible: bool, width: number, dots: Dot[] }}\n\
         component App:\n  state series: Series[] = {}\n",
        list(&steps[0])
    );
    for (i, step) in steps.iter().enumerate().skip(1) {
        writeln!(source, "  action show{i}():\n    series = {}", list(step)).unwrap();
    }
    write!(source, "  view:\n    column:\n      {}", drawing(None, clip, ticks)).unwrap();
    for i in 1..steps.len() {
        writeln!(source, "      button \"{i}\" press=show{i} testId=\"show{i}\"").unwrap();
    }
    source
}

fn steps() -> Vec<Vec<Series>> {
    let series = |id, d: &str, ink, width, dots: &[_]| Series {
        id,
        d: d.into(),
        ink,
        visible: true,
        width,
        dots: dots.to_vec(),
    };
    let a = || series("a", "M6 50L30 14L54 44L74 10", 0, 5, &[("p", 30, 10, 4), ("q", 54, 36, 4)]);
    let b = || series("b", "M6 12L74 46", 1, 7, &[("p", 20, 14, 5), ("q", 24, 16, 5), ("r", 28, 18, 5)]);
    let c = || series("c", "M6 30C30 0 50 60 74 30", 2, 3, &[]);
    let moved = || series("b", "M6 46L40 8L74 46", 3, 7, &[("r", 24, 18, 6), ("s", 60, 30, 3), ("p", 20, 14, 5)]);
    vec![
        vec![a(), b()],
        vec![a(), Series { visible: false, ..b() }],
        vec![a(), b()],
        vec![a(), b(), c()],
        vec![b(), c(), a()],
        vec![moved(), c(), a()],
        vec![series("d", "M40 4V52", 4, 9, &[("p", 40, 20, 8)]), moved(), a()],
        vec![],
        vec![c()],
        vec![],
        vec![c()],
    ]
}

/// Ten series of 500 points: one changes, all turn round, and one leaves.
fn wide() -> Vec<Vec<Series>> {
    let ids = ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9"];
    let line = |n: usize, lift: usize| {
        let point = |i: usize| format!("{} {}", i as f32 * 0.16, 4 + (i * (n + 3) + lift) % 50);
        format!("M{}", (0..500).map(point).collect::<Vec<_>>().join("L"))
    };
    let all = |lift: usize| -> Vec<_> {
        let one = |(n, id)| Series {
            id,
            d: line(n, if n == 4 { lift } else { 0 }),
            ink: 1,
            visible: true,
            width: 1,
            dots: vec![],
        };
        ids.into_iter().enumerate().map(one).collect()
    };
    vec![all(0), all(9), all(9).into_iter().rev().collect(), all(9).into_iter().rev().skip(1).collect()]
}

struct Text;
impl StyledPlatform for Text {
    fn measure(&self, r: &Measurement<'_>) -> Metrics {
        let size = r.runs[0].style.font_size;
        Metrics { width: 40., height: size, baseline: size }
    }
}

/// Writes the files of both charts and returns the source of the first.
pub fn write(dir: &Path, uikit: bool) -> String {
    let source = play(dir, "chart", uikit, true, &steps());
    play(dir, "wide", uikit, false, &wide());
    source
}

fn play(dir: &Path, name: &str, uikit: bool, ticks: bool, steps: &[Vec<Series>]) -> String {
    let bake = |source: &str| {
        let plan = contract::compile(source).unwrap();
        if uikit { exact_vector::bake_uikit(&plan) } else { exact_vector::bake_appkit(&plan) }.unwrap()
    };
    let source = app(steps, uikit, ticks);
    fs::write(dir.join(name), bake(&source)).unwrap();
    let inputs = HostInputs {
        viewport: Viewport { width: 390., height: 844., font: 17. },
        platform: Box::new(Text),
        column: StyleColumn::Ios,
    };
    let mut links = exact_core_link::dynamic_images(inputs.column);
    links.native = Some(&NativeTables::UIKIT_TEST);
    let mut engine = CoreEngine::selected(contract::compile(&source).unwrap(), 1, inputs, links).unwrap();
    engine.open("/").unwrap();
    let mut snapshot = Snapshot::default();
    let mut before = Vec::new();
    for (i, series) in steps.iter().enumerate() {
        if i > 0 {
            let Ok(Answered::Node(Some(node))) = engine.sync(Question::Find { test_id: format!("show{i}") }) else {
                panic!("no button {i}")
            };
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
        }
        // The nodes and the paints that changed, which tell a host what to draw again.
        let mut changes = String::new();
        if let Some(revision) = engine.take_revision().unwrap() {
            snapshot.apply(&revision).unwrap();
            let header = &revision.header;
            let seen = Acknowledgement::new(header.session, header.revision, header.generation);
            assert_eq!(engine.acknowledge(seen), Verdict::Accepted);
            for n in &revision.nodes {
                writeln!(changes, "{} part={}", n.node, n.kind == Kind::SvgPart as u32).unwrap();
            }
        }
        let tables = snapshot.tables();
        let nodes = || tables.items.iter().map(|item| item.node);
        let chart = nodes().find(|n| n.kind == Kind::Svg as u32).unwrap();
        assert_eq!((chart.width, chart.height), (240., 180.), "the box of the chart");
        let rows = engine.image_and_vector_rows().unwrap().1;
        let mut text = String::new();
        for id in nodes().map(|n| n.node) {
            let Some(row) = rows.iter().find(|row| row.node == id) else { continue };
            let parent = snapshot.parent(id).map_or(-1, i64::from);
            write!(text, "{id} {parent} {}", row.site).unwrap();
            for (set, light, dark) in [row.current, row.fill, row.stroke] {
                write!(text, " {set} {light} {dark}").unwrap();
            }
            for metric in row.shape.metrics {
                write!(text, " {}", f32::from_bits(metric)).unwrap();
            }
            text.push(' ');
            row.shape.outline.iter().for_each(|byte| write!(text, "{byte:02x}").unwrap());
            text.push('\n');
        }
        fs::write(dir.join(format!("{name}-scene{i}")), text).unwrap();
        for row in rows.iter().filter(|row| !before.contains(*row)) {
            writeln!(changes, "{}", row.node).unwrap();
        }
        fs::write(dir.join(format!("{name}-changes{i}")), changes).unwrap();
        before = rows;
        let picture = format!("component App:\n  view:\n    column:\n      {}", drawing(Some(series), uikit, ticks));
        fs::write(dir.join(format!("{name}-still{i}")), bake(&picture)).unwrap();
    }
    source
}
