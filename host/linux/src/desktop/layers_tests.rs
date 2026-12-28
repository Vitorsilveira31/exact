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
        let hit_node = host.find(hit).unwrap();
        let free = host.ask_context(hit_node, [40, 50, 0, 0]).unwrap();
        assert_eq!(free, !opens, "{hit}: a text can open its own menu instead");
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
    let alone = host.find("alone").unwrap();
    assert!(!host.ask_context(alone, [40, 50, 0, 0]).unwrap());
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
pub(in crate::desktop) struct Hand(pub Window);

impl Hand {
    /// Wait for the window that says `text`.
    pub async fn opened(text: &str) -> Self {
        loop {
            glib::timeout_future(Duration::from_millis(20)).await;
            let window = Window::list_toplevels().pop().and_downcast::<Window>();
            if let Some(window) = window.filter(|w| labelled(w.upcast_ref(), text).is_some()) {
                let hand = Self(window);
                // A test that failed during a press left the button of the display down.
                xdotool(&["mouseup", "1"]).await;
                hand.run(&["windowmove", "%1", "0", "0", "windowfocus", "--sync", "%1"])
                    .await;
                return hand;
            }
        }
    }

    pub async fn run(&self, args: &[&str]) {
        let title = self.0.title().unwrap();
        let window = ["search", "--onlyvisible", "--name", &title];
        xdotool(&[&window, args].concat()).await;
    }

    pub async fn click(&self, button: &str, text: &str) {
        let widget = labelled(self.0.upcast_ref(), text).unwrap();
        self.click_in(button, &widget, 0.5).await;
    }

    /// Click `widget` at a part of its width.
    pub async fn click_in(&self, button: &str, widget: &Widget, across: f32) {
        let [x, y, w, h] = bounds(widget, &self.0).unwrap();
        let (dx, dy) = self.0.surface_transform();
        let x = (x + (w as f32 * across) as i32 + dx as i32).to_string();
        let y = (y + h / 2 + dy as i32).to_string();
        self.run(&["mousemove", "--window", "%1", &x, &y, "click", button])
            .await;
    }

    pub async fn key(&self, key: &str) {
        self.run(&["key", key]).await;
    }

