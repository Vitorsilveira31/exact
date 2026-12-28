//! A failed operation leaves nothing a later operation can observe. Each row runs a prefix,
//! one operation made to fail, and the next accepted operation; its control runs the same
//! prefix and next operation without the failed one. Host node numbers, names and `Find`,
//! slots, the session journal, mounted rows, pending properties, the reader and the applied
//! scene must be equal after the failure and after the next operation.
use super::*;
#[path = "../tests/support/coordinate.rs"]
mod coordinate;
#[path = "../tests/support/scene.rs"]
mod scene;

/// Every side table of the selected scene catalogue, as the build script lists them.
fn sides(scene: &mut scene::Scene, identities: &mut scene::Identities, sides: exact_scene::Sides) {
    use scene::add;
    include!(concat!(env!("OUT_DIR"), "/sides_visit.rs"));
}

/// A refused turn is compared with its unchanged control, which requires exact
/// restoration even for a difference the cross-engine comparison calls one unit.
fn restored_frames(a: &Snapshot, b: &Snapshot) -> Result<(), (coordinate::Class, String)> {
    let (mut left, mut right) = (scene::Identities::default(), scene::Identities::default());
    let a = scene::Scene::read(a, &mut left);
    let b = scene::Scene::read(b, &mut right);
    if left.map() != right.map() {
        return Err((
            coordinate::Class::Differs,
            format!(
                "restored node identities {:?} and {:?}",
                left.map(),
                right.map()
            ),
        ));
    }
    let difference = coordinate::Difference::scene(&a, &b);
    if let Some(detail) = difference.other {
        return Err((coordinate::Class::Differs, detail));
    }
    if let Some(detail) = difference.geometry {
        return Err((coordinate::Class::Unit, detail));
    }
    Ok(())
}

/// The text, size and width a size-only measurer reads from a styled request.
pub(crate) fn sized(r: &exact_scene::text::Measurement<'_>) -> (String, f32, f32) {
    let width = match r.width {
        exact_schema::AxisOffer::Definite(w) => w,
        exact_schema::AxisOffer::MinContent => 0.,
        exact_schema::AxisOffer::MaxContent => f32::INFINITY,
    };
    let text = r.runs.iter().map(|run| run.text.as_ref()).collect();
    (text, r.runs[0].style.font_size, width)
}

pub(crate) fn grid_engine(plan: &Plan, id: u64, height: f32) -> CoreEngine {
    let viewport = Viewport {
        width: 320.,
        height,
        font: 16.,
    };
    CoreEngine::new(plan, id, test_host(viewport)).unwrap()
}

/// A grid measurer for the crate's own tests: half the size per character, one size a line.
pub(crate) fn test_host(viewport: Viewport) -> HostInputs {
    struct Grid;
    impl exact_scene::text::StyledPlatform for Grid {
        fn measure(&self, r: &exact_scene::text::Measurement<'_>) -> Metrics {
            let (text, size, width) = sized(r);
            let advance = size / 2.;
            let wrap = ((width / advance).floor() as usize).max(1);
            let (mut widest, mut lines) = (0, 0);
            for line in text.split('\n') {
                let n = line.chars().count();
                widest = widest.max(n.min(wrap));
                lines += n.max(1).div_ceil(wrap);
            }
            if r.paragraph.line_clamp > 0 {
                lines = lines.min(r.paragraph.line_clamp as usize);
            }
            Metrics::new(
                (advance * widest as f32).min(width),
                size * lines as f32,
                size - size / 4.,
            )
        }
    }
    HostInputs {
        viewport,
        platform: Box::new(Grid),
        column: exact_kernel_style::style::metrics::Column::Web,
    }
}

use exact_scene::Snapshot;

pub(crate) const FIXTURE: &str = r##"routes nav
  home "/"
  detail "/items/:id"
