//! What is selected in the paragraphs of a window: how the app hears it, and how it clears it.
use super::*;
use exact_linux_api::{describe, encode, Provider};
#[cfg(all(feature = "commands", feature = "context-menus"))]
use {
    gtk4::{Label, ScrolledWindow},
    layers::tests::{in_window, labelled},
    std::time::Duration,
};

#[cfg(feature = "commands")]
const READER: &str = r#"component Reader:
  state heard = "nothing yet"
  action remember(e: Selection):
    heard = `${e.text}|${e.start}-${e.end}|${e.rects.length}`
  action clear:
    removeAllRanges()
  view:
    column width=300 height=200:
      text "Say 😀 to the reader." user-select="text" selectionchange=remember testId="body"
      text "Another paragraph." user-select="text" selectionchange=remember
      text "A quiet paragraph." user-select="text"
      button "Clear" press=clear testId="clear"
      text heard testId="heard"
"#;

#[test]
fn seeded_a_selection_requires_a_presenter_that_reports_it() {
    let root = tempfile::tempdir().unwrap();
    let app = |action: &str, attributes: &str| {
        let source = format!(
            "component App:\n  state held = \"\"\n  action act:\n    {action}\n  view:\n    column:\n      button \"Act\" press=act\n      text \"Words\" user-select=\"text\" {attributes}\n"
        );
        let plan = contract::compile(&source).unwrap();
        let app = describe(root.path(), &plan, false).unwrap();
        let bytes = encode(&app, &plan).unwrap();
        let marked = bytes.windows(10).any(|w| w == b"-selection");
        (app.provider(&plan), marked)
    };
    let set = "held = \"yes\"";
    assert_eq!(app(set, ""), (Provider::Plain, false));
    let commands = (Provider::Commands, true);
    assert_eq!(app(set, "selectionchange=act"), commands);
    assert_eq!(app("removeAllRanges()", ""), commands);
}

#[cfg(feature = "commands")]
#[test]
fn seeded_a_paragraph_reports_its_selection_and_an_action_clears_it() {
    let plan = contract::compile(READER).unwrap();
    let policy = commands::Policy::read(&plan);
    let mut links = exact_core_link::dynamic_window(exact_core_plan::StyleColumn::Neutral, true);
    links.native = Some(&exact_core_plan::native_tables::NativeTables::GTK);
    let host: Host = Host::boot_product(plan, "/", (), (), (320, 200), links).unwrap();
    let [body, clear] = ["body", "clear"].map(|id| target(&host, id));
    let replaced = Target {
        generation: body.generation + 1,
        ..body
    };
    let select = |target, text: &str, start, lines: &[[f32; 4]]| {
        let selection = exact_engine_api::TextSelection {
            text: text.into(),
            start,
            lines: lines.to_vec(),
        };
        Action::Select(target, Box::new(selection))
    };
    let line = [4., 0., 20., 16.];
    let frames = replies_with::<true>(
        host,
        [
            Action::Presented(1),
            select(body, "😀 to", 4, &[line, line]),
            Action::Presented(2),
            select(replaced, "gone", 0, &[line]),
            Action::Press(clear),
            Action::Presented(3),
            select(body, "", 0, &[]),
            Action::Presented(4),
            Action::End,
        ],
        Options {
            commands: Some(policy),
            ..Default::default()
        },
    );
    let heard = |frame: &Frame| {
        let mut controls = frame.controls.iter();
        let text = controls.find(|c| c.meta.test_id.as_deref() == Some("heard"));
        text.unwrap().title.clone()
    };
    let hears = |id| {
        let mut controls = frames[0].controls.iter();
        let c = controls.find(|c| c.target == id).unwrap();
        c.meta.hears_selection
    };
    assert!(hears(body) && !hears(clear));
    let shown: Vec<_> = frames.iter().map(|f| (heard(f), f.unselect)).collect();
    let after = |text: &str, unselect| (text.to_owned(), unselect);
    assert_eq!(
        shown,
        [
            after("nothing yet", false),
            after("😀 to|4-9|2", false),
            after("😀 to|4-9|2", true),
            after("|0-0|0", false),
        ]
    );
}

/// A reader app in a window.
#[cfg(all(feature = "commands", feature = "context-menus"))]
struct Reader(Window);

