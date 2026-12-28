use super::*;

const PAGE: &str = r#"type Window = { fullscreen: bool, displayMode: string }
component App:
  resource view = exactViewport() as shape Window
  action fill:
    exitFullscreen()
    requestFullscreen()
  action leave:
    exitFullscreen()
  action ask:
    showModal("question")
  view:
    column width="100%":
      button "Fill" press=fill
      button "Leave" press=leave -exact-menu="view" aria-keyshortcuts="Control+Shift+L"
      button "Ask" press=ask
      text (view.fullscreen ? "Full screen" : "Window")
      text view.displayMode
      dialog id="question" width=200 height=100:
        text "Really?"
"#;

/// Read the window through the same declaration in each app.
#[cfg(feature = "origin")]
pub(in crate::desktop) mod facts {
    use super::super::*;
    use crate::desktop::origin::tests::{target, wait_for, Pages};

    pub const RECORD: &str = "type View = { width: number, height: number, fullscreen: bool, displayMode: string, prefersColorScheme: string, prefersReducedMotion: bool }\n";
    pub const READ: &str = "  resource seen = exactViewport() as shape View\n";
    pub const SHOW: &str = "text `${seen.width}x${seen.height} ${seen.displayMode}:${seen.fullscreen} ${seen.prefersColorScheme} ${seen.prefersReducedMotion}`";

    pub fn font() -> text::Font {
        text::Font {
            row: 20.,
            edges: 0.,
            slider: 0.,
            round: true,
            theme: None,
        }
    }

    pub fn with_viewport(notes: &str, component: &str) -> String {
        let root = format!("component {component}:\n");
        notes.replacen(&root, &format!("{RECORD}{root}{READ}"), 1)
    }

    #[cfg(feature = "script")]
    pub fn script_source(notes: &str, component: &str) -> String {
        let source = r#"  resource answer = theme(seen.prefersColorScheme, seen.prefersReducedMotion, seen.fullscreen) as shape string else empty()
  resource wall"#;
        with_viewport(notes, component)
            .replace("  resource wall", source)
            .replace("    column gap=8:", "    column gap=8:\n      text answer")
    }

    /// The last reply can look right even if the script first ran with defaults.
    #[cfg(feature = "script")]
    pub fn check_first_call<C>(calls: Vec<exact_engine_api::Call<C>>) {
        use exact_plan::Value;
        let args: Vec<_> = calls
            .into_iter()
            .map(|call| Value::from_bytes(&call.args).unwrap())
            .collect();
        assert_eq!(
            args,
            [Value::list(vec![
                Value::str("dark"),
                Value::Bool(true),
                Value::Bool(true)
            ])]
        );
    }

    fn shows(input: &Sender<Action>, pages: &mut Pages, facts: &str) {
        let frame = wait_for(input, pages, |f| target(f, facts).is_some());
        input.send(Action::Presented(frame.receipt.id)).unwrap();
    }

    /// The window starts at 540 by 480 with the light scheme and all motion. It ends dark, at 700
    /// by 500, with less motion.
    pub fn follow(input: &Sender<Action>, pages: &mut Pages, first: &str) {
        shows(input, pages, first);
        let system = |dark, reduced| {
            Action::Appearance(appearance::System {
                dark,
                reduced,
                ..Default::default()
            })
        };
        for (action, facts) in [
            (Action::Size(700, 500), "700x500 browser:false light false"),
            (Action::Screen(true), "700x500 fullscreen:true light false"),
            (system(true, false), "700x500 fullscreen:true dark false"),
            (system(true, true), "700x500 fullscreen:true dark true"),
            (system(false, true), "700x500 fullscreen:true light true"),
            (Action::Screen(false), "700x500 browser:false light true"),
            (system(true, true), "700x500 browser:false dark true"),
        ] {
            input.send(action).unwrap();
            shows(input, pages, facts);
        }
    }
}

#[cfg(feature = "origin")]
mod worker_tests {
    use super::*;
    use crate::desktop::origin::tests::{channels, device, target, wait_for};

    #[test]
    fn a_page_and_a_collection_read_what_their_window_reports() {
        let (record, read, show) = (facts::RECORD, facts::READ, facts::SHOW);
        let notes = "type Note = { id: string, title: string }\ncollection notes: Note key id origin:\n  order (id)\n";
        let rows = "\n      list virtualized=true height=100 estimated-item-height=48:\n        for note in notes:\n          row height=48:\n            text note.title";
        let page = |data, rows| {
            format!(
                "{record}{data}component App:\n{read}  view:\n    column:\n      {show}{rows}\n"
            )
        };
        let root = tempfile::tempdir().unwrap();
        device(
            root.path(),
            &page(notes, rows),
            LaunchUrl::default(),
            |input, pages| facts::follow(input, pages, "540x480 browser:false light false"),
        );

        let plan = contract::compile(&page("", "")).unwrap();
        let images = api::describe(root.path(), &plan, false).unwrap().images;
        let (channels, mut pages) = channels(
            LaunchUrl::default(),
            #[cfg(feature = "commands")]
            false,
        );
        let input = channels.input.clone();
        let work =
            worker::work::<false, _, ()>(plan, false, Default::default(), |_| Ok((images, (), ())));
        let worker = std::thread::spawn(move || work(facts::font(), channels));
        input.send(Action::Size(540, 480)).unwrap();
        facts::follow(&input, &mut pages, "540x480 browser:false light false");
        input.send(Action::End).unwrap();
        worker.join().unwrap().unwrap();
    }