component App
  state rows = ["a", "b"]
  state name = "first"
  state label = "label"
  action edit(v: string)
    rows = v == "dup" ? ["a", "a"] : [v, "b"]
  action rename(v: string)
    name = v
  action relabel(v: string)
    label = v
  view
    view
      text "edit" input=edit testId="edit"
      text "rename" input=rename testId="rename"
      text "relabel" input=relabel testId="relabel"
      text label aria-label=`${label}${label}${label}${label}` testId=name
      for row in rows key=row
        text row testId="row"
"##;

#[derive(Clone, Debug)]
pub(crate) enum Op {
    Open(&'static str),
    Type(&'static str, String),
    Press(&'static str),
    PressNode(u32),
    ShownStale(&'static str),
    Clock(f64),
    Resize(f32),
    Scroll(&'static str),
    Back,
    Take,
    Present,
    Refuse,
    StaleReceipt,
    ForeignReceipt,
}

pub(crate) struct Host {
    pub engine: CoreEngine,
    pub scene: Snapshot,
    pub last: Option<Acknowledgement>,
}

impl Host {
    pub fn new(plan: &Plan) -> Self {
        let viewport = Viewport {
            width: 320.,
            height: 640.,
            font: 16.,
        };
        Self {
            engine: CoreEngine::new(plan, 7, test_host(viewport)).unwrap(),
            scene: Snapshot::default(),
            last: None,
        }
    }

    pub(super) fn node(&mut self, name: &str) -> u32 {
        match self.engine.sync(Question::Find {
            test_id: name.into(),
        }) {
            Ok(Answered::Node(Some(node))) => node,
            other => panic!("{name}: {other:?}"),
        }
    }

    fn send(&mut self, event: Event) -> String {
        format!("{:?}", (self.engine.post(event), self.engine.run()))
    }

    /// Apply one operation and report its outcome.
    pub fn apply(&mut self, op: &Op) -> String {
        let receipt =
            |h: exact_scene::Header| Acknowledgement::new(h.session, h.revision, h.generation);
        match op {
            Op::Open(url) => format!("{:?}", self.engine.open(url).map_err(|e| e.reason)),
            Op::Type(name, text) => {
                let node = self.node(name);
                self.send(Event::Text {
                    node,
                    text: text.clone(),
                })
            }
            Op::Press(name) => {
                let node = self.node(name);
                self.send(Event::Press { node })
            }
            Op::PressNode(node) => self.send(Event::Press { node: *node }),
            Op::ShownStale(name) => {
                let node = self.node(name);
                let generation = self.scene.item(node).map_or(0, |i| i.node.generation);
                self.send(Event::Shown {
                    revision: self.scene.header.revision,
                    generation: generation + 1,
                    input: Box::new(Event::Text {
                        node,
                        text: "stale".into(),
                    }),
                })
            }
            Op::Clock(by) => self.send(Event::Clock { by_ms: Some(*by) }),
            Op::Resize(width) => format!(
                "{:?}",
                self.engine.resize(Viewport {
                    width: *width,
                    height: 640.,
                    font: 16.,
                })
            ),
            Op::Scroll(name) => {
                let node = self.node(name);
                self.send(Event::Scroll {
                    node,
                    motion: ScrollMotion::End,
                    position: None,
                })
            }
            Op::Back => self.send(Event::Back),
            Op::Take => match self.engine.take_revision() {
                Ok(Some(revision)) => {
                    let applied = self.scene.apply(&revision);
                    self.last = Some(receipt(revision.header));
                    format!("taken {} {applied:?}", revision.header.revision)
                }
                other => format!("{other:?}"),
            },
            Op::Present => {
                let taken = self.apply(&Op::Take);
                let shown = self.last.take().map(|r| self.engine.acknowledge(r));
                format!("{taken} {shown:?}")
            }
            Op::Refuse => {
                let h = self.scene.header;
                let r = Acknowledgement::new(7, h.revision + 9, h.generation);
                format!("{:?}", self.engine.refuse(r))
            }
            Op::StaleReceipt => {
                let h = self.scene.header;
                let r = Acknowledgement::new(7, h.revision + 9, h.generation);
                format!("{:?}", self.engine.acknowledge(r))
            }
            Op::ForeignReceipt => {
                let h = self.scene.header;
                let r = Acknowledgement::new(h.session, h.revision, h.generation ^ 1);
                format!("{:?}", self.engine.acknowledge(r))
            }
        }
    }

    /// Everything a later operation can read, including state behind the interface.
    pub fn observe(&mut self, plan: &Plan, publish: bool) -> String {
        let mut seen = String::new();
        for name in plan.strings.iter() {
            let found = self.engine.sync(Question::Find {
                test_id: name.into(),
            });
            if !matches!(found, Ok(Answered::Node(None)) | Err(_)) {
                seen += &format!("find {name:?} {found:?}\n");
            }
        }
        for node in 1..16 {
            seen += &format!(
                "text {node} {:?}\n",
                self.engine.sync(Question::Text { node })
            );
        }
        seen += &format!("url {}\n", self.engine.url());
        if let Some(session) = &self.engine.session {
            for slot in 0..plan.slots.len() {
                let id = exact_plan::SlotsId(slot as u32);
                seen += &format!("slot {slot} {:?}\n", session.slot(id));
            }
            seen += &format!("journal {:?}\n", session.journal());
            let reader = session.reader();
            for i in 0..reader.len() {
                seen += &format!(
                    "reader {:?}\n",
                    reader
                        .node_at(i)
                        .map(|n| (n.id, n.text, n.properties, n.layout))
                );
            }
        }
        if !publish {
            return seen;
        }
        // Publishing shows the pending properties and the host numbers they carry.
        let taken = match self.engine.take_revision() {
            Ok(Some(mut revision)) => {
                let applied = self.scene.apply(&revision);
                let h = revision.header;
                let shown =
                    self.engine
                        .acknowledge(Acknowledgement::new(7, h.revision, h.generation));
                // Each construction has its own document generation.
                revision.header.generation = 0;
                format!("{revision:?} {applied:?} {shown:?}")
            }
            other => format!("{other:?}"),
        };
        let mut header = self.scene.header;
        header.generation = 0;
        seen += &format!(
            "revision {taken}\nscene {header:?} {:?}\n",
            self.scene.tables()
        );
        seen
    }

    fn turns(&self) -> Vec<Turn> {
        self.engine.turns(0)
    }
}

/// One row: prefix, the failing operation, and the next accepted operation.
pub(crate) struct Row {
    pub name: String,
    pub prefix: Vec<Op>,
    pub failing: Op,
    pub next: Vec<Op>,
    /// Take a revision when observing just after the failure. A row whose failure is a
    /// publication observes without one, so the control publishes nothing either.
    pub publish: bool,
}

/// Run a row and its control, returning the first observable difference.
fn difference(plan: &Plan, row: &Row) -> Result<String, (coordinate::Class, String)> {
    let mut failed = Host::new(plan);
    let mut control = Host::new(plan);
    for op in &row.prefix {
        let (a, b) = (failed.apply(op), control.apply(op));
        assert_eq!(a, b, "{}: prefix {op:?}", row.name);
    }
    let before = failed.turns().len();
    let outcome = failed.apply(&row.failing);
    let failed_records = failed.turns().len() - before;
    let mut journal = failed.turns();
    journal.drain(before..before + failed_records);
    let after = |turns: Vec<Turn>| {
        turns
            .into_iter()
            .map(|mut t| {
                t.index = 0;
                format!("{t:?}")
            })
            .collect::<Vec<_>>()
    };
    let (a, b) = (
        failed.observe(plan, row.publish),
        control.observe(plan, row.publish),
    );
    if after(journal) != after(control.turns()) {
        return Err((
            coordinate::Class::Differs,
            "turn journal after the failure".into(),
        ));
    }
    restored_frames(&failed.scene, &control.scene)?;
    if a != b {
        return Err((
            coordinate::Class::Differs,
            first_line(&a, &b, "after the failure"),
        ));
    }
    for op in &row.next {
        let (x, y) = (failed.apply(op), control.apply(op));
        if x != y {
            return Err((
                coordinate::Class::Differs,
                format!("next {op:?}: failed run {x}, control {y}"),
            ));
        }
    }
    let (a, b) = (failed.observe(plan, true), control.observe(plan, true));
    restored_frames(&failed.scene, &control.scene)?;
    if a != b {
        return Err((
            coordinate::Class::Differs,
            first_line(&a, &b, "after the next operation"),
        ));
    }
    Ok(outcome)
}

fn first_line(a: &str, b: &str, when: &str) -> String {
    let (x, y) = a
        .lines()
        .zip(b.lines())
        .find(|(x, y)| x != y)
        .unwrap_or(("<length>", "<length>"));
    let clip = |s: &str| s.chars().take(400).collect::<String>();
    format!("{when}: failed run {}\n control {}", clip(x), clip(y))
}

/// The operations of the matrix, each with the ways it can fail.
pub(crate) fn rows() -> Vec<Row> {
    let long = "x".repeat(20 << 20);
    let opened = vec![Op::Open("/"), Op::Present];
    let typed = |name: &'static str, text: &str| Op::Type(name, text.into());
    let mut rows = Vec::new();
    let mut add = |name: &str, prefix: &[Op], failing: Op, next: &[Op]| {
        rows.push(Row {
            name: name.into(),
            prefix: prefix.to_vec(),
            failing,
            next: next.to_vec(),
            publish: true,
        });
    };
    let after = [
        typed("edit", "c"),
        Op::Present,
        typed("rename", "second"),
        Op::Present,
    ];
    add(
        "cold open, refused URL",
        &[],
        Op::Open("/missing"),
        &[Op::Open("/"), Op::Present],
    );
    add(
        "routed open, refused URL",
        &opened,
        Op::Open("/nowhere/at/all"),
        &after,
    );
    add("press, no handler", &opened, Op::Press("row"), &after);
    add("press, unknown node", &opened, Op::PressNode(4096), &after);
    add(
        "text, trapping slot value",
        &opened,
        typed("edit", &long),
        &after,
    );
    add(
        "text, refused property binding",
        &opened,
        typed("relabel", &long),
        &after,
    );
    add(
        "shown text, stale generation",
        &opened,
        Op::ShownStale("edit"),
        &after,
    );
    add("clock, negative", &opened, Op::Clock(-1.), &after);
    add("clock, not finite", &opened, Op::Clock(f64::NAN), &after);
    add("resize, not finite", &opened, Op::Resize(f32::NAN), &after);
    add(
        "scroll, not a scroller",
        &opened,
        Op::Scroll("edit"),
        &after,
    );
    add(
        "acknowledge, stale receipt",
        &opened,
        Op::StaleReceipt,
        &after,
    );
    add(
        "acknowledge, foreign generation",
        &opened,
        Op::ForeignReceipt,
        &after,
    );
    add(
        "presenter refusal, stale receipt",
        &opened,
        Op::Refuse,
        &after,
    );
    let first = [Op::Open("/"), Op::Present];
    add("back, before the document opens", &[], Op::Back, &first);
    let unpublished = [Op::Open("/"), Op::Present, typed("edit", "c")];
    let replaced = [typed("edit", "d"), Op::Present];
    add(
        "keyed replace, refused value, unpublished row",
        &unpublished,
        typed("edit", &long),
        &replaced,
    );
    add(
        "rename, refused binding",
        &opened,
        typed("relabel", &long),
        &[typed("rename", "third"), Op::Present],
    );
    rows
}

#[test]
fn a_failed_operation_leaves_nothing_a_later_operation_observes() {
    let plan = contract::compile(FIXTURE).unwrap();
    let rows = rows();
    let mut refused = Vec::new();
    let mut failures = Vec::new();
    let mut counts = [0usize; 3];
    for row in &rows {
        let class = match difference(&plan, row) {
            Ok(outcome) if outcome.contains("Accepted") || outcome.starts_with("Ok") => {
                failures.push(format!(
                    "{}: the operation did not fail: {outcome}",
                    row.name
                ));
                coordinate::Class::Differs
            }
            Ok(outcome) => {
                refused.push(format!("{}: {outcome}", row.name));
                coordinate::Class::Equal
            }
            Err((class, detail)) => {
                failures.push(format!("{}: {class:?}: {detail}", row.name));
                class
            }
        };
        counts[class as usize] += 1;
    }
    let [equal, unit, differs] = counts;
    println!("failure controls: {equal} equal, {unit} unit, {differs} differs");
    for line in &refused {
        println!("equal after {line}");
    }
    assert!(failures.is_empty(), "{}", failures.join("\n"));
    assert_eq!(
        refused.len(),
        rows.len(),
        "every row's operation fails and is compared"
    );
}

#[test]
fn an_invalid_colour_commits_after_a_dropped_input_and_can_be_restored() {
    let plan = contract::compile(
        r##"component App
  state ink = "#123456"
  action bad
    ink = "notacolour"
  action good
    ink = "#123456"
  view
    view color="#abcdef"
      text "field" color=ink testId="paint"
      button "Change" press=bad testId="bad"
      button "Restore" press=good testId="good"
"##,
    )
    .unwrap();
    let row = Row {
        name: "invalid colour after stale capture".into(),
        prefix: vec![Op::Open("/"), Op::Present],
        failing: Op::ShownStale("paint"),
        next: vec![
            Op::Press("bad"),
            Op::Present,
            Op::Press("good"),
            Op::Present,
        ],
        publish: true,
    };
    assert!(difference(&plan, &row).unwrap().contains("Dropped"));
    let mut host = Host::new(&plan);
    for op in &row.prefix {
        host.apply(op);
    }
    let id = host.node("paint");
    let colour = |h: &Host| h.scene.row::<exact_scene::TextColour>(id).unwrap().0;
    let old = colour(&host);
    let prior = host.engine.session.as_ref().unwrap().reader();
    assert!(host.apply(&row.failing).contains("Dropped"));
    assert!(host.engine.session.as_ref().unwrap().journal().is_empty());
    for op in &row.next[..2] {
        host.apply(op);
    }
    assert_eq!(host.turns().last().unwrap().verdict, Verdict::Accepted);
    assert_eq!(
        host.turns().last().unwrap().writes[0].value,
        "\"notacolour\""
    );
    assert_ne!(colour(&host), old);
    assert_eq!(prior.node_at(1).unwrap().layout.unwrap().color, 0x123456ff);
    let session = host.engine.session.as_ref().unwrap();
    assert_eq!(
        session.reader().node_at(1).unwrap().layout.unwrap().color,
        0xabcdefff
    );
    assert_eq!(session.journal().len(), 1);
    assert!(session.journal()[0].contains("invalid text-color"));
    for op in &row.next[2..] {
        host.apply(op);
    }
    assert_eq!(colour(&host), old);
    assert_eq!(host.engine.session.as_ref().unwrap().journal().len(), 1);
}

#[test]
fn replacing_duplicate_keyed_rows_deletes_every_occurrence() {
    let plan = contract::compile(
        r#"component App
  state rows = ["b"]
  action edit(v: string)
    rows = v == "dup" ? ["a", "a"] : v == "one" ? ["a"] : []
  view
    view
      text "edit" input=edit testId="edit"
      for row in rows key=row
        text row testId="row"
"#,
    )
    .unwrap();
    let mut host = Host::new(&plan);
    host.apply(&Op::Open("/"));
    for (input, want) in [
        ("dup", vec!["a", "a"]),
        ("one", vec!["a"]),
        ("none", vec![]),
    ] {
        let outcome = host.apply(&Op::Type("edit", input.into()));
        assert_eq!(outcome, "(Queued, Accepted)", "{input}");
        host.apply(&Op::Present);
        let Ok(Answered::Texts(all)) = host.engine.sync(Question::Text { node: 1 }) else {
            panic!("texts")
        };
        let rows: Vec<_> = all.iter().skip(1).map(String::as_str).collect();
        assert_eq!(rows, want, "{input}");
        assert_eq!(host.scene.tables().items.len(), 2 + want.len(), "{input}");
    }
}

#[test]
fn a_routed_open_settles_at_the_time_sampled_when_its_turn_began() {
    let plan = contract::compile(
        r#"routes nav
  home "/"
  detail "/items/:id"
component App
  view
    text `${top(nav).id} ${performanceNow().toString()}` testId="t"
"#,
    )
    .unwrap();
    let mut host = Host::new(&plan);
    assert_eq!(host.apply(&Op::Open("/")), "Ok(\"/\")");
    assert_eq!(host.engine.live_clock(Box::new(|| 50.)), Verdict::Accepted);
    assert_eq!(host.apply(&Op::Open("/items/7")), "Ok(\"/items/7\")");
    let node = host.node("t");
    let texts = host.engine.sync(Question::Text { node });
    let Ok(Answered::Texts(texts)) = texts else {
        panic!("{texts:?}")
    };
    assert!(texts[0].ends_with(" 50"), "{texts:?}");
}

#[test]
fn open_samples_live_clock_lent_before_open() {
    let plan = contract::compile(
        r#"component App
  state ticks = 0
  action tick
    ticks = ticks + 1
  task pulse mount
    every(100, tick)
  view
    text `${performanceNow().toString()}` testId="t"
"#,
    )
    .unwrap();
    let mut host = Host::new(&plan);
    let now = std::rc::Rc::new(std::cell::Cell::new(1_000.));
    let sample = now.clone();
    assert_eq!(
        host.engine.live_clock(Box::new(move || sample.get())),
        Verdict::Accepted
    );
    assert_eq!(host.apply(&Op::Open("/")), "Ok(\"/\")");
    let node = host.node("t");
    let Ok(Answered::Texts(texts)) = host.engine.sync(Question::Text { node }) else {
        panic!("expected text answer")
    };
    assert_eq!(texts, vec!["1000"]);
    assert_eq!(host.engine.deadline().map(|d| d.at_ms), Some(1_100.));
}

/// A recorded clock turn shows what it wrote then, whatever later turns wrote.
#[test]
fn a_clock_turns_record_keeps_the_values_it_wrote() {
    let plan = contract::compile(
        r#"component App
  state ticks = 0
  state seen: number[8] = []
  action tick
    let next = ticks + 1
    ticks = next
    seen = seen.concat([next])
  task pulse mount
    every(100, tick)
  view
    text `${ticks}`
"#,
    )
    .unwrap();
    let mut host = Host::new(&plan);
    host.apply(&Op::Open("/"));
    // The third advance fires twice.
    for by in [100., 100., 200.] {
        host.apply(&Op::Clock(by));
    }
    let written = |host: &Host| -> Vec<Vec<(String, String)>> {
        let turns = host.engine.turns(0).into_iter();
        let turns = turns.filter(|t| matches!(t.cause, Cause::Event(Event::Clock { .. })));
        let writes = turns.map(|t| t.writes.into_iter().map(|w| (w.slot.to_string(), w.value)));
        writes.map(Iterator::collect).collect()
    };
    let turn = |ticks: u32, seen: &str| {
        let rows = [("ticks", ticks.to_string()), ("seen", seen.into())];
        rows.map(|(slot, value)| (slot.to_string(), value)).to_vec()
    };
    let all = [
        turn(1, "[1]"),
        turn(2, "[1,2]"),
        turn(3, "[1,2,3]"),
        turn(4, "[1,2,3,4]"),
    ];
    assert_eq!(written(&host), all);
    let holds = usize::from(!cfg!(exact_engine_development));
    let held = |host: &Host| {
        host.engine
            .log
            .frames
            .as_ref()
            .map_or(0, |frames| frames.held.len())
    };
    assert_eq!(held(&host), 4 * holds);

    let third = host.engine.turns(0).iter().rev().nth(1).unwrap().index;
    host.engine.forget_turns(third);
    assert_eq!(written(&host), all[2..]);
    assert_eq!(held(&host), 2 * holds);
}

/// A publication the scroll selector refuses must not consume host node numbers.
#[cfg(exact_native)]
#[test]
fn a_refused_publication_leaves_the_host_numbers() {
    let plan = props_only(
        contract::compile(
            r#"component App
  state rows = ["a", "b"]
  state scroller = "first"
  action edit(v: string)
    rows = [v, "b"]
  action pick(v: string)
    scroller = v
  view
    view navigationBack="back"
      view navigationKey="1" navigationScroll=scroller
        view
          for row in rows key=row
            text row testId="row"
        text "edit" input=edit testId="edit"
        text "pick" input=pick testId="pick"
        scroll id="first" height=40
          text "one"
        scroll id="dup" height=40
          text "two"
        scroll id="dup" height=40
          text "three"
"#,
        )
        .unwrap(),
    );
    let typed = |name: &'static str, text: &str| Op::Type(name, text.into());
    let row = Row {
        name: "take, refused scroll selector after a keyed replace".into(),
        // From the third replacement on, a new row reuses a freed slot under a new generation.
        prefix: vec![
            Op::Open("/"),
            Op::Present,
            typed("edit", "c"),
            Op::Present,
            typed("edit", "d"),
            Op::Present,
            typed("pick", "dup"),
            typed("edit", "e"),
        ],
        failing: Op::Take,
        next: vec![typed("pick", "first"), typed("edit", "f"), Op::Present],
        publish: false,
    };
    let mut host = Host::new(&plan);
    for op in &row.prefix {
        host.apply(op);
    }
    let held = host.engine.view.numbers.clone();
    assert!(host.apply(&row.failing).starts_with("Err"));
    assert_eq!(
        host.engine.view.numbers, held,
        "a refused take numbers nothing"
    );
    let outcome = difference(&plan, &row).unwrap();
    assert!(outcome.starts_with("Err"), "{outcome}");
    println!("equal after {}: {outcome}", row.name);
}

/// The next publication creates the box that a refused one did not, and its corner follows.
#[cfg(not(exact_native))] // The native producer has no seam that refuses a publication.
#[test]
fn a_refused_publication_keeps_the_corners_that_follow() {
    let plan = contract::compile(
        r#"component App
  state outer = 24
  state more = false
  action add
    more = true
  action sharpen
    outer = 20
  view
    column
      view border-radius=outer padding=8 background-color="white"
        view height=100 border-radius="-exact-concentric" background-color="red" testId="first"
        if more
          view height=100 border-radius="-exact-concentric" background-color="red" testId="second"
      button "Add" press=add testId="add"
      button "Sharpen" press=sharpen testId="sharpen"
"#,
    )
    .unwrap();
    let mut host = Host::new(&plan);
    for op in [Op::Open("/"), Op::Present, Op::Press("add")] {
        host.apply(&op);
    }
    host.engine.view.scene.refuse = true;
    assert!(host.apply(&Op::Take).starts_with("Err"));
    host.engine.view.scene.refuse = false;
    for op in [Op::Press("sharpen"), Op::Present] {
        let outcome = host.apply(&op);
        assert!(!outcome.contains("Err"), "{op:?}: {outcome}");
    }
    let mut corners = |id| {
        let node = host.node(id);
        let (paint, _) = host.scene.row::<exact_scene::Paint>(node).unwrap();
        [paint.top_left_x, paint.bottom_left_x]
    };
    assert_eq!(corners("first"), [12., 0.]);
    assert_eq!(corners("second"), [0., 12.]);
}

/// Keep only property bindings, apart from the platform appearance the compiler adds.
#[cfg(exact_native)]
fn props_only(mut plan: Plan) -> Plan {
    let mut bindings = Vec::new();
    for node in plan.nodes.to_mut() {
        let start = bindings.len() as u32;
        bindings.extend(
            node.bindings
                .iter()
                .map(|id| plan.bindings.get(id.0 as usize).unwrap())
                .filter(|b| b.kind == exact_plan::BindingKind::Prop),
        );
        node.bindings = exact_plan::BindingsRange {
            start,
            len: bindings.len() as u32 - start,
        };
    }
    *plan.bindings.to_mut() = bindings;
    Plan::decode(&plan.encode()).unwrap()
}

/// An input that nobody listens to does nothing in an app, as on the web: a development app ends
/// when a turn is refused. A session without a host refuses it.
#[test]
fn only_a_hostless_session_refuses_an_input_without_a_handler() {
    let verdict = match cfg!(exact_native) {
        true => Verdict::Dropped,
        false => Verdict::CommitRefused,
    };
    let source = r#"component App:
  view:
    main:
      button "Silent" testId="button"
      input aria-label="Loose" testId="field"
"#;
    let mut host = Host::new(&contract::compile(source).unwrap());
    host.engine.open("/").unwrap();
    host.apply(&Op::Present);
    let [button, node] = ["button", "field"].map(|name| host.node(name));
    let text = "hi".into();
    for event in [Event::Press { node: button }, Event::Text { node, text }] {
        assert_eq!(host.engine.post(event), Verdict::Queued);
        assert_eq!(host.engine.run(), verdict);
    }
    // The record still says why, for `exact press`.
    assert_eq!(host.engine.log.refused.len(), 2);
}

#[cfg(exact_native)]
#[test]
fn secure_field_sites_mask_plain_and_captured_turns() {
    let source = r#"component App
  state value = ""
  action edit(next: string)
    value = next
  view
    view
      input type="password" value=value input=edit aria-label="Bound" testId="bound"
      input type="password" aria-label="Unbound" testId="bare"
"#;
    let secure = contract::compile(source).unwrap();
    let report = exact_core_link::admit(&secure).unwrap();
    assert!(report.missing.is_empty(), "{:?}", report.missing);
    for captured in [false, true] {
        let mut host = Host::new(&secure);
        host.engine.open("/").unwrap();
        host.apply(&Op::Present);
        let identity = captured.then(|| host.engine.shown_identity());
        for (name, verdict) in [("bound", Verdict::Accepted), ("bare", Verdict::Dropped)] {
            let node = host.node(name);
            let text = Event::Text {
                node,
                text: "sample input".into(),
            };
            let queued = match identity.as_ref() {
                Some(identity) => host.engine.post_shown(
                    identity.clone(),
                    host.scene.header.revision,
                    host.scene.item(node).unwrap().node.generation,
                    text,
                ),
                None => host.engine.post(text),
            };
            assert_eq!(queued, Verdict::Queued);
            assert_eq!(host.engine.run(), verdict);
            let turn = host.engine.turns(0).pop().unwrap();
            assert_eq!(turn.verdict, verdict);
            assert_eq!(turn.writes.len(), usize::from(verdict == Verdict::Accepted));
            assert!(turn.writes.iter().all(|w| w.value == "\"•••\""));
            let Cause::Event(event) = turn.cause else {
                panic!("expected input")
            };
            let event = match event {
                Event::Shown { input, .. } => *input,
                event => event,
            };
            assert!(matches!(event, Event::Text { text, .. } if text.is_empty()));
            host.apply(&Op::Present);
        }
        let bound = host.node("bound");
        assert_eq!(host.engine.texts(bound), Ok(vec!["•••".into()]));
    }
}