    /// Wait until the widget that says `text` holds the focus.
    pub async fn focused(&self, text: &str) {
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

    pub async fn shows(&self, text: &str) {
        for _ in 0..250 {
            if labelled(self.0.upcast_ref(), text).is_some() {
                return;
            }
            glib::timeout_future(Duration::from_millis(20)).await;
        }
        panic!("the window does not show {text}");
    }
}

/// Without a window, a key goes through the X server, which repeats it while it is down.
pub(in crate::desktop) async fn xdotool(args: &[&str]) {
    let mut command = std::process::Command::new("xdotool");
    let mut child = command.args(args).spawn().unwrap();
    while child.try_wait().unwrap().is_none() {
        glib::timeout_future(Duration::from_millis(5)).await;
    }
    assert!(child.wait().unwrap().success(), "{args:?}");
}

/// The shown label or field in `widget` that says `text`.
pub(in crate::desktop) fn labelled(widget: &Widget, text: &str) -> Option<Widget> {
    let label = widget.downcast_ref::<Label>().map(|l| l.text());
    let field = widget.downcast_ref::<gtk4::Text>().map(|t| t.text());
    if widget.is_mapped() && label.or(field).is_some_and(|said| said == text) {
        return Some(widget.clone());
    }
    std::iter::successors(widget.first_child(), |w| w.next_sibling())
        .find_map(|child| labelled(&child, text))
}

async fn use_context_menus() {
    let hand = Hand::opened("Row A").await;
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
    // 76 is the F10 key. For its name, xdotool can hold Alt too, because Alt changes that key.
    for (key, asked) in [("Menu", "none A B A B A"), ("shift+76", "none A B A B A A")] {
        let open = labelled(hand.0.upcast_ref(), "Open A").unwrap();
        open.parent().unwrap().grab_focus();
        hand.key(key).await;
        hand.shows(asked).await;
        hand.focused("Save").await;
        hand.key("Escape").await;
        hand.focused("Open A").await;
    }
    // Only an action asks here, so the text opens the menu that GTK gives it.
    hand.click("3", "1 saved").await;
    hand.shows("none A B A B A A page").await;
    hand.shows("Copy").await;
    hand.key("Escape").await;
    hand.focused("Open A").await;
    hand.0.close();
}

const WORDS: &str = r#"component App:
  state asked = "none"
  action ask(id: string):
    asked = id
    if id == "kept":
      preventDefault()
  action cover:
    showModal("card")
  view:
    column width=300 height=300:
      text "Free words" contextmenu=ask("free") testId="free"
      text "Kept words" contextmenu=ask("kept") testId="kept"
      text "Named words" contextmenu=ask("named") contextPopover="late" testId="named"
      text "Cover words" contextmenu=cover testId="cover"
      if asked != "gone":
        text "Gone words" contextmenu=ask("gone") testId="gone"
      column inert=(asked == "still"):
        text "Still words" contextmenu=ask("still") testId="still"
      text `Asked ${asked}`
      if asked == "late":
        column id="late" popover="auto" role="menu" position="absolute":
          button "Late" role="menuitem"
      dialog id="card" aria-label="Card":
        text "Card words" contextmenu=ask("card") testId="card"
"#;

#[test]
fn seeded_text_offers_its_menu_only_where_the_user_can_reach_it() {
    let plan = contract::compile(WORDS).unwrap();
    let mut host: Host =
        Host::boot_product(plan, "/", (), (), (360, 400), api::desktop_links()).unwrap();
    host.frame().unwrap();
    let hits = ["free", "kept", "named", "gone", "still", "cover", "card"];
    let mut free = hits.to_vec();
    free.retain(|hit| {
        let free = host.ask_context(host.find(hit).unwrap(), [9, 9, 0, 0]);
        host.frame().unwrap();
        free.unwrap()
    });
    assert_eq!(free, ["free", "card"]);
}

async fn copy_selected_words() {
    let hand = Hand::opened("Free words").await;
    let shown = |text: &str| labelled(hand.0.upcast_ref(), text);
    let select = |text: &str, to: i32| {
        let label = shown(text).and_downcast::<Label>().unwrap();
        label.select_region(0, to);
    };
    let copies = || shown("Copy").unwrap().is_sensitive();
    select("Free words", 0);
    hand.click("3", "Free words").await;
    hand.shows("Asked free").await;
    hand.shows("Copy").await;
    assert!(!copies(), "nothing is selected");
    hand.key("Escape").await;

    select("Kept words", 4);
    hand.click("3", "Kept words").await;
    hand.shows("Asked kept").await;
    glib::timeout_future(Duration::from_millis(200)).await;
    assert!(shown("Copy").is_none(), "the action prevents the menu");

    select("Free words", 4);
    hand.click("3", "Free words").await;
    hand.shows("Copy").await;
    assert!(copies());
    // The menu has a surface of its own, which the window's coordinates do not reach.
    let copy = shown("Copy").unwrap().parent().unwrap();
    assert!(copy.activate());
    let copied = hand.0.clipboard().read_text_future().await.unwrap();
    assert_eq!(copied.as_deref(), Some("Free"));

    hand.click("3", "Cover words").await;
    hand.shows("Card words").await;
    glib::timeout_future(Duration::from_millis(200)).await;
    assert!(shown("Copy").is_none(), "the dialog covers the text");
    hand.click("3", "Card words").await;
    hand.shows("Asked card").await;
    hand.shows("Copy").await;
    hand.0.close();
}

#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn seeded_selected_text_keeps_its_menu_beside_a_context_action() {
    let name = "layers::tests::seeded_selected_text_keeps_its_menu_beside_a_context_action";
    in_window(
        name,
        contract::compile(WORDS).unwrap(),
        copy_selected_words(),
    );
}

const RENAMED: &str = r#"component App:
  state name = "Options"
  state presses = 0
  action rename:
    name = name == "Options" ? "Choices" : "Options"
    presses = presses + 1
  view:
    column width=300 height=300:
      button name press=rename popovertarget="tools" width=100
      text `${presses} presses`
      column id="tools" popover="auto" role="menu" position="absolute":
        button "Pick" role="menuitem"
"#;

async fn press_a_renamed_button() {
    let hand = Hand::opened("Options").await;
    let shown = |text: &str| labelled(hand.0.upcast_ref(), text);
    let button = shown("Options").unwrap().parent().unwrap();
    let button = button.downcast::<Button>().unwrap();
    button.grab_focus();
    hand.key("Return").await;
    hand.shows("Choices").await;
    hand.focused("Pick").await;
    assert!(button.is_mapped(), "a new caption keeps the button");
    hand.key("Escape").await;
    hand.focused("Choices").await;
    assert!(button.has_focus());

    // The second press leaves before the button has the name that the first one gives it.
    button.emit_clicked();
    button.emit_clicked();
    hand.shows("3 presses").await;
    hand.focused("Choices").await;
    assert!(shown("Pick").is_none(), "the second press closes the menu");
    hand.0.close();
}

