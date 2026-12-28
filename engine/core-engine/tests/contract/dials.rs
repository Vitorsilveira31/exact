//! `setDial` moves every paint that reads a formula of the design, and no other.
use super::modes::{engine, painted, same, Shown};
use exact_color::dial::{replaced, Colour, Formula, Hue};
use exact_core_engine::ExactApp;
use exact_core_plan::RootSettings;
use exact_engine_api::{Engine, Event, Verdict};
use exact_plan::{Plan, SlotsId, Value};
use std::collections::BTreeSet;
use std::sync::{Arc, Mutex};

/// The chroma of `primary.fill` peaks at the default of the dial.
const PAGE: &str = "light-dark(oklch(0.985 0.005 hue), oklch(0.17 0.015 hue))";
const FILL: &str = "light-dark(oklch(0.54 calc(0.11 + 0.1 * pow(max(0, cos((hue - 295) * 1deg)), 3)) hue), oklch(0.8 0.15 hue))";
/// The colour of `primary.fill` at the default, as a literal and as another token have it.
const DEFAULT: &str = "light-dark(oklch(0.54 0.21 295), oklch(0.8 0.15 295))";
const DIM: &str = "light-dark(oklch(0.54 0.11 calc(hue + 60)), oklch(0.3 0.05 hue))";

fn design(dial: &str) -> String {
    format!(
        "forma dials

dials
  hue: number = 295  in 0..360  step=1  {dial}

axes
  dark-style = black | dim

theme
  surface.page = {PAGE}
  surface.bar = {FILL}
    when dark-style=dim: {DIM}
  brand.fill = {DEFAULT}
"
    )
}

fn compile(source: &str) -> Plan {
    super::modes::compile(&design("runtime persist"), source)
}

/// The light and the dark formula of a token, written out by hand.
fn formulas(token: &str) -> [Formula; 2] {
    let constant = |l, c0, k| Formula {
        l,
        a: 1.,
        c0,
        c1: 0.,
        peak: 0.,
        n: 1,
        hue: Hue::Own(k),
    };
    match token {
        "page" => [constant(0.985, 0.005, 0.), constant(0.17, 0.015, 0.)],
        "fill" => [
            Formula {
                c0: 0.11,
                c1: 0.1,
                peak: 295.,
                n: 3,
                ..constant(0.54, 0., 0.)
            },
            constant(0.8, 0.15, 0.),
        ],
        "dim" => [constant(0.54, 0.11, 60.), constant(0.3, 0.05, 0.)],
        other => panic!("{other}"),
    }
}

fn at(token: &str, hue: f64) -> [u32; 2] {
    formulas(token).map(|formula| formula.at(hue).srgb8().packed())
}

/// A value of the dial, or a mode, or both publishes the scene of the design whose only
/// colours are the ones they give, when it is set and through every later change.
#[test]
fn a_dial_publishes_the_scene_of_a_design_written_with_its_colours() {
    let literal = DEFAULT;
    let fixed = |bar: &str, hue: f64| {
        let [page, bar] = ["page", bar].map(|token| {
            let [light, dark] = formulas(token).map(|formula| formula.at(hue).css());
            format!("light-dark({light}, {dark})")
        });
        let design = super::modes::fixed(&page, &bar);
        super::modes::compile(&design, &painted("rows = 1", literal))
    };
    let mode = "setMode(\"dark-style\", \"dim\")";
    let dial = "setDial(\"hue\", 120)";
    for (name, press, bar, hue) in [
        ("neither", "rows = 1", "fill", 295.),
        ("mode", mode, "dim", 295.),
        ("dial", dial, "fill", 120.),
        ("both", &format!("{mode}\n    {dial}"), "dim", 120.),
    ] {
        let mut app = Shown::open(&compile(&painted(press, literal)));
        let mut twin = Shown::open(&fixed(bar, hue));
        assert_eq!(app.press("mode"), name != "neither", "{name}");
        same(&app, &twin, name);
        for later in ["choose", "more"] {
            app.press(later);
            twin.press(later);
            same(&app, &twin, &format!("{name}, {later}"));
        }
    }
}