#[cfg(all(feature = "commands", feature = "context-menus"))]
impl Reader {
    async fn opened() -> Self {
        loop {
            glib::timeout_future(Duration::from_millis(20)).await;
            let window = Window::list_toplevels().pop().and_downcast::<Window>();
            // Only an active window can own the primary selection.
            if let Some(window) = window.filter(|w| w.is_active()) {
                let reader = Self(window);
                reader.shows("nothing yet").await;
                return reader;
            }
        }
    }

    fn label(&self, text: &str) -> Label {
        let label = labelled(self.0.upcast_ref(), text);
        label.and_downcast().unwrap()
    }

    fn press(&self, button: &str) {
        assert!(self.label(button).parent().unwrap().activate());
    }

    async fn shows(&self, text: &str) {
        let shown = || labelled(self.0.upcast_ref(), text).is_some();
        self.until(shown, text).await;
    }

    async fn until(&self, done: impl Fn() -> bool, what: &str) {
        for _ in 0..250 {
            if done() {
                return;
            }
            glib::timeout_future(Duration::from_millis(20)).await;
        }
        panic!("the window does not show {what}");
    }

    async fn settle(&self) {
        glib::timeout_future(Duration::from_millis(200)).await;
    }
}

/// The app hears a selection that it did not ask about, and its own update leaves the selection.
#[cfg(all(feature = "commands", feature = "context-menus"))]
#[test]
#[ignore = "requires a GTK display"]
fn seeded_the_window_reports_a_selection_and_clears_it() {
    let use_reader = async {
        let reader = Reader::opened().await;
        let body = reader.label("Say 😀 to the reader.");
        body.select_region(4, 8);
        reader.shows("😀 to|4-9|1").await;
        reader.settle().await;
        assert_eq!(body.selection_bounds(), Some((4, 8)));
        reader.press("Clear");
        reader.shows("|0-0|0").await;
        assert_eq!(body.selection_bounds(), None);
        // A selection that moves up ends with its words, not with the paragraph it left.
        reader.label("Another paragraph.").select_region(0, 7);
        reader.shows("Another|0-7|1").await;
        body.select_region(0, 3);
        reader.shows("Say|0-3|1").await;
        reader.settle().await;
        reader.label("Say|0-3|1");
        // A paragraph that reports nothing is cleared too.
        let other = reader.label("A quiet paragraph.");
        other.select_region(0, 7);
        reader.press("Clear");
        let cleared = || other.selection_bounds().is_none();
        reader.until(cleared, "the quiet paragraph cleared").await;
        reader.0.close();
    };
    in_window(
        "worker::tests::text_selection::seeded_the_window_reports_a_selection_and_clears_it",
        contract::compile(READER).unwrap(),
        use_reader,
    );
}

/// The window draws nothing of a paragraph that is scrolled away.
#[cfg(all(feature = "commands", feature = "context-menus"))]
#[test]
#[ignore = "requires a GTK display"]
fn seeded_the_window_reports_a_selection_that_clears_out_of_view() {
    const DOCUMENT: &str = r#"component Reader:
  state body = "The first document."
  state heard = "nothing yet"
  action remember(e: Selection):
    heard = `${e.text}|${e.start}-${e.end}|${e.rects.length}`
  action open:
    body = body == "The first document." ? "Now another document." : "The third document."
  action clear:
    removeAllRanges()
  view:
    column width=300 height=200:
      scroll height=60:
        column:
          text body user-select="text" selectionchange=remember
          column height=600
      button "Open" press=open
      button "Clear" press=clear
      text heard
"#;
    let use_reader = async {
        let reader = Reader::opened().await;
        let body = reader.label("The first document.");
        let page = body.ancestor(ScrolledWindow::static_type());
        let page = page.and_downcast::<ScrolledWindow>().unwrap();
        let place = page.vadjustment();
        for button in ["Clear", "Open"] {
            body.select_region(4, 9);
            reader.shows("first|4-9|1").await;
            place.set_value(400.);
            reader.settle().await;
            let top = body.compute_bounds(&page).unwrap().y();
            assert!(top < -300., "the document is {top} from the top");
            reader.press(button);
            reader.shows("|0-0|0").await;
            place.set_value(0.);
            reader.settle().await;
        }
        body.select_region(4, 9);
        reader.shows("anoth|4-9|1").await;
        // A drag selects the same characters of the next document before the window draws it.
        let drag = body.clone();
        body.frame_clock().unwrap().connect_before_paint(move |_| {
            if drag.text() == "The third document." {
                drag.select_region(4, 9);
            }
        });
        reader.press("Open");
        reader.shows("third|4-9|1").await;
        reader.0.close();
    };
    in_window(
        "worker::tests::text_selection::seeded_the_window_reports_a_selection_that_clears_out_of_view",
        contract::compile(DOCUMENT).unwrap(),
        use_reader,
    );
}

