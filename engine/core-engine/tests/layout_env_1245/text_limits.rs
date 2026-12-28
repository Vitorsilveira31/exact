use super::*;
use exact_engine_api::Event;

/// The body of each text size category, from the largest one that is not an accessibility size.
const READERS: [f32; 6] = [17., 23., 28., 53., 21., 17.];
const XXX_LARGE: f32 = 23.;

/// Every source of a size, below a page with a size of its own and beside a control outside.
const PLAYER: &str = r#"type Media = { accessibilityTextSize: bool }
component App:
  resource media = exactViewport() as shape Media
  state most = "xxx-large"
  state inner = false
  action free:
    most = most == "none" ? "xxx-large" : "none"
  action nest:
    inner = !inner
  view:
    column width=600 align-items="flex-start" font="-exact-title3":
      button "Free" testId="free" press=free appearance="auto"
      button "Nest" testId="nest" press=nest appearance="auto"
      text (media.accessibilityTextSize ? "large" : "standard") testId="reader"
      column testId="player" width=600 align-items="flex-start" -exact-max-text-size=most:
        text "Inherited" testId="inherited"
        text "0:42" testId="time" font="-exact-caption1"
        text "Room" testId="rem" font-size="1.5rem" line-height="2rem" padding="0.5rem"
        text "Fixed" testId="px" font-size=30
        column font-size="0.5em" width="calc(10rem + 1px)" height="2rem" testId="calc":
          text "Relative" testId="em"
        button "1x" testId="speed" appearance="auto"
        button "Pill" testId="pill" appearance="auto" -exact-control-size="large"
        input value="Name" aria-label="Name" testId="name" width=200
        column -exact-max-text-size=(inner ? "small" : "accessibility-3") testId="nested":
          text "Nested" testId="deep" font="-exact-body"
          if inner:
            text "New" testId="late" font="-exact-footnote"
"#;
const INSIDE: [&str; 9] = [
    "inherited",
    "time",
    "rem",
    "px",
    "calc",
    "em",
    "speed",
    "pill",
    "name",
];

struct Page {
    engine: CoreEngine,
    scene: Snapshot,
    sample: ViewportSample,
}

impl Page {
    fn open(plan: &Plan, font: f32) -> Self {
        let mut sample = sample_at(700., 900.);
        sample.font = font;
        let mut engine = grouped::uikit(plan, host(sample.viewport()));
        engine.open("/").unwrap();
        let mut page = Self {
            engine,
            scene: Snapshot::default(),
            sample,
        };
        page.sync();
        page
    }
    fn sync(&mut self) {
        sync_snapshot(&mut self.engine, &mut self.scene);
    }
    fn read_at(&mut self, font: f32) {
        self.sample.font = font;
        assert_eq!(
            self.engine.resize(self.sample.viewport()),
            Verdict::Accepted
        );
        self.sync();
    }
    fn press(&mut self, id: &str) {
        let node = node_id(&mut self.engine, id);
        assert_eq!(self.engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(self.engine.run(), Verdict::Accepted);
        self.sync();
    }
    /// The size of the box and the size its text is drawn with.
    fn look(&mut self, id: &str) -> ([f32; 2], f32) {
        let node = node_id(&mut self.engine, id);
        let (_, _, w, h) = node_frame(&mut self.engine, &self.scene, id);
        let own = self.scene.row::<exact_scene::Font>(node);
        let own = own.map(|row| row.0.size);
        let body = self.sample.font.min(self.limit(id).unwrap_or(f32::MAX));
        // A box draws no text.
        let drawn = if id == "calc" {
            0.
        } else {
            own.unwrap_or(body)
        };
        ([w, h], drawn)
    }
    /// The body of the category that the platform limits a control to.
    fn limit(&mut self, id: &str) -> Option<f32> {
        let node = node_id(&mut self.engine, id);
        let row = self.scene.row::<exact_scene::TextSizeLimit>(node)?;
        Some(exact_schema::TEXT_STYLE_BODIES[row.0.category as usize])
    }
}

/// A group at a limit looks as the whole page does for a reader at that size, also where its
/// texts have no size of their own.
#[test]
fn a_limited_group_looks_as_it_does_for_a_reader_at_the_limit() {
    looks_as_at_the_limit(PLAYER);
    looks_as_at_the_limit(&PLAYER.replace(" font=\"-exact-title3\"", ""));
}

fn looks_as_at_the_limit(source: &str) {
    let plan = compile(source);
    let free = compile(&source.replace("state most = \"xxx-large\"", "state most = \"none\""));
    let mut page = Page::open(&plan, READERS[0]);
    for reader in READERS {
        page.read_at(reader);
        for limited in [true, false, true] {
            let inside = if limited {
                reader.min(XXX_LARGE)
            } else {
                reader
            };
            let mut same = Page::open(&free, inside);
            for id in INSIDE {
                assert_eq!(
                    page.look(id),
                    same.look(id),
                    "{id} at {reader}, limited: {limited}"
                );
            }
            let mut outside = Page::open(&free, reader);
            for id in ["free", "reader"] {
                assert_eq!(page.look(id), outside.look(id), "{id} at {reader}");
                assert_eq!(page.limit(id), None);
            }
            assert_eq!(
                node_text(&mut page.engine, &page.scene, "reader"),
                if reader >= 28. { "large" } else { "standard" }
            );
            for id in ["speed", "pill", "name"] {
                assert_eq!(page.limit(id), limited.then_some(XXX_LARGE), "{id}");
            }
            page.press("free");
        }
        page.press("free");
    }
}

#[test]
fn an_inner_limit_only_lowers_the_outer_one() {
    let plan = compile(PLAYER);
    let mut page = Page::open(&plan, 53.);
    let body = |page: &mut Page| page.look("deep").1;
    assert_eq!(body(&mut page), XXX_LARGE);
    page.press("nest");
    assert_eq!(body(&mut page), 15.);
    assert_eq!(page.look("late").1, 12.);
    page.press("free");
    assert_eq!(body(&mut page), 15.);
    page.press("nest");
    assert_eq!(body(&mut page), 40.);
    page.press("free");
    assert_eq!(body(&mut page), XXX_LARGE);
}