    struct Asked(Sender<String>);

    impl Http for Asked {
        fn fetch(&mut self, _: &str, url: &str, _: &[u8]) -> exact_engine_api::Reply {
            self.0.send(url.into()).unwrap();
            exact_engine_api::Reply::Response {
                status: 200,
                headers: vec![("content-type".into(), "application/json".into())],
                body: br#"{"name":"Moon"}"#.to_vec(),
            }
        }
    }

    /// A page that opens on a dark desktop never asks for what a light one needs.
    #[test]
    fn the_first_request_knows_the_scheme_of_the_desktop() {
        let source = r#"type Art = { name: string }
source art(scheme: string) -> Art:
  url "https://art.example.test/{scheme}"
type View = { prefersColorScheme: string }
component App:
  resource view = exactViewport() as shape View
  resource shown = art(view.prefersColorScheme) as shape Art else empty(name="")
  view:
    column:
      button shown.name
"#;
        let plan = contract::compile(source).unwrap();
        let (mut channels, mut pages) = channels(
            LaunchUrl::default(),
            #[cfg(feature = "commands")]
            false,
        );
        channels.seen.system.dark = true;
        let input = channels.input.clone();
        let (asked, requests) = mpsc::channel();
        let work = worker::work::<false, _, _>(plan, false, Default::default(), |_| {
            Ok((Default::default(), (), Asked(asked)))
        });
        let worker = std::thread::spawn(move || work(facts::font(), channels));
        input.send(Action::Size(540, 480)).unwrap();
        wait_for(&input, &mut pages, |f| target(f, "Moon").is_some());
        input.send(Action::End).unwrap();
        worker.join().unwrap().unwrap();
        let requests: Vec<_> = requests.try_iter().collect();
        assert_eq!(requests, ["https://art.example.test/dark"]);
    }

    #[test]
    fn seeded_an_app_asks_for_the_full_screen_and_hears_of_it() {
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
        let worker = std::thread::spawn(move || work(facts::font(), channels));
        input.send(Action::Size(540, 480)).unwrap();
        for (button, full, before, mode) in [
            ("Fill", true, "Window", "browser"),
            ("Leave", false, "Full screen", "fullscreen"),
        ] {
            let frame = wait_for(&input, pages, |f| target(f, before).is_some());
            input.send(Action::Presented(frame.receipt.id)).unwrap();
            let press = Action::Press(target(&frame, button).unwrap());
            input.send(press).unwrap();
            wait_for(&input, pages, |f| f.fill == Some(full));
            // The app hears it from the window, which can stay as it is.
            let mut same = frame;
            for size in [(500, 480), (520, 480)] {
                let (w, h) = size;
                input.send(Action::Size(w as i32, h as i32)).unwrap();
                while same.size != size {
                    same = wait_for(&input, pages, |f| target(f, button).is_some());
                    input.send(Action::Presented(same.receipt.id)).unwrap();
                }
            }
            assert!(target(&same, before).is_some() && target(&same, mode).is_some());
            input.send(Action::Screen(full)).unwrap();
        }
        wait_for(&input, pages, |f| target(f, "Window").is_some());
        input.send(Action::End).unwrap();
        worker.join().unwrap().unwrap();
    }

    #[test]
    fn seeded_a_collection_app_asks_for_the_full_screen() {
        let source = r#"type Note = { id: string, title: string }
collection notes: Note key id origin:
  order (id)
component Notebook:
  action fill:
    requestFullscreen()
  view:
    column:
      button "Fill" press=fill
      list virtualized=true height=100 estimated-item-height=48:
        for note in notes:
          row height=48:
            text note.title
"#;
        let root = tempfile::tempdir().unwrap();
        device(root.path(), source, LaunchUrl::default(), |input, pages| {
            let frame = wait_for(input, pages, |f| target(f, "Fill").is_some());
            input.send(Action::Presented(frame.receipt.id)).unwrap();
            let press = Action::Press(target(&frame, "Fill").unwrap());
            input.send(press).unwrap();
            wait_for(input, pages, |f| f.fill == Some(true));
        });
    }
}

#[cfg(feature = "commands")]
mod window_tests {
    use super::*;
    use crate::desktop::layers::tests::{in_window, labelled, xdotool, Hand};
    use gtk4::{prelude::GtkWindowExt, HeaderBar, PopoverMenuBar};
    use std::time::Duration;