#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn seeded_a_renamed_button_stays_and_takes_a_second_press() {
    let name = "layers::tests::seeded_a_renamed_button_stays_and_takes_a_second_press";
    in_window(
        name,
        contract::compile(RENAMED).unwrap(),
        press_a_renamed_button(),
    );
}

async fn use_named_anchors() {
    let hand = Hand::opened("Row A").await;
    let place = |text: &str| {
        let label = labelled(hand.0.upcast_ref(), text).unwrap_or_else(|| panic!("no {text}"));
        bounds(&label.parent().unwrap(), &hand.0).unwrap()
    };
    let stands = async |item: &str, x: i32, y: i32| {
        let mut at = [0; 2];
        for _ in 0..250 {
            at.copy_from_slice(&place(item)[..2]);
            if at == [x, y] {
                return;
            }
            glib::timeout_future(Duration::from_millis(20)).await;
        }
        panic!("{item} is at {at:?}, not at {:?}", [x, y]);
    };
    // A name changes neither the clicks nor the clip of its box.
    let row = labelled(hand.0.upcast_ref(), "Row A").unwrap().parent();
    assert_eq!(row.unwrap().overflow(), gtk4::Overflow::Visible);
    for row in ["A", "B"] {
        let [x, y, _, h] = place(&format!("Row {row}"));
        let (open, item) = (format!("Open {row}"), format!("Pick {row}"));
        hand.click("1", &open).await;
        hand.focused(&item).await;
        stands(&item, x, y + h).await;
        hand.key("Escape").await;
        hand.focused(&open).await;
    }
    let [x, y, w, h] = place("Open late");
    hand.click("1", "Open late").await;
    hand.focused("Drop").await;
    stands("Drop", x + w, y + h).await;
    hand.click("1", "Drop").await;
    stands("Drop", x, y + h).await;
    hand.key("Escape").await;
    hand.focused("Open late").await;
    // A box outside its scroll port does not show.
    let [x, y, _, h] = place("Open below");
    hand.click("1", "Open below").await;
    hand.focused("Stay").await;
    stands("Stay", x, y + h).await;
    hand.0.close();
}

#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn seeded_a_context_menu_answers_a_real_pointer_and_keyboard() {
    let name = "layers::tests::seeded_a_context_menu_answers_a_real_pointer_and_keyboard";
    in_window(
        name,
        contract::compile(WINDOW).unwrap(),
        use_context_menus(),
    );
}

#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn a_menu_opens_at_its_named_box_in_a_real_window() {
    let name = "layers::tests::a_menu_opens_at_its_named_box_in_a_real_window";
    let source = include_str!("../../tests/desktop/anchors.contract");
    in_window(
        name,
        contract::compile(source).unwrap(),
        use_named_anchors(),
    );
}

pub(in crate::desktop) fn in_window(
    name: &str,
    plan: exact_plan::Plan,
    hand: impl std::future::Future<Output = ()> + 'static,
) {
    in_app(name, plan, hand, |app, plan| {
        start::show::<false, ()>(app, plan, LaunchUrl::default(), false, |_| Ok(()))
    });
}

/// Run an app in a process of its own, with `hand` beside it.
pub(in crate::desktop) fn in_app(
    name: &str,
    plan: exact_plan::Plan,
    hand: impl std::future::Future<Output = ()> + 'static,
    run: impl FnOnce(api::App, exact_plan::Plan) -> Result<(), String>,
) {
    let describe = |root: &std::path::Path| api::describe(root, &plan, false).unwrap();
    alone(name, hand, describe, |app| run(app, plan.clone()));
}

