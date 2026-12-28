//! A step of a dial recolours what Android holds, and nothing else crosses the wire (LLP 1172.020).
#![cfg(all(
    exact_native,
    exact_android_canvas,
    exact_android_slider,
    exact_canvas_images,
    exact_caret_color,
    exact_dialogs,
    exact_gradients,
    exact_vectors
))]

mod wire;

use exact_android::vectors::{decode_vector_tail, VectorTailRow, VECTOR_TAIL_MAGIC};
use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, DEFAULT_VIEWPORT};
use exact_plan::Plan;
use exact_scene::NativeEvent;
use std::collections::BTreeMap;
use wire::gradients::GradientTailRow;

fn design(hue: u32) -> String {
    format!(
        "forma dials

dials
  hue: number = {hue}  in 0..360  step=1  runtime persist

theme
  surface.page = light-dark(oklch(0.985 0.005 hue), oklch(0.17 0.015 hue))
  brand.fill = light-dark(oklch(0.54 calc(0.11 + 0.1 * pow(max(0, cos((hue - 295) * 1deg)), 3)) hue), oklch(0.8 0.15 hue))
  AccentColor = light-dark(oklch(0.565 0.15 hue), oklch(0.8 0.15 hue))
"
    )
}

/// Each place where Android holds a colour, under a test id of its own.
const PLACES: &str = r##"component App:
  state name = ""
  action pick(value: number):
    setDial("hue", value)
  action type(value: string):
    name = value
  action clear:
    name = ""
  view:
    column viewport-fit="cover" width="100%" height="100%" background-color="surface.page" color="brand.fill" testId="page":
      input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue" testId="hue"
      text "Inherited" testId="inherited"
      text "Own" color="surface.page" testId="own"
      text testId="paragraph":
        text "Plain " testId="plain"
        text "tinted" color="surface.page" background-color="brand.fill" testId="run"
      column border="1px solid brand.fill" box-shadow="0 1px 2px brand.fill" height=9 testId="edge"
      view width=40 height=9 background-image="linear-gradient(to right, surface.page, brand.fill)" testId="gradient"
      svg width=24 height=24 viewBox="0 0 24 24" testId="current":
        path d="M4 12 L20 12" stroke="currentColor" stroke-width=2
      svg width=24 height=24 viewBox="0 0 24 24" testId="drawing":
        path d="M4 4 L20 4 L20 20 Z" fill="brand.fill" stroke="surface.page" stroke-width=2
      image "symbol:search" width=13 height=13 color="brand.fill" aria-hidden=true testId="symbol"
      input value=name input=type color="brand.fill" background-color="surface.page" border="1px solid brand.fill" caret-color="brand.fill" placeholder="Name" aria-label="Name" testId="field":
        ::placeholder:
          color="brand.fill"
      button press=clear background-color="brand.fill" testId="button":
        :hover:
          background-color="surface.page"
          color="brand.fill"
        :active:
          background-color="surface.page"
        text "Press" color="surface.page" testId="label"
      button "Open" commandfor="sheet" command="show-modal" testId="open"
      column background-color="#123456" height=9 testId="literal"
      dialog id="sheet" aria-label="Sheet" background-color="surface.page" testId="sheet":
        text "Inside" color="brand.fill" testId="inside"
        input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue here" testId="hue-here"
"##;

/// What takes the accent: the controls that Android draws, and each paint in a role of it.
const ACCENTS: &str = r##"component App:
  state on = true
  action pick(value: number):
    setDial("hue", value)
  action flip(value: bool):
    on = value
  view:
    column testId="page":
      input type="range" min=0 max=360 step=1 value=dial("hue") input=pick aria-label="Hue" testId="hue"
      input type="checkbox" switch checked=on change=flip aria-label="Switch" testId="switch"
      button "Go" buttonStyle="bordered-prominent" press=pick(100) testId="go"
      input value="Entry" aria-label="Entry" caret-color="AccentColor" testId="field"
      text "Words" color="AccentColor" testId="words"
      text "Linked" color="LinkText" testId="linked"
      link "Link" href="https://example.com" testId="link"
      column background-color="AccentColor" testId="fill":
        text "On" color="AccentColorText" testId="on"
      column border="1px solid AccentColor" height=9 testId="edge"
      column accent-color="#cc4411":
        input type="checkbox" switch checked=on change=flip aria-label="Own" testId="own"
        column background-color="AccentColor" height=9 testId="own-fill"
        column accent-color="auto":
          input type="checkbox" switch checked=on change=flip aria-label="Auto" testId="auto"
          column background-color="AccentColor" height=9 testId="auto-fill"
"##;

fn compile(design: &str, source: &str) -> Plan {
    let app = tempfile::tempdir().unwrap();
    std::fs::write(app.path().join("app.forma"), design).unwrap();
    let entry = app.path().join("app.contract");
    std::fs::write(&entry, source).unwrap();
    let checked = contract::compile_path_for_build(&entry, Default::default(), Some("android"));
    checked.unwrap().compiled.0.unwrap().0
}

