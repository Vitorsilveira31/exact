use super::*;
use crate::Host;
use std::time::Duration;

const CONTEXT: &str = r#"component App:
  state target = "none"
  state saved = 0
  state calm = false
  action aim(id: string):
    if calm:
      preventDefault()
    target = id
  action save:
    saved = saved + 1
  action hush:
    calm = !calm
  view:
    column contextmenu=aim("page") testId="page" width=300 height=300:
      for id in ["A", "B"] key=id:
        row contextmenu=aim(id) contextPopover="actions" aria-label=target:
          button id testId=`in-${id}`
      row contextPopover="actions":
        button "Menu only" testId="bare"
      column contextmenu=aim("inner") testId="alone":
        text "Action only"
      row contextmenu=aim("outer") contextPopover="actions":
        column contextmenu=aim("inner") testId="nested":
          text "Nested"
        button "Locked" disabled=true contextmenu=aim("locked") testId="locked"
      button "Hush" press=hush testId="hush"
      text target testId="target"
      text `${saved}` testId="saved"
      column id="actions" popover="auto" role="menu" position="absolute":
        button "Save" role="menuitem" press=save popovertarget="actions" popovertargetaction="hide" testId="save"
"#;

fn menu_host() -> Host {
    let plan = contract::compile(CONTEXT).unwrap();
    let mut host = Host::boot_product(plan, "/", (), (), (360, 400), api::desktop_links()).unwrap();
    host.frame().unwrap();
    host
}

#[test]
fn seeded_a_context_menu_opens_for_the_closest_element_that_names_one() {
    let mut host = menu_host();
    let save = host.find("save").unwrap();
    for (hit, target, opens) in [
        ("in-A", "A", true),
        ("in-B", "B", true),
        ("bare", "page", true),
        ("hush", "page", false),
        ("alone", "inner", false),
        ("nested", "inner", true),
        ("locked", "outer", true),
    ] {
        host.ask_context(host.find(hit).unwrap(), [40, 50, 0, 0])
            .unwrap();
        let stage = host.stage();
        let shown = stage.controls.iter().find(|c| c.node == save);
        assert_eq!(shown.is_some(), opens, "{hit}");
        assert!(shown.is_none_or(|c| (c.rect.x, c.rect.y) == (40, 50)));
        host.present(stage).unwrap();
        assert_eq!(host.text("target").as_deref(), Some(target), "{hit}");
        if opens {
            host.press(save).unwrap();
            host.frame().unwrap();
            assert!(!host.stage().controls.iter().any(|c| c.node == save));
        }
    }
    assert_eq!(host.text("saved").as_deref(), Some("5"));
}

#[test]
fn seeded_a_context_menu_turns_back_at_the_edge_and_honours_prevent_default() {
    let mut host = menu_host();
    let (row, save) = (host.find("in-A").unwrap(), host.find("save").unwrap());
    host.ask_context(row, [350, 390, 0, 0]).unwrap();
    let rect = |host: &mut Host| {
        let stage = host.stage();
        let rect = stage.controls.iter().find(|c| c.node == save);
        let rect = rect.map(|c| c.rect);
        host.present(stage).unwrap();
        rect
    };
    let edge = rect(&mut host).unwrap();
    assert!(edge.x + edge.w <= 360 && edge.y + edge.h <= 390, "{edge:?}");
    // Unrelated state leaves it open. Escape closes it.
    host.press(host.find("hush").unwrap()).unwrap();
    assert_eq!(rect(&mut host), Some(edge));
    host.key(crate::Key::Named("Escape")).unwrap();
    assert_eq!(rect(&mut host), None);
    host.ask_context(row, [40, 50, 0, 0]).unwrap();
    assert_eq!(rect(&mut host), None);
    assert_eq!(host.text("target").as_deref(), Some("A"));
}

const WINDOW: &str = r#"component App:
  state target = "none"
  state saved = 0
  action aim(id: string):
    target = `${target} ${id}`
  action save:
    saved = saved + 1
  view:
    column width=300 height=300 contextmenu=aim("page"):
      for id in ["A", "B"] key=id:
        row width=300 height=40 contextmenu=aim(id) contextPopover="actions":
          text `Row ${id}` width=100
          button `Open ${id}` press=save width=80
          button `Locked ${id}` press=save disabled=true width=100
      input value="note" aria-label="Note" width=200 height=40
      text target
      text `${saved} saved`
      column id="actions" popover="auto" role="menu" position="absolute":
        button "Save" role="menuitem" press=save popovertarget="actions" popovertargetaction="hide"
"#;

/// Real input on the only window of this process.
struct Hand(Window);

impl Hand {
    async fn opened() -> Self {
        loop {
            glib::timeout_future(Duration::from_millis(20)).await;
            let window = Window::list_toplevels().pop().and_downcast::<Window>();
            if let Some(window) = window.filter(|w| labelled(w.upcast_ref(), "Row A").is_some()) {
                let hand = Self(window);
                hand.run(&["windowmove", "%1", "0", "0", "windowfocus", "--sync", "%1"])
                    .await;
                return hand;
            }
        }
    }

