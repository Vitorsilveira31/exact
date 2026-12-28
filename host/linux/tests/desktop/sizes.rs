//! `resize` from the worker, with the content box that the layout has.
use super::*;

const PAGE: &str = r#"component App:
  state log = ""
  state shown = true
  state tall = false
  state tick = 0
  action sized(name: string, w: number, h: number, rect: DOMRectReadOnly):
    log = `${log} ${name}${w}x${h}@${rect.left},${rect.top}`
  action grow(w: number, h: number):
    log = `${log} g${h}`
    tall = true
  action beat:
    tick = tick + 1
  action hide:
    shown = false
  view:
    column width="100%" height="100%":
      text log testId="log"
      button "Beat" press=beat
      button "Hide" press=hide
      text `Tick ${tick}`
      BOX
"#;

struct Page {
    host: Host,
    sizes: crate::desktop::worker::sizes::Sizes,
}

impl Page {
    fn new(boxes: &str) -> Self {
        let plan = contract::compile(&PAGE.replace("BOX", boxes)).unwrap();
        let root = tempfile::tempdir().unwrap();
        api::describe(root.path(), &plan, false).unwrap();
        let links = api::window_links(&plan);
        let mut page = Self {
            host: Host::boot_product(plan, "/", (), (), (200, 400), links).unwrap(),
            sizes: Default::default(),
        };
        page.draw();
        page
    }

    /// Present frames and deliver the sizes, as the worker does, until nothing changes.
    fn draw(&mut self) {
        for _ in 0..8 {
            self.host.frame().unwrap();
            self.sizes.report(&mut self.host, 0).unwrap();
            if !self.host.stale() {
                return;
            }
        }
        panic!("the sizes never settle");
    }

    fn press(&mut self, name: &str) {
        let shown = self.host.presented().unwrap();
        let mut nodes = shown.controls.iter().map(|c| c.node);
        let named = |&node: &u32| self.host.snapshot().content_name(node).as_deref() == Some(name);
        let node = nodes.find(named).unwrap();
        self.host.press(node).unwrap();
        self.draw();
    }

    fn log(&self) -> String {
        self.host.text("log").unwrap()
    }
}

#[test]
fn seeded_a_scroller_hears_its_content_box_first_and_after_each_change() {
    let mut page = Page::new(
        r#"scroll id="feed" width="50%" height=150 flex-shrink=0 padding="4px 6px 8px 10px" border="1px solid CanvasText" box-sizing="border-box" resize=sized("s"):
        for i in range(20) key=i:
          text `Row ${i}`"#,
    );
    let first = " s82x136@10,4";
    assert_eq!(page.log(), first);
    page.press("Beat");
    page.host.resize((200, 300)).unwrap();
    page.draw();
    assert_eq!(page.log(), first);
    page.host.resize((300, 300)).unwrap();
    page.draw();
    assert_eq!(page.log(), format!("{first} s132x136@10,4"));
}

#[test]
fn seeded_an_element_that_is_not_displayed_hears_zero_and_a_removed_one_nothing() {
    let hidden = r#"column width=40 height=20 flex-shrink=0 display=(shown ? "flex" : "none") resize=sized("d")"#;
    let mut page = Page::new(hidden);
    page.press("Hide");
    assert_eq!(page.log(), " d40x20@0,0 d0x0@0,0");
    let removed = "if shown:\n        column width=40 height=20 flex-shrink=0 resize=sized(\"r\")";
    let mut page = Page::new(removed);
    page.press("Hide");
    assert_eq!(page.log(), " r40x20@0,0");
}

/// An action that sizes its own element does not hear of it. The element after it hears only the
/// layout on screen.
#[test]
fn seeded_an_action_that_changes_the_layout_reports_each_element_once() {
    let page = Page::new(
        r#"column height=(tall ? 30 : 20) flex-shrink=0 resize=grow
      column width=40 height=(tall ? 50 : 20) flex-shrink=0 resize=sized("after")"#,
    );
    assert_eq!(page.log(), " g20 after40x50@0,0");
}

