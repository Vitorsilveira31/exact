//! Canvases of the app's own types beside a collection.
use super::super::origin::tests::{device, target, Pages};
use super::*;
use crate::desktop::wait_tests::wait;

const DIALS: &str = r#"type Note = { id: string, title: string }
type Seen = { level: number }
collection notes: Note key id origin:
  order (id)
component Notebook:
  state heard = "nothing"
  state ended = "nothing"
  state both = true
  state added = 0
  state level = 1
  resource seen = exactSurface("right") as shape Seen
  action hear(text: string):
    heard = text
  action end(text: string):
    ended = text
  action add:
    write notes.add(Note(title=`Note ${added}`))
    added = added + 1
  action turn:
    level = level + 1
  action tell:
    postMessage("ping", "right")
  action swap:
    both = !both
    postMessage("again", "left")
  view:
    column:
      button "Add" press=add
      button "Turn" press=turn
      button "Tell" press=tell
      button "Swap" press=swap
      text (pending(notes) ? "Reading" : `Added ${added}`)
      text `Heard ${heard}, ended ${ended}`
      text `Seen ${seen.level}`
      if both:
        canvas surface=left(level) width=100 height=40 message=hear
      canvas surface=right(7) width=100 height=40 message=hear error=end
      list virtualized=true height=200 estimated-item-height=48:
        for note in notes:
          text note.title height=48
"#;

/// The window of the test: its last page, and what it has passed to surfaces since it was asked.
struct Window<'a> {
    input: &'a Sender<Action>,
    pages: &'a mut Pages,
    page: Frame,
    passed: Vec<Pass>,
}
impl Window<'_> {
    /// Reads what the window hears next: a page, or what it passes to surfaces.
    fn next(&mut self) -> Option<Frame> {
        let next = wait(self.pages.next()).flatten();
        let mut frame = next.expect("the window shows no such page").unwrap();
        let passed = std::mem::take(&mut frame.drawn);
        if passed.is_empty() {
            return Some(frame);
        }
        self.passed.extend(passed);
        None
    }
    fn present(&mut self, page: Frame) {
        self.input.send(Action::Presented(page.receipt.id)).unwrap();
        self.page = page;
    }
    fn until(&mut self, ready: impl Fn(&Frame) -> bool) {
        loop {
            if let Some(page) = self.next() {
                self.present(page);
                if ready(&self.page) {
                    return;
                }
            }
        }
    }
    fn shows(&mut self, text: &str) {
        self.until(|page| target(page, text).is_some());
    }
    fn press(&mut self, button: &str) {
        let button = target(&self.page, button).unwrap();
        self.input.send(Action::Press(button)).unwrap();
    }
    fn says(&self, (key, name): &(Key, String), said: Said) {
        let name = name.as_str().into();
        let event = Box::new(Event {
            key: *key,
            name,
            said,
        });
        self.input.send(Action::Drawn(event)).unwrap();
    }
    fn canvases(&self) -> Vec<(Key, String)> {
        let drawn = self.page.controls.iter().filter_map(|c| {
            let name = c.drawn.as_ref()?.name.clone();
            Some(((c.target.node, c.target.generation), name))
        });
        drawn.collect()
    }
    /// What the surfaces heard since the last call.
    fn heard(&mut self) -> Vec<String> {
        let passed = std::mem::take(&mut self.passed).into_iter();
        let words = passed.map(|pass| match pass {
            Pass::Close(key) => format!("close {key:?}"),
            Pass::Args(key, _) => format!("args {key:?}"),
            Pass::Text(name, text) => format!("{name} {text}"),
        });
        words.collect()
    }
}

