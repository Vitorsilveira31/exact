use super::origin::tests::{channels, device, target, wait_for};
use super::*;

const PAGE: &str = r#"component App:
  action leave:
    close()
  action dismiss:
    close("question")
  view:
    column:
      button "Dismiss" press=dismiss
      button "Leave" press=leave
      dialog id="question":
        text "Really?"
"#;

#[test]
fn seeded_an_action_closes_its_window() {
    let root = tempfile::tempdir().unwrap();
    let plan = contract::compile(PAGE).unwrap();
    let images = api::describe(root.path(), &plan, false).unwrap().images;
    let (channels, mut pages) = channels(
        LaunchUrl::default(),
        #[cfg(feature = "commands")]
        false,
    );
    let (input, pages) = (channels.input.clone(), &mut pages);
    let work =
        worker::work::<false, _, ()>(plan, false, Default::default(), |_| Ok((images, (), ())));
    let font = text::Font {
        row: 20.,
        edges: 0.,
        slider: 0.,
        round: true,
        theme: None,
    };
    let worker = std::thread::spawn(move || work(font, channels));
    input.send(Action::Size(540, 480)).unwrap();
    let frame = wait_for(&input, pages, |f| target(f, "Leave").is_some());
    input.send(Action::Presented(frame.receipt.id)).unwrap();
    let press = |name| {
        let press = Action::Press(target(&frame, name).unwrap());
        input.send(press).unwrap();
    };
    press("Dismiss");
    input.send(Action::Size(500, 480)).unwrap();
    let shown = wait_for(&input, pages, |f| f.closes || f.size == (500, 480));
    assert!(!shown.closes, "a dialog closed the window");
    input.send(Action::Presented(shown.receipt.id)).unwrap();
    press("Leave");
    wait_for(&input, pages, |f| f.closes);
    input.send(Action::End).unwrap();
    worker.join().unwrap().unwrap();
}

#[test]
fn seeded_an_action_closes_the_window_of_a_collection() {
    let source = r#"type Note = { id: string, title: string }
collection notes: Note key id origin:
  order (id)
component Notebook:
  action leave:
    close()
  view:
    column:
      button "Leave" press=leave
      list virtualized=true height=100 estimated-item-height=48:
        for note in notes:
          row height=48:
            text note.title
"#;
    let root = tempfile::tempdir().unwrap();
    device(root.path(), source, LaunchUrl::default(), |input, pages| {
        let frame = wait_for(input, pages, |f| target(f, "Leave").is_some());
        input.send(Action::Presented(frame.receipt.id)).unwrap();
        let press = Action::Press(target(&frame, "Leave").unwrap());
        input.send(press).unwrap();
        wait_for(input, pages, |f| f.closes);
    });
}

#[cfg(feature = "commands")]
mod window_tests {
    use super::*;
    use crate::desktop::layers::tests::{in_app, in_window, labelled};
    use std::time::Duration;

    fn showing(text: &str) -> Vec<Window> {
        let windows = Window::list_toplevels().into_iter();
        let windows = windows.filter_map(|w| w.downcast::<Window>().ok());
        windows
            .filter(|w| labelled(w.upcast_ref(), text).is_some())
            .collect()
    }

    async fn until(what: &str, ready: impl Fn() -> bool) {
        for _ in 0..500 {
            if ready() {
                return;
            }
            glib::timeout_future(Duration::from_millis(20)).await;
        }
        panic!("{what}");
    }

    async fn press(page: &str, button: &str) {
        until(page, || showing(page).len() == 1).await;
        let label = labelled(showing(page)[0].upcast_ref(), button).unwrap();
        let button = label.ancestor(Button::static_type()).unwrap();
        button.downcast::<Button>().unwrap().emit_clicked();
    }

    async fn use_windows() {
        press("Page /", "Open").await;
        until("two windows", || showing("Leave").len() == 2).await;
        press("Page /note/1", "Next").await;
        until("the next window", || !showing("Page /note/2").is_empty()).await;
        until("the first is closed", || showing("Leave").len() == 2).await;
        assert!(showing("Page /note/1").is_empty());
        press("Page /", "Leave").await;
        until("the last window", || showing("Leave").len() == 1).await;
        assert_eq!(showing("Page /note/2").len(), 1);
        press("Page /note/2", "Leave").await;
        glib::timeout_future(Duration::from_secs(10)).await;
        panic!("the app goes on without a window");
    }

    #[test]
    #[ignore = "requires a GTK display"]
    fn seeded_close_ends_the_window_that_called_and_the_app_with_its_last() {
        let source = r#"routes nav:
  home "/"
  note "/note/:id"
component App:
  action open:
    openWindow(path("note", "1"), reuse=false)
  action next:
    openWindow(path("note", "2"), reuse=false)
    close()
  action leave:
    close()
  view:
    column:
      text `Page ${top(nav).url}`
      button "Open" press=open
      button "Next" press=next
      button "Leave" press=leave
"#;
        in_app(
            "close_tests::window_tests::seeded_close_ends_the_window_that_called_and_the_app_with_its_last",
            contract::compile(source).unwrap(),
            use_windows(),
            |app, plan| {
                windows::run::<false, _>(app, plan, LaunchUrl::default(), false, |_| Ok(()))
            },
        );
    }

    async fn use_one_window() {
        press("Page", "Ask").await;
        press("Really?", "Leave").await;
        glib::timeout_future(Duration::from_secs(10)).await;
        panic!("the app goes on without a window");
    }

    #[test]
    #[ignore = "requires a GTK display"]
    fn seeded_close_under_a_dialog_ends_an_app_of_one_window() {
        let source = r#"component App:
  action ask:
    showModal("question")
  action leave:
    close()
  view:
    column:
      text "Page"
      button "Ask" press=ask
      dialog id="question" width=200 height=100:
        text "Really?"
        button "Leave" press=leave
"#;
        in_window(
            "close_tests::window_tests::seeded_close_under_a_dialog_ends_an_app_of_one_window",
            contract::compile(source).unwrap(),
            use_one_window(),
        );
    }
}