const HUES: &str = r##"component App:
  state oversized = false
  action pick(value: number):
    setDial("hue", value)
  action dim:
    setMode("dark-style", "dim")
  action refused:
    setDial("hue", 40)
    oversized = true
  view:
    column background-color="surface.page" color="surface.bar" testId="page":
      if oversized:
        text "abcdefghijkl" font-size=3000000
      input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue" testId="hue"
      text `${dial("hue")}` testId="value"
      column background-color="surface.bar" testId="fill" height=9:
        text "Inherited" testId="inherited"
        text "Own" color="#123456" testId="own"
      column border="1px solid surface.bar" testId="border" height=9
      column background-color="LITERAL" testId="literal" height=9
      column background-color="brand.fill" testId="brand" height=9
      button "120" press=pick(120) testId="120"
      button "7" press=pick(7) testId="7"
      button "Dim" press=dim testId="dim"
      button "Refused" press=refused testId="refused"
"##;

fn hues() -> Plan {
    compile(&HUES.replace("LITERAL", DEFAULT))
}

fn ink(app: &mut Shown, test_id: &str) -> [u32; 2] {
    let node = app.node(test_id);
    let ink = app.scene.row::<exact_scene::TextColour>(node).unwrap().0;
    [ink.light, ink.dark]
}

#[test]
fn a_dial_moves_each_part_to_its_own_formula_and_leaves_a_literal() {
    let mut app = Shown::open(&hues());
    let check = |app: &mut Shown, bar: &str, hue: f64| {
        assert_eq!(app.background("page"), at("page", hue), "{bar} {hue}");
        assert_eq!(app.background("fill"), at(bar, hue), "{bar} {hue}");
        assert_eq!(ink(app, "inherited"), at(bar, hue), "{bar} {hue}");
        assert_eq!(ink(app, "own"), [0x123456ff; 2]);
        let node = app.node("border");
        let (paint, _) = app.scene.row::<exact_scene::Paint>(node).unwrap();
        assert_eq!([paint.top_light, paint.top_dark], at(bar, hue));
        for id in ["literal", "brand"] {
            assert_eq!(app.background(id), at("fill", 295.), "{id}");
        }
    };
    check(&mut app, "fill", 295.);
    assert!(app.press("120"));
    check(&mut app, "fill", 120.);
    assert!(!app.press("120"), "the dial has the value already");
    // The formula of the mode in force, and not the first one's.
    assert!(app.press("dim"));
    check(&mut app, "dim", 120.);
    assert!(app.press("7"));
    check(&mut app, "dim", 7.);
}

/// The value that a text shows.
fn shown(app: &mut Shown) -> String {
    let node = app.node("value");
    app.scene
        .row::<exact_scene::Text>(node)
        .unwrap()
        .1
        .to_owned()
}

struct Store(Mutex<f64>);

impl RootSettings for Store {
    fn load(&self, _: &Plan, _: SlotsId) -> Option<Value> {
        Some(Value::Number(*self.0.lock().unwrap()))
    }
    fn save(&self, _: &Plan, _: SlotsId, value: &Value) {
        let Value::Number(hue) = value else {
            panic!("a dial saved {value:?}");
        };
        *self.0.lock().unwrap() = *hue;
    }
}

impl Store {
    fn at(hue: f64) -> Arc<Self> {
        Arc::new(Self(Mutex::new(hue)))
    }
    fn shown(self: &Arc<Self>, plan: &Plan) -> Shown {
        let mut engine = engine(plan, 1);
        engine.set_root_settings(self.clone());
        Shown::with(engine)
    }
}