struct Page {
    session: Session,
    mirror: wire::Mirror,
    gradients: BTreeMap<u32, GradientTailRow>,
    vectors: BTreeMap<u32, VectorTailRow>,
    /// The ids of the nodes, the gradients and the drawings that the last change sent.
    sent: Vec<u32>,
    now: u64,
}

impl Page {
    fn open(hue: u32, dark: bool) -> Self {
        Self::of(PLACES, hue, dark)
    }

    fn of(source: &str, hue: u32, dark: bool) -> Self {
        let plan = compile(&design(hue), source).encode();
        let insets = SafeAreaInsets {
            top: 48.,
            bottom: 24.,
            ..Default::default()
        };
        let session = Session::boot(&plan, 1, DEFAULT_VIEWPORT, insets, FixedMeasure).unwrap();
        let mut page = Self {
            session,
            mirror: Default::default(),
            gradients: Default::default(),
            vectors: Default::default(),
            sent: Vec::new(),
            now: 0,
        };
        page.session.set_dark(dark);
        page.receive();
        page
    }

    fn receive(&mut self) {
        self.sent.clear();
        while let Some(delta) = self.session.take_and_acknowledge_delta() {
            self.mirror.gradients = None;
            self.sent.extend(self.mirror.apply(&delta).masks.keys());
            if let Some(tail) = self.mirror.gradients.take() {
                self.sent.extend(tail.upserts.iter().map(|row| row.node));
                let rows = tail.upserts.into_iter().map(|row| (row.node, row));
                self.gradients.extend(rows);
            }
            let magic = VECTOR_TAIL_MAGIC.to_le_bytes();
            let at = delta.windows(4).rposition(|word| word == magic);
            if let Some(tail) = at.and_then(|at| decode_vector_tail(&delta[at..])) {
                self.sent.extend(tail.upserts.iter().map(|row| row.node));
                let rows = tail.upserts.into_iter().map(|row| (row.node, row));
                self.vectors.extend(rows);
            }
        }
    }

    fn id(&self, name: &str) -> u32 {
        self.mirror.any_by_test_id(name)[0]
    }

    fn node(&self, name: &str) -> &wire::Node {
        &self.mirror.nodes[&self.id(name)]
    }

    fn slide(&mut self, slider: &str, hue: u32) {
        let (id, generation) = (self.id(slider), self.node(slider).generation);
        self.now += 1;
        let (revision, kind) = (self.mirror.revision, NativeEvent::ControlInput as u32);
        let session = &mut self.session;
        assert!(session.native_event(revision, id, generation, kind, hue.to_string(), self.now));
        self.receive();
    }

    fn open_sheet(&mut self) {
        let (id, generation) = (self.id("open"), self.node("open").generation);
        self.now += 1;
        let revision = self.mirror.revision;
        assert!(self.session.press(revision, id, generation, self.now));
        self.receive();
    }

    /// What Android holds, without the revision.
    fn held(&self) -> BTreeMap<String, String> {
        let nodes = self.mirror.nodes.iter();
        let mut held: BTreeMap<_, _> = nodes
            .map(|(id, node)| (format!("node {id} {}", node.test_id), format!("{node:#?}")))
            .collect();
        let gradients = self.gradients.iter();
        held.extend(gradients.map(|(id, row)| (format!("gradient {id}"), format!("{row:?}"))));
        let vectors = self.vectors.iter();
        held.extend(vectors.map(|(id, row)| (format!("vector {id}"), format!("{row:?}"))));
        held
    }
}

fn same(page: &Page, twin: &Page) {
    let (page, twin) = (page.held(), twin.held());
    assert!(page.keys().eq(twin.keys()));
    for (name, held) in &page {
        assert_eq!(*held, twin[name], "{name}");
    }
}

/// The page and the fill in light and in dark, at 295 and at 120, in ARGB. Every architecture gives
/// these bits.
const COLOURS: [[[u32; 2]; 2]; 2] = [
    [[0xfffaf9fd, 0xff7c47d9], [0xff100e15, 0xffc5a9ff]],
    [[0xfff9fbf7, 0xff677823], [0xff0e1009, 0xffb2cb52]],
];

