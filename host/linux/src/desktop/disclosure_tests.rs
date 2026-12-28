use super::super::layers::tests::{in_window, labelled, Hand};
use super::*;
use gtk4::{prelude::GtkWindowExt, TextView};
use std::time::Duration;

const SOURCE: &str = include_str!("../../tests/desktop/disclosure.contract");

fn plan(source: &str) -> exact_plan::Plan {
    let root = tempfile::tempdir().unwrap();
    let path = root.path().join("app.contract");
    std::fs::write(&path, source).unwrap();
    match contract::compile_path_ported_for_target(&path, "linux") {
        Ok(contract::PortCompiled::Ordinary(plan, _)) => plan,
        Ok(_) => panic!("expected an ordinary plan"),
        Err(e) => panic!("{} {}", e[0].id, e[0].message),
    }
}

/// The first widget of a type in `widget`, in order.
fn first<W: IsA<Widget>>(widget: &Widget) -> Option<W> {
    if let Some(found) = widget.downcast_ref::<W>() {
        return Some(found.clone());
    }
    std::iter::successors(widget.first_child(), |w| w.next_sibling()).find_map(|w| first(&w))
}

/// Whether the arrow of a closed summary points right: its tip, at mid height, is to the right
/// of its corners.
fn points_right(hand: &Hand, summary: &Widget) -> bool {
    let icon = first::<gtk4::Image>(summary).unwrap();
    assert_eq!((icon.width(), icon.height()), (16, 16));
    let frame = gtk4::Snapshot::new();
    gtk4::WidgetPaintable::new(Some(&icon)).snapshot(&frame, 16., 16.);
    let picture = hand.0.renderer().unwrap().render_texture(
        frame.to_node().unwrap(),
        Some(&gtk4::graphene::Rect::new(0., 0., 16., 16.)),
    );
    let mut pixels = [0; 16 * 16 * 4];
    picture.download(&mut pixels, 16 * 4);
    let middles = pixels.chunks(16 * 4).filter_map(|row| {
        let ink = (0..16).filter(|x| row[x * 4 + 3] > 127);
        let (count, sum) = ink.fold((0, 0), |(n, sum), x| (n + 1, sum + x));
        (count > 0).then(|| sum as f32 / count as f32)
    });
    let middles = middles.collect::<Vec<_>>();
    middles[middles.len() / 2] > middles[0]
}