#[test]
fn seeded_canvases_beside_a_collection_live_apart_from_its_rows() {
    let root = tempfile::tempdir().unwrap();
    let app = r#"{"app":{"id":"com.exact.notebook","name":"Notebook"},
        "surfaces":{"left":"dials::Left","right":"dials::Right"}}"#;
    std::fs::write(root.path().join("app.json"), app).unwrap();
    device(root.path(), DIALS, Default::default(), |input, pages| {
        let mut window = Window {
            input,
            pages,
            page: Frame::default(),
            passed: Vec::new(),
        };
        window.shows("Added 0");
        let canvases = window.canvases();
        let [left, right] = &canvases[..] else {
            panic!("{} canvases", canvases.len())
        };
        assert_eq!([&*left.1, &*right.1], ["left", "right"]);

        // New rows leave both canvases as they are.
        for added in 1..4 {
            window.press("Add");
            let row = format!("Note {}", added - 1);
            window.until(|page| {
                target(page, &format!("Added {added}")).is_some() && target(page, &row).is_some()
            });
        }
        assert_eq!(window.canvases(), canvases);
        assert_eq!(window.heard(), [""; 0]);

        // Each hears its own arguments and messages, and the app hears each apart.
        window.says(left, Said::Message(Message::new("from the left")));
        window.shows("Heard from the left, ended nothing");
        window.says(right, Said::Record(r#"{"level":5}"#.into()));
        window.shows("Seen 5");
        window.press("Tell");
        window.press("Turn");
        window.says(right, Said::Failed("no device".into()));
        window.shows("Heard from the left, ended no device");
        let args = format!("args {:?}", left.0);
        assert_eq!(window.heard(), ["right ping", &*args]);

        // One leaves and the other stays.
        window.press("Swap");
        window.until(|page| page.controls.iter().filter(|c| c.drawn.is_some()).count() == 1);
        window.says(left, Said::Message(Message::new("too late")));
        window.says(right, Said::Message(Message::new("still here")));
        window.shows("Heard still here, ended no device");
        assert_eq!(window.canvases(), [right.clone()]);
        let close = format!("close {:?}", left.0);
        assert_eq!(window.heard(), [&*close, "left again"]);

        // A message reaches the canvas that its own action shows.
        window.press("Swap");
        window.until(|page| page.controls.iter().filter(|c| c.drawn.is_some()).count() == 2);
        assert_eq!(window.heard(), [""; 0]);
        assert!(window.next().is_none());
        assert_eq!(window.heard(), ["left again"]);
        assert_ne!(window.canvases()[0].0, left.0);
    });
}

const CUES: &str = r#"type Note = { id: string }
collection notes: Note key id origin:
  order (id)
component Notebook:
  state turns = 0
  state cued = false
  action turn:
    turns = turns + 1
  action cue:
    cued = true
    postMessage("go", "right")
    close()
  task waiting when turns > 0:
    after(20, cue)
  view:
    column:
      button "Turn" press=turn
      text `Turn ${turns}`
      if cued:
        canvas surface=right width=100 height=40
      list virtualized=true height=200 estimated-item-height=48:
        for note in notes:
          text note.id height=48
"#;

#[test]
fn seeded_a_message_waits_for_a_canvas_that_a_page_in_flight_holds_back() {
    let root = tempfile::tempdir().unwrap();
    let app = r#"{"app":{"id":"com.exact.notebook","name":"Notebook"},
        "surfaces":{"left":"dials::Left","right":"dials::Right"}}"#;
    std::fs::write(root.path().join("app.json"), app).unwrap();
    device(root.path(), CUES, Default::default(), |input, pages| {
        let mut window = Window {
            input,
            pages,
            page: Frame::default(),
            passed: Vec::new(),
        };
        window.shows("Turn 0");
        window.press("Turn");
        let flying = loop {
            let page = window.next().expect("no surface has a message yet");
            if target(&page, "Turn 1").is_some() {
                break page;
            }
            window.present(page);
        };
        // The timer runs before the window has painted the page. Its other command goes out at once.
        while window.next().is_none_or(|page| !page.closes) {}
        window.present(flying);
        window.until(|page| page.controls.iter().any(|c| c.drawn.is_some()));
        assert_eq!(window.heard(), [""; 0]);
        assert!(window.next().is_none());
        assert_eq!(window.heard(), ["right go"]);
    });
}