    fn first<W: IsA<Widget>>(widget: &Widget) -> Option<W> {
        if let Some(found) = widget.downcast_ref::<W>() {
            return Some(found.clone());
        }
        std::iter::successors(widget.first_child(), |w| w.next_sibling()).find_map(|w| first(&w))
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

    async fn use_full_screen() {
        let hand = Hand::opened("Window").await;
        let window = &hand.0;
        let asks = || labelled(window.upcast_ref(), "Really?").is_some();
        let (title, menus) = (
            first::<HeaderBar>(window.upcast_ref()).unwrap(),
            first::<PopoverMenuBar>(window.upcast_ref()).unwrap(),
        );
        let size = || (window.width(), window.height());
        let before = size();
        let surface = window.surface().unwrap();
        let screen = gtk4::prelude::WidgetExt::display(window)
            .monitor_at_surface(&surface)
            .unwrap()
            .geometry();
        // A click needs the page's new places, which come after the window's new size.
        let laid = || {
            let fill = labelled(window.upcast_ref(), "Fill").and_then(|l| l.parent());
            fill.is_some_and(|b| b.width() == window.width())
        };
        let filled =
            || (surface.width(), surface.height()) == (screen.width(), screen.height()) && laid();
        let bars = || title.is_mapped() && menus.is_mapped() && laid();
        until("the window has its bars", bars).await;

        hand.click("1", "Fill").await;
        hand.shows("Full screen").await;
        until("the window fills the display", filled).await;
        until("the bars leave", || {
            !title.is_mapped() && !menus.is_mapped()
        })
        .await;

        // GTK gives the open list of a select its Escape first.
        let list = first::<gtk4::DropDown>(window.upcast_ref()).unwrap();
        let choices = first::<gtk4::Popover>(list.upcast_ref()).unwrap();
        hand.click_in("1", list.upcast_ref(), 0.5).await;
        until("the list opens", || choices.is_mapped()).await;
        xdotool(&["key", "Escape"]).await;
        until("Escape closes the list", || !choices.is_mapped()).await;
        assert!(window.is_fullscreen());

        // A held Escape leaves once, and neither it nor its repeats close the dialog.
        hand.click("1", "Ask").await;
        until("the dialog opens", asks).await;
        let presses = Rc::new(Cell::new(0));
        let keys = gtk4::EventControllerKey::new();
        keys.set_propagation_phase(gtk4::PropagationPhase::Capture);
        let count = presses.clone();
        keys.connect_key_pressed(move |_, _, _, _| {
            count.set(count.get() + 1);
            glib::Propagation::Proceed
        });
        window.add_controller(keys);
        xdotool(&["keydown", "Escape"]).await;
        until("Escape gives the window back", || {
            !window.is_fullscreen() && size() == before && title.is_mapped() && laid()
        })
        .await;
        let left = presses.get();
        until("Escape repeats", || presses.get() > left + 2).await;
        xdotool(&["keyup", "Escape"]).await;
        assert!(asks(), "a repeat of Escape reached the dialog");
        hand.shows("Window").await;
        xdotool(&["key", "Escape"]).await;
        until("the next Escape closes the dialog", || !asks() && bars()).await;

        // The page keeps its open menu when Escape leaves.
        let menu = || labelled(window.upcast_ref(), "Inside").is_some();
        hand.click("1", "Fill").await;
        until("the window fills the display for a menu", filled).await;
        hand.click("1", "More").await;
        until("the menu opens", menu).await;
        xdotool(&["key", "Escape"]).await;
        until("Escape leaves the menu", || size() == before && bars()).await;
        assert!(menu(), "Escape closed the menu too");
        xdotool(&["key", "Escape"]).await;
        until("the next Escape closes the menu", || !menu()).await;

        // The keys of the menu bar still work without it.
        hand.click("1", "Fill").await;
        until("the window fills the display again", filled).await;
        hand.shows("Full screen").await;
        xdotool(&["key", "ctrl+shift+l"]).await;
        hand.shows("Window").await;
        until("the window is back", || size() == before && bars()).await;

        // The person leaves the app's full screen and makes one, in which Escape is the app's.
        hand.click("1", "Fill").await;
        until("the window fills the display for the app", filled).await;
        window.unfullscreen();
        until("the window is back again", || size() == before && bars()).await;
        window.fullscreen();
        hand.shows("Full screen").await;
        until("the window fills the display once more", filled).await;
        hand.click("1", "Ask").await;
        until("the dialog opens again", asks).await;
        xdotool(&["key", "Escape"]).await;
        until("Escape closes the dialog", || !asks()).await;
        assert!(window.is_fullscreen());
        window.close();
    }

    #[test]
    #[ignore = "requires an isolated X11 display with a window manager and xdotool"]
    fn seeded_a_window_fills_its_display_and_escape_brings_it_back() {
        let page = PAGE.to_owned()
            + r#"
      select aria-label="Size":
        option "One"
        option "Two"
      button "More" popovertarget="more"
      column id="more" popover="auto" role="menu" position="absolute":
        button "Inside" role="menuitem" popovertarget="more" popovertargetaction="hide"
"#;
        in_window(
            "screen::tests::window_tests::seeded_a_window_fills_its_display_and_escape_brings_it_back",
            contract::compile(&page).unwrap(),
            use_full_screen(),
        );
    }
}