async fn use_disclosures() {
    let hand = Hand::opened("Add note").await;
    let root = hand.0.clone().upcast::<Widget>();
    let label = |text: &str| labelled(&root, text).unwrap_or_else(|| panic!("no {text}"));
    let button = |text: &str| label(text).ancestor(gtk4::Button::static_type()).unwrap();
    let until = async |what: &str, ready: &dyn Fn() -> bool| {
        for _ in 0..250 {
            if ready() {
                return;
            }
            glib::timeout_future(Duration::from_millis(20)).await;
        }
        panic!("{what}: the focus is on {:?}", GtkWindowExt::focus(&hand.0));
    };
    let editor = || first::<TextView>(&root).filter(|v| v.is_mapped());
    let top = |text: &str| label(text).compute_bounds(&root).unwrap().y();
    let on = |w: &Widget| GtkWindowExt::focus(&hand.0).as_ref() == Some(w);

    let note = button("Add note");
    assert!(editor().is_none());
    assert_eq!(
        top("Below") - top("Add note"),
        top("Add note") - top("Above")
    );

    // The whole summary is one control.
    let below = top("Below");
    hand.click_in("1", &note, 0.97).await;
    until("the first click", &|| editor().is_some()).await;
    hand.shows("1 turns").await;
    let arrow = |summary: &Widget| first::<gtk4::Image>(summary).unwrap().icon_name();
    assert_eq!(arrow(&note).as_deref(), Some("pan-down-symbolic"));
    until("room for the content", &|| top("Below") - below >= 60.).await;

    // Content that closes while it has the focus gives it to the summary.
    let field = editor().unwrap();
    field.grab_focus();
    hand.run(&["type", "Oat milk"]).await;
    let text = |field: &TextView| {
        let (a, z) = field.buffer().bounds();
        field.buffer().text(&a, &z, true)
    };
    until("typing", &|| text(&field) == "Oat milk").await;
    let buffer = field.buffer();
    buffer.select_range(&buffer.iter_at_offset(1), &buffer.iter_at_offset(3));
    let flip = button("Flip").downcast::<gtk4::Button>().unwrap();
    flip.emit_clicked();
    until("the focus returns", &|| on(&note)).await;
    assert!(editor().is_none());
    assert_eq!(arrow(&note).as_deref(), Some("pan-end-symbolic"));

    // Space and Return each press it once, and a held key presses it once.
    hand.key("space").await;
    until("Space", &|| editor().is_some()).await;
    hand.shows("2 turns").await;
    let field = editor().unwrap();
    assert_eq!(text(&field), "Oat milk");
    let selected = field
        .buffer()
        .selection_bounds()
        .map(|(a, z)| (a.offset(), z.offset()));
    assert_eq!(selected, Some((1, 3)));
    assert!(field.buffer().can_undo());
    assert!(on(&note));
    glib::timeout_future(Duration::from_millis(400)).await;
    hand.key("Return").await;
    until("Return", &|| editor().is_none()).await;
    hand.shows("3 turns").await;
    glib::timeout_future(Duration::from_millis(400)).await;
    hand.run(&["keydown", "space"]).await;
    glib::timeout_future(Duration::from_millis(1500)).await;
    hand.run(&["keyup", "space"]).await;
    hand.shows("4 turns").await;
    assert!(editor().is_some());

    // The editor still tells the app what a person types, and Undo takes it back.
    let field = editor().unwrap();
    field.grab_focus();
    hand.key("End").await;
    hand.run(&["type", "!"]).await;
    until("more typing", &|| text(&field) == "Oat milk!").await;
    hand.key("ctrl+z").await;
    until("Undo", &|| text(&field) != "Oat milk!").await;

    // Focus elsewhere stays.
    hand.click_in("1", &first::<Entry>(&root).unwrap().upcast(), 0.5)
        .await;
    let other = GtkWindowExt::focus(&hand.0).unwrap();
    for shown in [false, true, false] {
        flip.emit_clicked();
        until("the state opens and closes it", &|| {
            editor().is_some() == shown
        })
        .await;
        assert!(on(&other));
    }
    hand.shows("4 turns").await;
    until("the rows move back", &|| top("Below") == below).await;

    // The app can keep it closed.
    hand.click_in("1", &button("Shut"), 0.5).await;
    hand.shows("14 turns").await;
    assert!(labelled(&root, "Never").is_none());

    // A checkbox in the summary keeps its own click, and the arrow mirrors.
    let terms = button("Terms");
    let agree = first::<gtk4::CheckButton>(&terms).unwrap();
    hand.click_in("1", agree.upcast_ref(), 0.5).await;
    hand.shows("Agreed").await;
    assert!(
        labelled(&root, "Content").is_none(),
        "the checkbox opened the section"
    );
    let icon = first::<gtk4::Image>(&terms).unwrap();
    let at = icon.compute_bounds(&terms).unwrap().x();
    assert!(at > terms.width() as f32 / 2., "the arrow is at {at}");
    assert!(points_right(&hand, &button("Shut")));
    assert!(!points_right(&hand, &terms));
    hand.click_in("1", &label("Terms"), 0.5).await;
    hand.shows("Content").await;

    // Two sections close together, and only the outer summary still shows.
    let content = button("Inner").parent().unwrap();
    let deep = std::iter::successors(content.last_child(), |w| w.prev_sibling())
        .find_map(|w| {
            first::<Entry>(&w).filter(|e| e.placeholder_text().as_deref() == Some("Deep"))
        })
        .unwrap();
    deep.grab_focus();
    hand.run(&["type", "deep"]).await;
    until("typing in the inner field", &|| deep.text() == "deep").await;
    deep.select_region(3, 1);
    terms.downcast_ref::<gtk4::Button>().unwrap().emit_clicked();
    until("the focus returns to the outer summary", &|| on(&terms)).await;
    assert!(labelled(&root, "Content").is_none());
    hand.click_in("1", &label("Terms"), 0.5).await;
    hand.shows("Content").await;
    let line = deep.delegate().and_downcast::<gtk4::Text>().unwrap();
    assert_eq!(line.selection_bounds(), Some((1, 3)));
    assert_eq!(line.selection_bound(), 3);

    // A caret comes back too.
    deep.grab_focus();
    deep.set_position(2);
    terms.downcast_ref::<gtk4::Button>().unwrap().emit_clicked();
    until("the focus returns again", &|| on(&terms)).await;
    hand.click_in("1", &label("Terms"), 0.5).await;
    hand.shows("Content").await;
    assert_eq!((line.selection_bounds(), line.position()), (None, 2));

    // The boxes around a section leave with its content, and its summary still gets the focus.
    let stow = button("Stow").downcast::<gtk4::Button>().unwrap();
    stow.emit_clicked();
    until("the tips", &|| editor().is_some()).await;
    for turns in [114, 214, 314, 414] {
        editor().unwrap().grab_focus();
        stow.emit_clicked();
        until("the tips close", &|| editor().is_none()).await;
        hand.key("space").await;
        hand.shows(&format!("{turns} turns")).await;
        assert!(editor().is_some());
    }
    hand.0.close();
}