#[test]
fn a_refused_turn_leaves_the_colours_the_slider_and_the_saved_value() {
    let store = Store::at(120.);
    let mut app = store.shown(&hues());
    let before = app.scene.tables();
    let node = app.node("refused");
    assert_eq!(app.engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(app.engine.run(), Verdict::CommitRefused);
    assert!(app.engine.take_revision().unwrap().is_none());
    assert_eq!(app.scene.tables(), before);
    assert_eq!(*store.0.lock().unwrap(), 120.);
    // The value was restored with the turn, so the next one has nothing to correct.
    assert!(!app.press("120"));
    #[cfg(debug_assertions)]
    assert_eq!(app.engine.work().unwrap().1.restyle_visits, 0);
    // A later turn that mounts nothing new reads the value of the last accepted one.
    assert!(app.press("dim"));
    assert_eq!(app.background("fill"), at("dim", 120.));
    assert_eq!(shown(&mut app), "120");
    assert!(app.press("7"));
    assert_eq!(app.background("page"), at("page", 7.));
    assert_eq!(*store.0.lock().unwrap(), 7.);
}

#[test]
fn a_saved_value_is_in_the_first_frame() {
    // An earlier release can have saved a value outside the range.
    for (saved, hue) in [(120., 120.), (999., 360.)] {
        let mut app = Store::at(saved).shown(&hues());
        assert_eq!(app.background("page"), at("page", hue));
        assert_eq!(app.background("fill"), at("fill", hue));
        assert_eq!(ink(&mut app, "inherited"), at("fill", hue));
        assert_eq!(shown(&mut app), hue.to_string());
    }
}

#[test]
fn two_sessions_of_one_plan_keep_their_own_colours() {
    let plan = hues();
    let [mut first, mut second] = [&plan, &plan].map(Shown::open);
    first.press("120");
    second.press("7");
    second.press("dim");
    first.press("dim");
    assert_eq!(first.background("fill"), at("dim", 120.));
    assert_eq!(second.background("fill"), at("dim", 7.));
    assert_eq!(Shown::open(&plan).background("fill"), at("fill", 295.));
}

/// A window follows the choice that another one saves, once the setting reaches it.
#[test]
fn a_saved_choice_reaches_the_other_window() {
    let app = ExactApp::new(hues());
    let store = Store::at(295.);
    let [mut first, mut second] = [1, 2].map(|id| {
        let mut engine = engine(app.plan(), id);
        engine.set_root_settings(store.clone());
        engine.attach_app(app.clone(), id == 1, || {});
        Shown::with(engine)
    });
    first.press("120");
    assert_eq!(second.background("fill"), at("fill", 295.));
    second.engine.take_window_intents();
    assert!(second.take().is_some());
    for window in [&mut first, &mut second] {
        assert_eq!(window.background("fill"), at("fill", 120.));
        assert_eq!(ink(window, "inherited"), at("fill", 120.));
    }
}

/// Every form of a formula, at every value of the dial, in both appearances, from a saved plan.
#[test]
fn a_published_colour_is_the_one_the_check_judged() {
    let source = r#"component App:
  action pick(value: number):
    setDial("hue", value)
  view:
    column:
      input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue" testId="hue"
      column background-color="form.a" testId="0" height=1
      column background-color="form.b" testId="1" height=1
      column background-color="form.c" testId="2" height=1
      column background-color="form.d" testId="3" height=1
"#;
    let forms = [
        PAGE.to_owned(),
        FILL.to_owned(),
        "light-dark(oklch(0.6 calc(0.02 + 0.2 * max(0, cos((hue - 30) * 1deg))) calc(hue - 60) / 0.5), #112233)".to_owned(),
        "light-dark(color-mix(in oklch, oklch(0.5 0.1 240), oklch(0.5 0.1 hue) 15%), color-mix(in oklab, form.a 60%, #ffffff80))".to_owned(),
    ];
    let [a, b, c, d] = &forms;
    let design = format!("forma forms\n\ndials\n  hue: number = 295  in 0..360  step=1  runtime\n\ntheme\n  form.a = {a}\n  form.b = {b}\n  form.c = {c}\n  form.d = {d}\n");
    let saved = super::modes::compile(&design, source).encode();
    let plan = Plan::decode(&saved).unwrap();
    let sides = ["form.a", "form.b", "form.c", "form.d"].map(|name| {
        let row = plan.theme.iter().find(|row| plan.str(row.name) == name);
        let mut sides = [None; 2];
        replaced(plan.str(row.unwrap().value), |side, formula, _| {
            sides[side] = Some(formula);
            None
        });
        sides
    });
    assert_eq!(sides.map(|s| s.iter().flatten().count()), [2, 2, 1, 2]);
    let mut app = Shown::open(&plan);
    let node = app.node("hue");
    for hue in 0..=360 {
        let text = hue.to_string();
        app.post(Event::Text { node, text });
        for (id, sides) in sides.iter().enumerate() {
            let colour = |formula: Colour| formula.at(hue.into()).srgb8().packed();
            let expected = sides.map(|side| side.map_or(0x112233ff, colour));
            assert_eq!(app.background(&id.to_string()), expected, "{hue} {id}");
        }
    }
}

/// A step visits the boxes that read its dial and no other, and lays out and measures nothing.
#[test]
fn a_step_visits_and_publishes_only_the_boxes_that_read_the_dial() {
    let design = format!(
        "{}  other.fill = oklch(0.6 0.1 tint)\n",
        design("runtime").replace(
            "dials\n  hue",
            "dials\n  tint: number = 0  in 0..360  step=1  runtime\n  hue"
        )
    );
    let source = r#"component App:
  state chosen = false
  action pick(value: number):
    setDial("hue", value)
  view:
    column background-color="surface.page" testId="page" height=9:
      column color="surface.bar" height=9:
        text "Inherited" testId="inherited"
        text "Own" color="brand.fill"
        text "Other" color="other.fill"
      column border="1px solid surface.bar" testId="border" height=9
      column background-color="other.fill" height=9
      column background-color=(chosen ? "surface.bar" : "brand.fill") height=9
      for row in range(1000) key=row:
        row background-color="brand.fill" height=9:
          text "Row"
      button "120" press=pick(120) testId="120"
"#;
    let mut app = Shown::open(&super::modes::compile(&design, source));
    let readers = ["page", "inherited", "border"].map(|id| app.node(id));
    let node = app.node("120");
    let revision = app.post(Event::Press { node }).unwrap();
    let paints = revision.paints.iter().map(|row| row.node);
    let colours = revision.colours.iter().map(|row| row.node);
    let published: BTreeSet<_> = paints.chain(colours).collect();
    assert_eq!(published, readers.into());
    assert_eq!((revision.nodes.len(), revision.texts.len()), (0, 0));
    let (_, work, _) = app.engine.work().unwrap();
    assert_eq!((work.host_measurements, work.nodes_measured), (0, 0));
    assert_eq!(work.containers_laid_out, 0);
    #[cfg(debug_assertions)]
    {
        // The column that sets the colour and the two texts below it, one with a colour of its own.
        assert_eq!(work.restyle_visits, 3);
        let (rows, ..) = app.engine.work().unwrap();
        assert_eq!(rows.delta_row_reads, 4, "the readers and the column");
    }
}

/// A look under a pointer has the formula of each colour that it writes, also in the text and
/// the component inside the element, and a step visits no other box.
#[test]
fn a_look_under_a_pointer_follows_the_dial() {
    let source = r#"component App:
  action pick(value: number):
    setDial("hue", value)
  action dim:
    setMode("dark-style", "dim")
  view:
    column:
      column testId="card":
        :hover:
          background-color="surface.bar"
          color="surface.page"
        text "Text" testId="text"
        text "Own" color="brand.fill" testId="own"
        Label(name="label")
      column testId="still":
        :hover:
          background-color="brand.fill"
        Label(name="other")
        text "Plain"
      Frame():
        text "First" testId="first"
      Frame():
        text "Second" testId="second"
      button "120" press=pick(120) testId="120"
      button "Dim" press=dim testId="dim"

component Frame:
  slot
  view:
    column:
      text "Beside"
      column:
        :hover:
          color="surface.page"
        children

component Label:
  props:
    name: string
  view:
    column testId=`${name} box`:
      text name testId=name
"#;
    let plan = compile(source);
    let shared = (plan.component_uses.len(), plan.component_slots.len());
    assert_eq!(shared, (4, 1), "each component has one declaration");
    let mut app = Shown::open(&plan);
    let ids = ["card", "text", "label", "label box", "first", "second"].map(|id| app.node(id));
    let look = |app: &Shown, node| app.scene.row::<exact_scene::HoverFeedback>(node).unwrap().0;
    let check = |app: &Shown, bar: &str, hue: f64| {
        let card = look(app, ids[0]);
        assert_eq!([card.bg_light, card.bg_dark], at(bar, hue), "{bar} {hue}");
        for id in ids {
            let look = look(app, id);
            assert_eq!([look.ink_light, look.ink_dark], at("page", hue), "{hue}");
        }
    };
    check(&app, "fill", 295.);
    let node = app.node("120");
    let revision = app.post(Event::Press { node }).unwrap();
    let published: BTreeSet<_> = revision.hover_feedback.iter().map(|row| row.node).collect();
    let frames: BTreeSet<_> = published.difference(&ids.into()).copied().collect();
    assert_eq!(
        (published.len(), frames.len()),
        (8, 2),
        "and a box in each frame"
    );
    #[cfg(debug_assertions)]
    {
        // The other label shares its declarations with the one in the card.
        let (rows, ..) = app.engine.work().unwrap();
        assert_eq!(rows.delta_row_reads, 10);
    }
    check(&app, "fill", 120.);
    assert!(app.press("dim"));
    check(&app, "dim", 120.);
}

/// Turns can settle while no frame is drawn, and the next frame shows the last of them.
#[test]
fn steps_that_no_frame_showed_reach_the_next_one() {
    // Nothing of the box but its paint follows the dial.
    let source = r#"component App:
  action pick(value: number):
    setDial("hue", value)
  view:
    column background-color="surface.page" testId="page":
      input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue" testId="hue"
"#;
    let plan = compile(source);
    for steps in [1, 2, 3, 64] {
        let mut app = Shown::open(&plan);
        let node = app.node("hue");
        for hue in 1..=steps {
            let text = hue.to_string();
            assert_eq!(app.engine.post(Event::Text { node, text }), Verdict::Queued);
            assert_eq!(app.engine.run(), Verdict::Accepted);
        }
        app.take();
        assert_eq!(app.background("page"), at("page", steps.into()), "{steps}");
    }
}

/// A look belongs to the element's own block where another one names the element too, and a step
/// reads no box for a token whose name only begins with that of one that follows the dial.
#[test]
fn a_step_reads_the_look_that_an_element_shows() {
    let design = format!("{}  surface.bar.edge = #112233\n", design("runtime"));
    let source = r##"component App:
  action pick(value: number):
    setDial("hue", value)
  view:
    column background-color="surface.bar" testId="page":
      column testId="card":
        :hover:
          color="surface.page"
          #inner:
            color="#445566"
        column id="inner":
          :hover:
            background-color="surface.bar.edge"
          text "Text" testId="text"
      for row in range(10) key=row:
        column height=9:
          :hover:
            background-color="surface.bar.edge"
      button "120" press=pick(120) testId="120"
"##;
    let mut app = Shown::open(&super::modes::compile(&design, source));
    let [card, text] = ["card", "text"].map(|id| app.node(id));
    assert!(app.press("120"));
    for node in [card, text] {
        let look = app.scene.row::<exact_scene::HoverFeedback>(node).unwrap().0;
        assert_eq!([look.ink_light, look.ink_dark], at("page", 120.), "{node}");
    }
    #[cfg(debug_assertions)]
    {
        let (rows, ..) = app.engine.work().unwrap();
        assert_eq!(
            rows.delta_row_reads, 4,
            "the page, the card and what is in it"
        );
    }
}

/// The colour of a run inside a paragraph changes nothing that a measurement reads.
#[test]
fn a_step_measures_no_paragraph_with_a_coloured_run() {
    let source = r##"component App:
  action pick(value: number):
    setDial("hue", value)
  view:
    column:
      text color="surface.page":
        text "Plain "
        text "tinted" color="surface.bar" testId="run"
        text " fixed" color="#123456"
      button "120" press=pick(120) testId="120"
"##;
    let mut app = Shown::open(&compile(source));
    assert!(app.press("120"));
    let (_, work, _) = app.engine.work().unwrap();
    assert_eq!((work.host_measurements, work.nodes_measured), (0, 0));
    assert_eq!(ink(&mut app, "run"), at("fill", 120.));
}

/// A design that differs only in formulas with the same colour at the default is a new design:
/// the open app keeps its hue and shows the new colour there.
#[cfg(feature = "development")]
#[test]
fn an_edited_formula_shows_at_the_hue_that_is_open() {
    let source = r#"component App:
  action pick(value: number):
    setDial("hue", value)
  view:
    column background-color="surface.page" testId="page" height=9:
      column background-color="light-dark(surface.bar, #ffffff)" testId="bar" height=9
      button "120" press=pick(120) testId="120"
"#;
    // The lobe is 0 at the default, 295, and at its peak at 120.
    let lobe = "oklch(0.17 calc(0.015 + 0.05 * max(0, cos((hue - 120) * 1deg))) hue)";
    let edited = design("runtime").replace("oklch(0.17 0.015 hue)", lobe);
    assert_ne!(edited, design("runtime"));
    let [first, next] =
        [design("runtime"), edited].map(|design| super::modes::compile(&design, source));
    let mut app = Shown::open(&first);
    assert!(app.press("120"));
    let bar = app.background("bar");
    app.engine.replace_design_plan(&next.encode()).unwrap();
    assert!(app.take().is_some());
    let dark = Formula {
        c0: 0.015 + 0.05,
        ..formulas("page")[1]
    };
    let shown = [at("page", 120.)[0], dark.at(120.).srgb8().packed()];
    assert_eq!(app.background("page"), shown);
    assert_eq!(app.background("bar"), bar);
    // A colour that stops following the dial, and one that starts to.
    let still = super::modes::compile(&design("runtime").replace(PAGE, "#112233"), source);
    app.engine.replace_design_plan(&still.encode()).unwrap();
    assert!(app.take().is_some());
    assert_eq!(app.background("page"), [0x112233ff; 2]);
    app.engine.replace_design_plan(&first.encode()).unwrap();
    assert!(app.take().is_some());
    assert_eq!(app.background("page"), at("page", 120.));
}