#[test]
fn every_place_has_the_colours_of_an_app_that_starts_at_the_value() {
    for dark in [false, true] {
        let mut page = Page::open(295, dark);
        let twin = Page::open(120, dark);
        for (hue, colours) in [(295, COLOURS[0]), (120, COLOURS[1])] {
            page.slide("hue", hue);
            let [surface, fill] = colours[usize::from(dark)];
            let node = |name| page.node(name);
            let at = format!("{hue}, dark {dark}");
            assert!(
                page.session.viewport_cover(),
                "the canvas stops at the safe area"
            );
            let window = [0., 0., DEFAULT_VIEWPORT.width, DEFAULT_VIEWPORT.height];
            assert_eq!(node("page").frame, window, "{at}");
            assert_eq!(node("page").background, surface, "{at}");
            assert_eq!(node("inherited").text_color, fill, "{at}");
            assert_eq!(node("own").text_color, surface, "{at}");
            let run = node("run");
            assert_eq!([run.text_color, run.background], [surface, fill], "{at}");
            assert_eq!(node("edge").border_colors, [fill; 4], "{at}");
            assert_eq!(node("edge").shadows[0].2, fill, "{at}");
            let stops = &page.gradients[&page.id("gradient")].stops;
            let ends = [stops[0].1, stops[stops.len() - 1].1];
            assert_eq!(ends, [surface, fill], "{at}");
            assert_eq!(page.vectors[&page.id("current")].current_argb, fill, "{at}");
            // The drawing's own row comes before its path's.
            let drawing = &page.vectors[&page.id("drawing")].overrides[1];
            assert_eq!(
                [drawing.fill_argb, drawing.stroke_argb],
                [fill, surface],
                "{at}"
            );
            assert_eq!(node("symbol").text_color, fill, "{at}");
            let field = node("field");
            assert_eq!(
                [field.text_color, field.background],
                [fill, surface],
                "{at}"
            );
            assert_eq!(field.border_colors, [fill; 4], "{at}");
            assert_eq!(field.caret_color, Some(fill), "{at}");
            assert_eq!(field.field_hints.unwrap().placeholder_color, fill, "{at}");
            assert_eq!(node("button").background, fill, "{at}");
            assert_eq!(node("button").press.unwrap().2, surface, "{at}");
            let hover = node("button").hover.unwrap().3;
            assert_eq!([hover[0], hover[5]], [surface, fill], "{at}");
            assert_eq!(node("label").text_color, surface, "{at}");
        }
        same(&page, &twin);
    }
}

/// The accent in light and in dark, at 295 and at 120.
const ACCENT: [[u32; 2]; 2] = [[0xff7e60c3, 0xffc5a9ff], [0xff6c8100, 0xffb2cb52]];

#[test]
fn every_control_and_paint_in_the_accent_follows_the_dial() {
    for dark in [false, true] {
        let mut page = Page::of(ACCENTS, 295, dark);
        let twin = Page::of(ACCENTS, 120, dark);
        for (hue, accents) in [(295, ACCENT[0]), (120, ACCENT[1])] {
            page.slide("hue", hue);
            let accent = accents[usize::from(dark)];
            let at = format!("{hue}, dark {dark}");
            for name in ["hue", "switch", "auto"] {
                assert_eq!(page.node(name).text_color, accent, "{name} {at}");
            }
            assert_eq!(page.node("own").text_color, 0xffcc4411, "{at}");
            assert_eq!(page.node("go").background, accent, "{at}");
            assert_eq!(page.node("field").caret_color, Some(accent), "{at}");
            for name in ["words", "linked"] {
                assert_eq!(page.node(name).text_color, accent, "{name} {at}");
            }
            let label = page.node("link").children[0];
            assert_eq!(page.mirror.nodes[&label].text_color, accent, "{at}");
            for name in ["fill", "auto-fill"] {
                assert_eq!(page.node(name).background, accent, "{name} {at}");
            }
            assert_eq!(page.node("own-fill").background, 0xffcc4411, "{at}");
            assert_eq!(page.node("edge").border_colors, [accent; 4], "{at}");
        }
        same(&page, &twin);
        // The two inks change places between these hues in light. The dark accent is light.
        for (hue, light) in [(100, 0xff000000), (270, 0xffffffff)] {
            page.slide("hue", hue);
            let ink = if dark { 0xff000000 } else { light };
            assert_eq!(page.node("on").text_color, ink, "{hue}, dark {dark}");
        }
    }
}

#[test]
fn an_open_dialog_follows_the_dial() {
    let [mut page, mut twin] = [295, 120].map(|hue| Page::open(hue, false));
    page.open_sheet();
    twin.open_sheet();
    page.slide("hue-here", 120);
    let [surface, fill] = COLOURS[1][0];
    assert_eq!(page.node("sheet").background, surface);
    assert_eq!(page.node("inside").text_color, fill);
    same(&page, &twin);
}

#[test]
fn a_step_sends_the_boxes_that_read_the_dial_and_no_other() {
    let mut page = Page::open(295, false);
    page.slide("hue", 120);
    let mut sent = page.sent.clone();
    sent.sort_unstable();
    sent.dedup();
    let names = sent.iter().map(|id| &*page.mirror.nodes[id].test_id);
    let names = names.collect::<Vec<_>>().join(" ");
    let readers = "page hue inherited own paragraph plain run edge gradient current drawing \
                   symbol field button label sheet inside hue-here";
    assert_eq!(names, readers);
    page.slide("hue", 120);
    assert!(page.sent.is_empty(), "the dial has the value already");
}

#[cfg(all(exact_inline_atoms, not(exact_core_product)))]
#[test]
fn a_dynamic_host_refuses_an_atom_that_cannot_follow_the_dial() {
    let source = r#"atom chip link="chip:" color="brand.fill"
component App:
  view:
    text "[A](chip:a)" markup="markdown" atoms="chip" atomFaces=[]
"#;
    let plan = compile(&design(295), source).encode();
    let result = Session::boot(
        &plan,
        1,
        DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    );
    let error = result.err().expect("the host accepted a fixed atom paint");
    assert!(error.contains("`brand.fill` follows a dial"), "{error}");
}