#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn a_disclosure_opens_and_returns_the_focus_in_a_real_window() {
    let name = "disclosure::tests::a_disclosure_opens_and_returns_the_focus_in_a_real_window";
    in_window(name, plan(SOURCE), use_disclosures());
}

const REGROUPED: &str = r#"component App:
  state grouped = false
  state open = true
  state presses = 0
  state draft = "Oats"
  state agree = false
  action turn:
    grouped = !grouped
  action unfold(e: ToggleEvent):
    open = e.newState == "open"
  action count:
    presses = presses + 1
  view:
    column width=360 height=300:
      column role=(grouped ? "group" : "none") aria-label="Shopping" width="100%":
        button press=count:
          column:
            text "Add"
            text "milk"
        column role=(grouped ? "list" : "group") aria-label="Fields":
          input bind=draft aria-label="Draft"
        details open=open toggle=unfold width="100%":
          summary:
            text "Notes"
            input type="checkbox" bind=agree aria-label="Agree"
          text "Content"
      button "Turn" press=turn
      text (agree ? "Agreed" : "Not agreed")
      text `${presses} presses, ${grouped ? "grouped" : "loose"}`
"#;

/// The labels in `widget` that a person sees.
fn captions(widget: &Widget) -> Vec<String> {
    if !widget.is_mapped() {
        return Vec::new();
    }
    if let Some(label) = widget.downcast_ref::<Label>() {
        return vec![label.text().into()];
    }
    std::iter::successors(widget.first_child(), |w| w.next_sibling())
        .flat_map(|w| captions(&w))
        .collect()
}

/// Whether assistive technology reads `name` for the widget.
fn named(widget: &Widget, name: &std::ffi::CStr) -> bool {
    use gtk4::ffi;
    // SAFETY: GTK takes one string for this property and returns null when it matches.
    let wrong: Option<glib::GString> = unsafe {
        glib::translate::from_glib_full(ffi::gtk_test_accessible_check_property(
            widget.upcast_ref::<gtk4::Accessible>().as_ptr(),
            ffi::GTK_ACCESSIBLE_PROPERTY_LABEL,
            name.as_ptr(),
        ))
    };
    if let Some(wrong) = &wrong {
        eprintln!("the name is {wrong}");
    }
    wrong.is_none()
}

async fn regroup() {
    let hand = Hand::opened("0 presses, loose").await;
    let root = hand.0.clone().upcast::<Widget>();
    let turn = labelled(&root, "Turn").unwrap();
    let turn = turn.ancestor(Button::static_type()).unwrap();
    let field = first::<Entry>(&root).unwrap();
    field.grab_focus();
    field.select_region(1, 3);
    for (turns, state) in ["loose", "grouped", "loose"].into_iter().enumerate() {
        if turns > 0 {
            turn.downcast_ref::<Button>().unwrap().emit_clicked();
        }
        hand.shows(&format!("{turns} presses, {state}")).await;
        let label =
            labelled(&root, "milk").unwrap_or_else(|| panic!("{state}: {:?}", captions(&root)));
        let add = label.ancestor(Button::static_type()).unwrap();
        assert_eq!(captions(&add), ["Add", "milk"], "{state}");
        assert!(named(&add, c"Add milk"), "{state}");
        let shown = captions(&root);
        for text in ["Notes", "Content"] {
            assert_eq!(
                shown.iter().filter(|t| *t == text).count(),
                1,
                "{text}, {state}: {shown:?}"
            );
        }
        // The field keeps the focus and what is selected.
        let now = first::<Entry>(&root).unwrap();
        assert_eq!(now.selection_bounds(), Some((1, 3)), "{state}");
        assert!(now.delegate().unwrap().has_focus(), "{state}");
        hand.click_in("1", &label, 0.5).await;
        hand.shows(&format!("{} presses, {state}", turns + 1)).await;
        now.grab_focus();
        now.select_region(1, 3);
    }
    // A checkbox in the summary takes its own click.
    let agree = first::<gtk4::CheckButton>(&root).unwrap();
    hand.click_in("1", agree.upcast_ref(), 0.5).await;
    hand.shows("Agreed").await;
    hand.shows("Content").await;
    let add = || {
        let label = labelled(&root, "milk").unwrap();
        label.ancestor(Button::static_type()).unwrap()
    };
    add().grab_focus();
    turn.downcast_ref::<Button>().unwrap().emit_clicked();
    hand.shows("3 presses, grouped").await;
    assert_eq!(GtkWindowExt::focus(&hand.0), Some(add()));
    hand.0.close();
}