fn log(frame: &Frame) -> Option<String> {
    let shown = |c: &&Control| c.meta.test_id.as_deref() == Some("log");
    frame.controls.iter().find(shown).map(|c| c.title.clone())
}

/// The first size arrives before any input, once a frame shows the scroller.
#[test]
fn seeded_worker_reports_the_first_size_and_a_window_resize() {
    let source = r#"component App:
  state measured = 0
  action sized(width: number, height: number):
    measured = height
  view:
    column height="100%":
      scroll id="feed" flex-grow=1 flex-basis=0 min-height=0 resize=sized:
        for i in range(20) key=i:
          text `Row ${i}`
      text `Viewport height ${measured}` testId="log" height=20 flex-shrink=0
"#;
    let plan = contract::compile(source).unwrap();
    let links = api::window_links(&plan);
    let host = Host::boot_product(plan, "/", (), (), (200, 170), links).unwrap();
    let mut actions: Vec<_> = (1..=2).map(Action::Presented).collect();
    actions.push(Action::Size(200, 120));
    actions.extend((3..=4).map(Action::Presented));
    actions.push(Action::End);
    let frames = replies(host, actions);
    let mut logs: Vec<_> = frames.iter().filter_map(log).collect();
    logs.dedup();
    assert_eq!(logs, [0, 150, 100].map(|h| format!("Viewport height {h}")));
}

/// A size that lays the page out anew arrives before the report of what is in view.
#[test]
fn seeded_worker_reports_a_size_before_what_is_in_view() {
    let source = r#"component App:
  state log = ""
  state tall = false
  action sized(w: number, h: number):
    log = `${log} size${h}`
    tall = true
  action seen(e: IntersectionObserverEntry):
    log = `${log} ${e.isIntersecting ? "in" : "out"}`
  view:
    column height="100%":
      text log testId="log"
      column height=60 overflow="hidden" flex-shrink=0 resize=sized:
        view height=(tall ? 80 : 20) flex-shrink=0
        view height=20 flex-shrink=0 intersect=seen
"#;
    let plan = contract::compile(source).unwrap();
    let links = api::window_links(&plan);
    let host = Host::boot_product(plan, "/", (), (), (200, 200), links).unwrap();
    let actions = (1..=3).map(Action::Presented).chain([Action::End]);
    let frames = replies(host, actions);
    let mut logs: Vec<_> = frames.iter().filter_map(log).collect();
    logs.dedup();
    assert_eq!(logs.last().map(String::as_str), Some("size60 out"));
}

/// A real window measures the scroller before any input, and again when the window changes size.
#[cfg(feature = "commands")]
#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_window_reports_a_scroller_first_and_after_a_window_resize() {
    use crate::desktop::layers::tests::{in_window, labelled, Hand};
    let source = r#"component App:
  state sizes = "none"
  action sized(width: number, height: number):
    sizes = `${sizes} ${width}`
  view:
    column width="100%":
      scroll id="feed" width="100%" height=150 padding=5 box-sizing="border-box" resize=sized:
        for i in range(20) key=i:
          text `Row ${i}`
      text sizes
"#;
    in_window(
        "worker::tests::sizes::seeded_window_reports_a_scroller_first_and_after_a_window_resize",
        contract::compile(source).unwrap(),
        async {
            let window = loop {
                glib::timeout_future(Duration::from_millis(20)).await;
                let window = Window::list_toplevels().pop().and_downcast::<Window>();
                if let Some(window) = window.filter(|w| labelled(w.upcast_ref(), "Row 0").is_some())
                {
                    break window;
                }
            };
            let hand = Hand(window);
            let width = hand.0.width() - 10;
            hand.shows(&format!("none {width}")).await;
            hand.0.set_default_size(width + 110, hand.0.height());
            hand.shows(&format!("none {width} {}", width + 100)).await;
            hand.0.close();
        },
    );
}