#[cfg(all(feature = "commands", feature = "context-menus"))]
#[test]
#[ignore = "requires a GTK display"]
fn seeded_the_window_reports_no_place_for_a_selection_without_words() {
    const MARKED: &str = r#"component Reader:
  state heard = "nothing yet"
  action remember(e: Selection):
    heard = `${e.text}|${e.start}-${e.end}|${e.rects.length}`
  view:
    column width=300 height=200:
      text user-select="text" selectionchange=remember:
        text "Marked "
        image "symbol:star" width=12 height=12 aria-label="Starred"
      text heard
"#;
    let use_reader = async {
        let reader = Reader::opened().await;
        let body = reader.label("Marked \u{fffc}");
        body.select_region(0, -1);
        reader.shows("Marked |0-7|1").await;
        body.select_region(7, -1);
        reader.shows("|0-0|0").await;
        reader.0.close();
    };
    in_window(
        "worker::tests::text_selection::seeded_the_window_reports_no_place_for_a_selection_without_words",
        contract::compile(MARKED).unwrap(),
        use_reader,
    );
}

#[cfg(all(feature = "commands", feature = "context-menus"))]
#[test]
#[ignore = "requires a GTK display"]
fn seeded_a_markdown_paragraph_keeps_its_lines_and_its_links_take_the_focus() {
    const GUIDE: &str = r##"component Reader:
  state count = 0
  state body = "# Heading\n\nA **bold** word and [a *formatted* link](https://example.test/?a&b).\n\n- One\n- Two"
  action more:
    count = count + 1
  action plain:
    body = "No *link* < here"
  action linked:
    body = "[Another](https://example.test/2) one"
  view:
    column width=300 height=400:
      text body markup="markdown" user-select="text"
      button press=more width=200 height=60:
        column:
          text "Read [more](https://example.test/3)" markup="markdown" color="#a01020"
          text `count ${count}`
      button "More" press=more
      button "Plain" press=plain
      button "Linked" press=linked
      text "nothing yet"
"##;
    const SHOWN: &str = "Heading\n\nA bold word and a formatted link.\n\n• One\n• Two";
    let use_reader = async {
        let reader = Reader::opened().await;
        let guide = reader.label(SHOWN);
        guide.select_region(0, -1);
        guide.emit_by_name::<()>("copy-clipboard", &[]);
        let copied = guide.clipboard().read_text_future().await;
        assert_eq!(copied.unwrap().as_deref(), Some(SHOWN));
        guide.select_region(0, 0);
        let focus = || {
            assert!(guide.child_focus(gtk4::DirectionType::TabForward));
            guide.current_uri().map(String::from)
        };
        // The text takes the focus first, and then its link, whatever styles the link has.
        assert_eq!(focus(), None);
        assert_eq!(focus().as_deref(), Some("https://example.test/?a&b"));
        assert!(!guide.child_focus(gtk4::DirectionType::TabForward));

        // A frame that leaves the text as it was leaves its focus and its selection.
        reader.press("More");
        reader.shows("count 1").await;
        assert_eq!(
            guide.current_uri().as_deref(),
            Some("https://example.test/?a&b")
        );
        guide.select_region(2, 9);
        reader.press("More");
        reader.shows("count 2").await;
        assert_eq!(guide.selection_bounds(), Some((2, 9)));

        // A button takes the focus and the press, so its words have no link and keep their colour.
        let caption = reader.label("Read more");
        assert!(!caption.can_focus() && !caption.uses_markup());
        let colours = |label: &Label| {
            let attrs = label.attributes().unwrap().attributes();
            let inks = |a: &&gtk4::pango::Attribute| a.type_() == gtk4::pango::AttrType::Foreground;
            attrs.iter().filter(inks).count()
        };
        assert_eq!(colours(&caption), 2);

        reader.press("Plain");
        reader.shows("No link < here").await;
        assert_eq!(guide.text(), "No link < here");
        assert_eq!(guide.current_uri(), None);
        assert!(!guide.can_focus());
        reader.press("Linked");
        reader.shows("Another one").await;
        assert!(guide.can_focus());
        reader.0.close();
    };
    in_window(
        "worker::tests::text_selection::seeded_a_markdown_paragraph_keeps_its_lines_and_its_links_take_the_focus",
        contract::compile(GUIDE).unwrap(),
        use_reader,
    );
}