#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn a_button_keeps_its_caption_when_the_box_around_it_gains_a_role() {
    let name = "disclosure::tests::a_button_keeps_its_caption_when_the_box_around_it_gains_a_role";
    in_window(name, plan(REGROUPED), regroup());
}

const MOVED: &str = r#"component App:
  state grouped = false
  state open = true
  state turns = 0
  state log = ""
  state draft = "Oats"
  state place = "Shelf"
  state notes = "Two bags"
  state agree = false
  action turn:
    grouped = !grouped
    turns = turns + 1
  action leave:
    grouped = !grouped
    turns = turns + 1
    blur()
  action unfold(e: ToggleEvent):
    open = e.newState == "open"
  action enter:
    log = log + "F"
  action exit:
    log = log + "B"
  view:
    column width=360 height=400:
      button "Turn" press=turn
      button "Leave" press=leave
      text `${turns} turns, ${log}`
      text (agree ? "Agreed" : "Not agreed")
      column role=(grouped ? "list" : "group") aria-label="Fields" width="100%":
        input bind=draft focus=enter blur=exit aria-label="Draft"
        column role="group" aria-label="Inner":
          input bind=place aria-label="Place"
          textarea bind=notes aria-label="Notes" height=60
      column role=(grouped ? "group" : "none") aria-label="More" width="100%":
        details open=open toggle=unfold width="100%":
          summary:
            row role="group" aria-label="Terms":
              text "Terms"
              input type="checkbox" bind=agree aria-label="Agree"
          text "Content"
"#;

async fn move_what_is_inside() {
    let hand = Hand::opened("Terms").await;
    let root = hand.0.clone().upcast::<Widget>();
    let press = |text: &str| {
        let button = labelled(&root, text).unwrap();
        let button = button.ancestor(Button::static_type()).unwrap();
        button.downcast::<Button>().unwrap().emit_clicked();
    };
    let line = |text: &str| labelled(&root, text).and_downcast::<gtk4::Text>().unwrap();

    // The focus stays in the field, so the app hears of no other focus.
    line("Oats").grab_focus();
    for turns in 1..4 {
        press("Turn");
        hand.shows(&format!("{turns} turns, F")).await;
        assert!(line("Oats").has_focus());
    }
    // The app takes the focus away while the field moves. The next turn shows what it heard.
    press("Leave");
    hand.shows("4 turns, FB").await;
    press("Turn");
    hand.shows("5 turns, FB").await;
    assert!(!line("Oats").has_focus());

    // A box that moves takes the selections in it along.
    let place = line("Shelf");
    place.grab_focus();
    place.select_region(3, 1);
    press("Turn");
    hand.shows("6 turns, FB").await;
    assert_eq!(line("Shelf"), place);
    assert_eq!(place.selection_bounds(), Some((1, 3)));
    assert_eq!(place.selection_bound(), 3);
    assert!(place.has_focus());
    let notes = first::<TextView>(&root).unwrap();
    notes.grab_focus();
    let buffer = notes.buffer();
    buffer.select_range(&buffer.iter_at_offset(2), &buffer.iter_at_offset(5));
    press("Turn");
    hand.shows("7 turns, FB").await;
    let selected = buffer.selection_bounds();
    let selected = selected.map(|(a, z)| (a.offset(), z.offset()));
    assert_eq!(selected, Some((2, 5)));
    assert!(notes.has_focus());

    // A checkbox deep in a summary takes its own click in the summary's new widget too.
    let agree = first::<gtk4::CheckButton>(&root).unwrap();
    for _ in 0..250 {
        // Before its layout, the new summary is at the top of the window.
        if agree.compute_bounds(&root).unwrap().y() > 0. {
            break;
        }
        glib::timeout_future(Duration::from_millis(20)).await;
    }
    hand.click_in("1", agree.upcast_ref(), 0.5).await;
    hand.shows("Agreed").await;
    assert!(labelled(&root, "Content").is_some());
    hand.0.close();
}

#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn a_box_that_changes_its_role_keeps_the_edits_and_clicks_inside() {
    let name = "disclosure::tests::a_box_that_changes_its_role_keeps_the_edits_and_clicks_inside";
    in_window(name, plan(MOVED), move_what_is_inside());
}
