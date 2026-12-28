//! A text is measured and published in the language of the nearest `lang`.
use super::super::{find, host, present, VIEWPORT};
use exact_core_engine::CoreEngine;
use exact_engine_api::{Engine, Event, Metrics, StyledPlatform, Verdict};
use exact_scene::Snapshot;
use std::{cell::RefCell, rc::Rc};

/// A text that is as wide as its runs' tags are long, and keeps what it was asked.
struct Tags(Rc<RefCell<Vec<String>>>);
impl StyledPlatform for Tags {
    fn measure(&self, r: &exact_scene::text::Measurement<'_>) -> Metrics {
        let tags = r.runs.iter().map(|run| run.style.language.tag());
        let width = tags.map(|tag| 10. + tag.len() as f32).sum();
        let text: String = r.runs.iter().map(|run| &*run.text).collect();
        self.0.borrow_mut().push(text);
        Metrics::new(width, 20., 15.)
    }
}

const PAGE: &str = r#"component App:
  state tag = "ja"
  state long = false
  action chinese:
    tag = "zh-Hans"
  action empty:
    tag = ""
  action turn:
    long = !long
  view:
    column align-items="flex-start":
      button "Chinese" testId="chinese" press=chinese
      button "Empty" testId="empty" press=empty
      button "Turn" testId="turn" press=turn
      column lang="ko" align-items="flex-start":
        column lang=tag align-items="flex-start":
          text "骨" testId="near"
          text testId="paragraph":
            text "骨" testId="first"
            text "直" lang="zh-Hant" testId="second"
          text (long ? "骨骨" : "骨") lang="" testId="cleared"
        text "刃" testId="far"
      text "Beside" testId="beside"
"#;

struct Page {
    engine: CoreEngine,
    scene: Snapshot,
    asked: Rc<RefCell<Vec<String>>>,
}

impl Page {
    fn open(source: &str) -> Self {
        Self::with_buttons(source, false)
    }

    /// Open a page whose native buttons are as wide as their captions, or not.
    fn with_buttons(source: &str, native: bool) -> Self {
        let plan = contract::compile(source).unwrap();
        let asked = Rc::default();
        let mut inputs = host(VIEWPORT);
        inputs.platform = Box::new(Tags(Rc::clone(&asked)));
        let mut engine = CoreEngine::new(&plan, 1, inputs).unwrap();
        engine.set_native_button_sizing(native);
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        present(&mut engine, &mut scene);
        Self {
            engine,
            scene,
            asked,
        }
    }

    fn press(&mut self, id: &str) {
        self.asked.borrow_mut().clear();
        let node = find(&mut self.engine, id).unwrap();
        assert_eq!(self.engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(self.engine.run(), Verdict::Accepted);
        present(&mut self.engine, &mut self.scene);
    }

    /// The published tag and the measured width of a text.
    fn text(&mut self, id: &str) -> (&str, f32) {
        let node = find(&mut self.engine, id).unwrap();
        let row = self.scene.row::<exact_scene::TextLanguage>(node);
        (
            row.map_or("", |(_, tag)| tag),
            self.scene.item(node).unwrap().node.width,
        )
    }

    fn asked(&self, text: &str) -> bool {
        self.asked.borrow().iter().any(|asked| asked == text)
    }
}

#[test]
fn a_text_follows_the_nearest_language_and_no_other_text_changes() {
    let mut page = Page::open(PAGE);
    for (press, near) in [
        ("", "ja"),
        ("chinese", "zh-Hans"),
        // An empty tag stops the outer language here.
        ("empty", ""),
        ("chinese", "zh-Hans"),
    ] {
        if !press.is_empty() {
            page.press(press);
            assert!(page.asked("骨"), "{press} keeps an old measurement");
            assert!(!page.asked("Beside") && !page.asked("刃"), "{press}");
        }
        let width = 10. + near.len() as f32;
        assert_eq!(page.text("near"), (near, width), "after {press:?}");
        assert_eq!(page.text("first").0, near, "after {press:?}");
        assert_eq!(page.text("second").0, "zh-Hant");
        assert_eq!(page.text("paragraph").1, width + 17., "after {press:?}");
        assert_eq!(page.text("cleared"), ("", 10.));
        assert_eq!(page.text("far"), ("ko", 12.));
        assert_eq!(page.text("beside"), ("", 10.));
    }
    page.press("turn");
    assert_eq!(page.text("cleared"), ("", 10.));
    assert!(!page.asked("骨"));
}

#[test]
fn a_new_text_starts_without_the_language_of_the_one_it_replaces() {
    let mut page = Page::open(
        r#"component App:
  state japanese = true
  action swap:
    japanese = !japanese
  view:
    column align-items="flex-start":
      button "Swap" testId="swap" press=swap
      if japanese:
        text "骨" lang="ja" testId="shown"
      else:
        text "骨" testId="shown"
"#,
    );
    for tag in ["ja", "", "ja"] {
        assert_eq!(page.text("shown"), (tag, 10. + tag.len() as f32));
        page.press("swap");
    }
}

/// A caption with a `lang` of its own makes its button a box around a text.
#[test]
fn a_button_is_measured_in_the_language_its_caption_is_drawn_in() {
    let mut page = Page::with_buttons(
        r#"component App:
  state tag = "zh-Hans"
  action clear:
    tag = ""
  view:
    column lang="ko" align-items="flex-start":
      button "骨" press=clear lang=tag testId="own"
      button "骨" press=clear testId="around"
      button press=clear testId="box":
        text "骨" lang=tag testId="caption"
"#,
        true,
    );
    let edges = page.text("around").1 - 12.;
    for (press, tag) in [(false, "zh-Hans"), (true, "")] {
        if press {
            page.press("own");
        }
        let width = 10. + tag.len() as f32;
        assert_eq!(page.text("own").1, edges + width);
        assert_eq!(page.text("caption"), (tag, width));
    }
}

#[test]
fn a_field_publishes_the_language_of_its_text_and_its_name() {
    let mut page = Page::open(
        r#"component App:
  state draft = "骨"
  view:
    column lang="ja" align-items="flex-start":
      input value=draft lang="" aria-label="Title" testId="cleared"
      input value=draft aria-label="Draft" testId="field"
      text "骨" testId="text"
"#,
    );
    assert_eq!(page.text("cleared").0, "");
    assert_eq!(page.text("field").0, "ja");
    assert_eq!(page.text("text").0, "ja");
}
