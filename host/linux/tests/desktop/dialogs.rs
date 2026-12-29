//! A dialog in a real window, over the page that it blocks.
use super::*;

/// A window whose page scrolls under the dialog, as in an app.
fn window() -> WindowState {
    let mut state = super::semantics::button_window(mpsc::channel().0);
    let root = state
        .fixed
        .parent()
        .and_downcast::<gtk4::Overlay>()
        .unwrap();
    root.set_child(Some(&state.body));
    state.body.set_child(Some(&state.fixed));
    state.window.set_default_size(400, 300);
    state
}

const MODAL_ROUTE: &str = r##"routes nav:
  home "/":
    edit "/edit" modal
component App:
  state locked = false
  action open:
    showModal("card")
  action edit:
    locked = true
    nav = push(nav, "/edit")
  view:
    column inert=locked id="page" testId="page" background-color="#eeeeee":
      button "Open" press=open testId="open"
      dialog id="card" aria-label="Card" width=200:
        column id="box" testId="box" background-color="#ffffff":
          for entry in stack(nav) key=entry.id:
            column navigationKey=`${entry.id}`:
              button "Edit" press=edit testId=entry.name
"##;

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_a_modal_route_in_a_dialog_works_over_an_inert_page() {
    let mut host = super::motion::boot(MODAL_ROUTE);
    host.frame().unwrap();
    host.press(host.find("open").unwrap()).unwrap();
    host.frame().unwrap();
    host.press(host.find("home").unwrap()).unwrap();
    let [page, open, frame, home, edit] =
        ["page", "open", "box", "home", "edit"].map(|id| host.find(id).unwrap());
    let mut state = window();
    for frame in replies_with::<true>(host, [Action::End], Options::default()) {
        state.present(frame).unwrap();
    }
    state.window.present();
    composition::wait_for_editor_frame(&state.window);
    let widget = |node| {
        let mut all = state.widgets.iter();
        let found = all.find(|(t, _)| t.node == node);
        found.map(|(_, n)| n.widget.clone())
    };
    let card = state.card.popup();
    let edit = widget(edit).unwrap();
    assert!(edit.is_ancestor(card), "the dialog holds its content");
    assert!(widget(frame).unwrap().is_ancestor(card));
    assert!(edit.is_sensitive() && edit.is_mapped());
    assert!(!widget(open).unwrap().is_sensitive());
    assert!(!widget(page).unwrap().is_sensitive());
    assert!(widget(home).is_none_or(|w| !w.is_sensitive()));
    state.window.destroy();
}

const FADE: &str = r##"keyframes arrive:
  from opacity=0
component App:
  state shown = true
  action open:
    shown = true
    showModal("card")
  action fade:
    shown = false
  action leave:
    close("card")
  view:
    column:
      button "Open" press=open testId="open"
      dialog id="card" aria-label="Card" width=200 opacity=(shown ? 1 : 0) transition="opacity 200ms linear" animation="arrive 400ms linear":
        column background-color="#ffffff" testId="box":
          button "Fade" press=fade testId="fade"
          button "Close" press=leave testId="close"
"##;

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_a_dialog_fades_while_it_blocks_the_page() {
    let host = super::motion::boot(FADE);
    let [open, fade, close] = ["open", "fade", "close"].map(|id| super::target(&host, id));
    // The dialog has a visit of its own.
    let [fade, close] = [fade, close].map(|t| Target { visit: 2, ..t });
    let filled = host.find("box").unwrap();
    let presses = [open, fade, close, open].into_iter();
    let actions = (1..)
        .zip(presses)
        .flat_map(|(n, press)| [Action::Presented(n), Action::Press(press)]);
    let frames = replies_with::<true>(host, actions.chain([Action::End]), Options::default());
    let mut frames = frames.into_iter();
    let mut state = window();
    let player = super::super::motion::player(&state.window, None);
    player.held.set(true);
    state.motion = Some(Box::new(player.clone()));
    state.present(frames.next().unwrap()).unwrap();
    state.window.present();
    composition::wait_for_editor_frame(&state.window);
    let opener = state.widgets[&open].widget.clone();
    assert!(opener.grab_focus());
    let focus = |state: &WindowState| gtk4::prelude::GtkWindowExt::focus(&state.window);
    let opacity = |state: &WindowState, now: f64| {
        player.step(now);
        let card = state.card.popup().ancestor(gtk4::Frame::static_type());
        (card.unwrap().opacity() * 100.).round()
    };

    let frame = frames.next().unwrap();
    let filled = frame.controls.iter().find(|c| c.target.node == filled);
    assert!(
        filled.unwrap().background.is_some(),
        "nothing of it is in the frame below"
    );
    state.present(frame).unwrap();
    assert_eq!(opacity(&state, 10.), 0.);
    assert!(state.card.is_open() && !opener.is_sensitive());
    assert!(focus(&state).is_none_or(|w| w.is_ancestor(state.card.popup())));
    assert_eq!(opacity(&state, 10.1), 25.);
    assert!(!opener.is_sensitive());
    assert_eq!(opacity(&state, 10.4), 100.);

    state.present(frames.next().unwrap()).unwrap();
    assert_eq!(opacity(&state, 11.), 100.);
    assert_eq!(opacity(&state, 11.1), 50.);
    assert!(state.card.is_open() && !opener.is_sensitive());
    assert_eq!(opacity(&state, 11.2), 0.);

    state.present(frames.next().unwrap()).unwrap();
    assert!(!state.card.is_open() && opener.is_sensitive());
    assert!(
        focus(&state).is_some_and(|w| w == opener),
        "{:?}",
        focus(&state)
    );

    // A dialog that opens again starts over.
    state.present(frames.next().unwrap()).unwrap();
    assert_eq!(opacity(&state, 12.), 0.);
    assert_eq!(opacity(&state, 12.2), 50.);
    state.window.destroy();
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_a_dialog_shows_an_opacity_that_never_moves() {
    let source = FADE.replace(
        "transition=\"opacity 200ms linear\" animation=\"arrive 400ms linear\"",
        "",
    );
    let source = source.replace("shown ? 1 : 0", "shown ? 0.5 : 1");
    let host = super::motion::boot(&source);
    let actions = [
        Action::Presented(1),
        Action::Press(super::target(&host, "open")),
        Action::End,
    ];
    let mut state = window();
    for frame in replies_with::<false>(host, actions, Options::default()) {
        state.present(frame).unwrap();
    }
    let card = state.card.popup().ancestor(gtk4::Frame::static_type());
    assert_eq!((card.unwrap().opacity() * 100.).round(), 50.);
    state.window.destroy();
}