    async fn run(&self, args: &[&str]) {
        let title = self.0.title().unwrap();
        let mut child = std::process::Command::new("xdotool")
            .args(["search", "--onlyvisible", "--name", &title])
            .args(args)
            .spawn()
            .unwrap();
        while child.try_wait().unwrap().is_none() {
            glib::timeout_future(Duration::from_millis(5)).await;
        }
        assert!(child.wait().unwrap().success(), "{args:?}");
    }

    async fn click(&self, button: &str, text: &str) {
        let widget = labelled(self.0.upcast_ref(), text).unwrap();
        let [x, y, w, h] = bounds(&widget, &self.0).unwrap();
        let (dx, dy) = self.0.surface_transform();
        let x = (x + w / 2 + dx as i32).to_string();
        let y = (y + h / 2 + dy as i32).to_string();
        self.run(&["mousemove", "--window", "%1", &x, &y, "click", button])
            .await;
    }

    async fn key(&self, key: &str) {
        self.run(&["key", key]).await;
    }

    /// Wait until the widget that says `text` holds the focus.
    async fn focused(&self, text: &str) {
        let holds = || {
            let focus = gtk4::prelude::GtkWindowExt::focus(&self.0)?;
            // A button holds the focus for its label.
            labelled(&focus, text).filter(|w| *w == focus || w.parent().as_ref() == Some(&focus))
        };
        for _ in 0..250 {
            if holds().is_some() {
                return;
            }
            glib::timeout_future(Duration::from_millis(20)).await;
        }
        let focus = gtk4::prelude::GtkWindowExt::focus(&self.0);
        panic!("{text} lacks the focus, which {focus:?} has");
    }

    async fn shows(&self, text: &str) {
        for _ in 0..250 {
            if labelled(self.0.upcast_ref(), text).is_some() {
                return;
            }
            glib::timeout_future(Duration::from_millis(20)).await;
        }
        panic!("the window does not show {text}");
    }
}

/// The shown label or field in `widget` that says `text`.
fn labelled(widget: &Widget, text: &str) -> Option<Widget> {
    let label = widget.downcast_ref::<Label>().map(|l| l.text());
    let field = widget.downcast_ref::<gtk4::Text>().map(|t| t.text());
    if widget.is_mapped() && label.or(field).is_some_and(|said| said == text) {
        return Some(widget.clone());
    }
    std::iter::successors(widget.first_child(), |w| w.next_sibling())
        .find_map(|child| labelled(&child, text))
}

async fn use_context_menus() {
    let hand = Hand::opened().await;
    hand.click("1", "note").await;
    hand.focused("note").await;
    // A label would open a menu of its own.
    hand.click("3", "Row A").await;
    hand.focused("Save").await;
    hand.shows("none A").await;
    // Another row asks while the first menu is open.
    hand.click("3", "Row B").await;
    hand.shows("none A B").await;
    hand.focused("Save").await;
    hand.key("Escape").await;
    hand.focused("note").await;
    // A click that gives the focus to nothing leaves it where it was.
    hand.click("3", "Row A").await;
    hand.focused("Save").await;
    hand.click("1", "0 saved").await;
    hand.focused("note").await;
    // A disabled control asks for the menu around it.
    hand.click("3", "Locked B").await;
    hand.shows("none A B A B").await;
    hand.focused("Save").await;
    hand.key("Return").await;
    hand.shows("1 saved").await;
    hand.focused("note").await;
    // The field keeps its edit menu.
    hand.click("3", "note").await;
    hand.shows("Paste").await;
    hand.key("Escape").await;
    hand.shows("none A B A B").await;
    for (key, asked) in [
        ("Menu", "none A B A B A"),
        ("shift+F10", "none A B A B A A"),
    ] {
        let open = labelled(hand.0.upcast_ref(), "Open A").unwrap();
        open.parent().unwrap().grab_focus();
        hand.key(key).await;
        hand.shows(asked).await;
        hand.focused("Save").await;
        hand.key("Escape").await;
        hand.focused("Open A").await;
    }
    // Only an action asks here, so nothing opens.
    hand.click("3", "1 saved").await;
    hand.shows("none A B A B A A page").await;
    hand.focused("Open A").await;
    hand.0.close();
}

#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn seeded_a_context_menu_answers_a_real_pointer_and_keyboard() {
    let name = "desktop::layers::tests::seeded_a_context_menu_answers_a_real_pointer_and_keyboard";
    // GTK belongs to one thread, and the window runs the main loop of its process.
    if std::env::var_os("EXACT_TEST_LAUNCH").is_none() {
        let status = std::process::Command::new(std::env::current_exe().unwrap())
            .args([name, "--exact", "--ignored", "--nocapture"])
            .env("EXACT_TEST_LAUNCH", "context")
            .status()
            .unwrap();
        return assert!(status.success());
    }
    // The main loop would run on after a failure.
    let report = std::panic::take_hook();
    std::panic::set_hook(Box::new(move |info| {
        report(info);
        std::process::exit(1);
    }));
    let plan = contract::compile(WINDOW).unwrap();
    let root = tempfile::tempdir().unwrap();
    let mut app = api::describe(root.path(), &plan, false).unwrap();
    app.name = format!("Context-{}", std::process::id());
    glib::MainContext::default().spawn_local(use_context_menus());
    show::<false, ()>(app, plan, LaunchUrl::default(), false, |_| Ok(())).unwrap();
}