fn alone(
    name: &str,
    hand: impl std::future::Future<Output = ()> + 'static,
    describe: impl FnOnce(&std::path::Path) -> api::App,
    run: impl FnOnce(api::App) -> Result<(), String>,
) {
    // GTK belongs to one thread, and the window runs the main loop of its process.
    if std::env::var_os("EXACT_TEST_LAUNCH").is_none() {
        let status = std::process::Command::new(std::env::current_exe().unwrap())
            .arg(format!("desktop::{name}"))
            .args(["--exact", "--ignored", "--nocapture"])
            .env("EXACT_TEST_LAUNCH", "window")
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
    let root = tempfile::tempdir().unwrap();
    let mut app = describe(root.path());
    app.name = format!("Menus-{}", std::process::id());
    glib::MainContext::default().spawn_local(hand);
    run(app).unwrap();
}

/// Notes that the app's Rust crate returns. The answer for the second page waits for the test.
#[cfg(feature = "queries")]
mod queried {
    use super::*;
    use crate::{Answer, Calls};
    use exact_plan::Value;
    use std::sync::{Arc, Mutex};

    const NOTES: &str = r#"type Note = { id: string, title: string }
component App:
  state page = 1
  state aimed = "none"
  state renamed = "none"
  resource notes = notes(page) as shape Note[]
  action next:
    page = page + 1
  action aim(id: string):
    aimed = id
  action rename:
    renamed = aimed
  view:
    column width=300 height=300:
      button "Next" press=next width=80
      for note in notes key=note.id:
        row width=300 height=40 contextmenu=aim(note.id) contextPopover="actions":
          button note.title press=next width=100
      text `Aimed ${aimed}`
      text `Renamed ${renamed}`
      column id="actions" popover="auto" role="menu" position="absolute":
        button "Rename" role="menuitem" press=rename popovertarget="actions" popovertargetaction="hide"
"#;

    #[derive(Clone, Default)]
    struct Pages(Arc<Mutex<Option<Answer>>>);

    fn notes(titles: [&str; 2]) -> Result<Value, String> {
        let note = |title: &str| Value::record(vec![Value::str(title), Value::str(title)]);
        Ok(Value::list(titles.map(note).to_vec()))
    }

    impl Calls for Pages {
        fn call(&mut self, _: &str, page: &[Value], answer: Answer) {
            if page == [Value::Number(1.)] {
                answer.give(notes(["Tea", "Rice"]));
            } else {
                *self.0.lock().unwrap() = Some(answer);
            }
        }
    }

    async fn use_returned_rows(pages: Pages) {
        let hand = Hand::opened("Tea").await;
        hand.click("3", "Rice").await;
        hand.focused("Rename").await;
        hand.key("Return").await;
        hand.shows("Renamed Rice").await;
        let tea = labelled(hand.0.upcast_ref(), "Tea").unwrap();
        tea.parent().unwrap().grab_focus();
        hand.key("Menu").await;
        hand.focused("Rename").await;
        hand.key("Return").await;
        hand.shows("Renamed Tea").await;

        // The rows stay until the answer for the next page arrives.
        hand.click("1", "Next").await;
        hand.click("3", "Rice").await;
        hand.shows("Aimed Rice").await;
        hand.focused("Rename").await;
        let answer = pages.0.lock().unwrap().take().unwrap();
        answer.give(notes(["Milk", "Salt"]));
        hand.shows("Salt").await;
        hand.key("Return").await;
        glib::timeout_future(Duration::from_millis(200)).await;
        assert!(labelled(hand.0.upcast_ref(), "Rename").is_none());
        hand.shows("Renamed Tea").await;
        hand.click("3", "Milk").await;
        hand.focused("Rename").await;
        hand.key("Return").await;
        hand.shows("Renamed Milk").await;
        hand.0.close();
    }

    #[test]
    #[ignore = "requires an isolated X11 display with xdotool"]
    fn seeded_a_returned_row_opens_its_context_menu_and_a_new_answer_closes_it() {
        let name = "layers::tests::queried::seeded_a_returned_row_opens_its_context_menu_and_a_new_answer_closes_it";
        let root = tempfile::tempdir().unwrap();
        let write = |name: &str, text: &str| std::fs::write(root.path().join(name), text).unwrap();
        write(
            "app.json",
            r#"{"app":{"id":"org.example.notes","name":"Notes"}}"#,
        );
        write("app.contract", NOTES);
        let plan = contract::compile_path(&root.path().join("app.contract")).unwrap();
        let pages = Pages::default();
        let describe = |_: &std::path::Path| {
            let app = api::live::describe(root.path(), &plan, false, "sample").unwrap();
            assert_eq!(app.provider(&plan), api::Provider::Queries);
            app
        };
        alone(name, use_returned_rows(pages.clone()), describe, |app| {
            let catalogue = vector::decode(&app).unwrap();
            let entry = LaunchUrl::default();
            facts::resource_window(app, plan.clone(), entry, false, catalogue, pages)
        });
    }
}
