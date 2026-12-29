//! A key waits for the app's decision off the GTK call stack.
use super::*;
use futures_channel::oneshot;
use glib::Propagation::{Proceed, Stop};
use std::collections::HashSet;

pub(super) struct Stroke {
    pub name: String,
    pub held: crate::Held,
    pub repeat: bool,
    pub locks: u8,
}

pub(super) struct Watch {
    keys: gtk4::EventControllerLegacy,
    signals: Option<[glib::SignalHandlerId; 2]>,
    task: glib::JoinHandle<()>,
    scope: Rc<Cell<Scope>>,
}

impl Drop for Watch {
    fn drop(&mut self) {
        self.task.abort();
        if let (Some(window), Some(signals)) = (self.keys.widget(), self.signals.take()) {
            window.remove_controller(&self.keys);
            for signal in signals {
                window.disconnect(signal);
            }
        }
    }
}

#[derive(Clone, Copy)]
struct Scope {
    visit: u64,
    menu: bool,
    hint: bool,
}

pub(super) struct Mount {
    receipt: u64,
    listen: Option<bool>,
    scope: Scope,
}

impl Mount {
    pub fn read(frame: &Frame) -> Self {
        Self {
            receipt: frame.receipt.id,
            listen: frame.watch_keys,
            scope: Scope {
                visit: frame.visits[1],
                menu: frame.layers.menu_open(),
                hint: frame.layers.hint_open(),
            },
        }
    }

    pub fn apply(
        self,
        state: &WindowState,
        watch: &mut Option<Watch>,
        escape: &Rc<screen::Escape>,
    ) {
        if state.receipt.get().id != self.receipt {
            return;
        }
        if self.listen == Some(false) {
            *watch = None;
        } else if self.listen == Some(true) && watch.is_none() {
            *watch = Some(attach(state, escape.clone(), self.scope));
        }
        if let Some(watch) = watch {
            watch.scope.set(self.scope);
        }
    }
}

fn attach(state: &WindowState, escape: Rc<screen::Escape>, initial: Scope) -> Watch {
    let window = &state.window;
    let editors = state.editors.clone();
    let input = state.input.clone();
    let scope = Rc::new(Cell::new(initial));
    let current = scope.clone();
    let owner = window.downgrade();
    let focus = Rc::new(Cell::new(0_u64));
    let serial = focus.clone();
    let changed = move |_: &Window| serial.set(serial.get() + 1);
    let moved = window.connect_focus_widget_notify(changed.clone());
    let target = move || {
        let window = owner
            .upgrade()
            .filter(|w| w.is_active() && w.is_sensitive())?;
        let scope = current.get();
        if scope.menu {
            return None;
        }
        // A page or dialog without focus still takes keys. Leave title bar controls to GTK.
        let node = match gtk4::prelude::GtkWindowExt::focus(&window) {
            Some(_) => Some(native::focused_node(&window)?),
            None => None,
        };
        Some((scope.visit, node, focus.get()))
    };
    let keys = gtk4::EventControllerLegacy::new();
    keys.set_propagation_phase(gtk4::PropagationPhase::Capture);
    let (send, mut events) = unbounded();
    let down = Rc::new(RefCell::new(HashSet::new()));
    let held = down.clone();
    let passing = Rc::new(Cell::new(false));
    let replay = passing.clone();
    let focused = target.clone();
    let active = window.connect_is_active_notify(move |window| {
        changed(window);
        held.borrow_mut().clear();
    });
    let weak = window.downgrade();
    let front = scope.clone();
    #[cfg(feature = "transfers")]
    let transfers = state.transfers.clone();
    keys.connect_event(move |_, event| {
        let Some(key) = event
            .downcast_ref::<gdk::KeyEvent>()
            .filter(|_| !passing.get())
        else {
            return Proceed;
        };
        let code = key.keycode();
        let press = if event.event_type() == gdk::EventType::KeyPress {
            let Some(owner) = focused() else {
                return Proceed;
            };
            let Some(window) = weak.upgrade() else {
                return Proceed;
            };
            #[cfg(feature = "transfers")]
            if key.keyval() == gdk::Key::Escape && transfers.dragging() {
                return Proceed;
            }
            let field = gtk4::prelude::GtkWindowExt::focus(&window);
            if key.keyval() == gdk::Key::Escape && (front.get().hint || escape.owns(&window))
                || editors.composing(&window)
                || field.as_ref().is_some_and(secure)
            {
                return Proceed;
            }
            let Some(name) = name(key.keyval()) else {
                return Proceed;
            };
            Some((
                owner,
                Stroke {
                    name,
                    held: native::aim::held(event),
                    repeat: !down.borrow_mut().insert(code),
                    locks: native::aim::locks(event),
                },
            ))
        } else if down.borrow_mut().remove(&code) {
            None
        } else {
            return Proceed;
        };
        let _ = send.unbounded_send((code, event.clone(), press));
        Stop
    });
    // Intercept before the window's other controllers so they see a permitted key once.
    window.add_controller(keys.clone());
    // A release must not overtake its press. Run GTK's default before offering the
    // next press to the worker so a field's edit reaches the app first.
    let task = glib::spawn_future_local(async move {
        // Tab and activation can move focus. Only a press GTK saw needs its release.
        let mut replayed = HashSet::new();
        while let Some((code, event, press)) = events.next().await {
            if let Some((owner, stroke)) = press {
                if !stroke.repeat {
                    replayed.remove(&code);
                }
                if target() != Some(owner) {
                    continue;
                }
                let (answer, prevented) = oneshot::channel();
                if input
                    .send(Action::Key(owner.0, owner.1, stroke, answer))
                    .is_err()
                {
                    break;
                }
                if prevented.await != Ok(false) || target() != Some(owner) {
                    continue;
                }
            } else if !replayed.remove(&code) {
                continue;
            }
            if let Some(surface) = event.surface() {
                if event.event_type() == gdk::EventType::KeyPress {
                    replayed.insert(code);
                }
                replay.set(true);
                // GdkSurface::event takes a G_TYPE_POINTER borrowed for the signal.
                let pointer = event.as_ptr().cast::<std::ffi::c_void>();
                surface.emit_by_name::<bool>("event", &[&pointer]);
                replay.set(false);
            }
        }
    });
    Watch {
        keys,
        signals: Some([moved, active]),
        task,
        scope,
    }
}

pub(super) fn secure(widget: &Widget) -> bool {
    let purpose = widget
        .downcast_ref::<gtk4::Text>()
        .map(|f| f.input_purpose())
        .or_else(|| {
            widget
                .downcast_ref::<gtk4::TextView>()
                .map(|f| f.input_purpose())
        });
    purpose == Some(gtk4::InputPurpose::Password)
}

fn name(key: gdk::Key) -> Option<String> {
    use gdk::Key as K;
    let name = match key {
        K::Shift_L | K::Shift_R => "Shift",
        K::Control_L | K::Control_R => "Control",
        K::Alt_L | K::Alt_R => "Alt",
        K::Hyper_L | K::Hyper_R => "Hyper",
        K::Meta_L | K::Meta_R | K::Super_L | K::Super_R => "Meta",
        K::ISO_Level3_Shift => "AltGraph",
        K::Caps_Lock => "CapsLock",
        K::Num_Lock => "NumLock",
        K::Scroll_Lock => "ScrollLock",
        K::Escape => "Escape",
        K::Insert | K::KP_Insert => "Insert",
        K::Menu => "ContextMenu",
        _ if (K::F1..=K::F35).contains(&key) => return key.name().map(|s| s.to_string()),
        _ => return editing_name(key),
    };
    Some(name.into())
}

pub(super) fn editing_name(key: gdk::Key) -> Option<String> {
    use gdk::Key as K;
    let name = match key {
        K::Return | K::ISO_Enter | K::KP_Enter => "Enter",
        K::BackSpace => "Backspace",
        K::Delete | K::KP_Delete => "Delete",
        K::Tab | K::ISO_Left_Tab | K::KP_Tab => "Tab",
        K::Up | K::KP_Up => "ArrowUp",
        K::Down | K::KP_Down => "ArrowDown",
        K::Left | K::KP_Left => "ArrowLeft",
        K::Right | K::KP_Right => "ArrowRight",
        K::Home | K::KP_Home => "Home",
        K::End | K::KP_End => "End",
        K::Page_Up | K::KP_Page_Up => "PageUp",
        K::Page_Down | K::KP_Page_Down => "PageDown",
        _ => {
            return key
                .to_unicode()
                .filter(|c| !c.is_control())
                .map(|c| c.to_string())
        }
    };
    Some(name.into())
}

#[cfg(all(test, feature = "context-menus"))]
#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn a_tab_stop_and_its_editor_share_keys() {
    use layers::tests::{in_window, Hand};
    let source = include_str!("../../tests/desktop/keys.contract");
    let name = "keydown::a_tab_stop_and_its_editor_share_keys";
    in_window(name, contract::compile(source).unwrap(), async {
        let hand = Hand::opened("Before").await;
        hand.click("1", "Before").await;
        hand.focused("Before").await;
        hand.key("Tab").await;
        hand.focused("Mailbox").await;
        hand.key("j").await;
        hand.shows("Keys j").await;
        hand.key("Page_Down").await;
        hand.shows("Keys jP").await;
        hand.focused("Mailbox").await;
        hand.click("1", "seed").await;
        hand.focused("seed").await;
        hand.click("1", "Mailbox").await;
        hand.focused("Mailbox").await;
        hand.key("Tab").await;
        hand.focused("seed").await;
        hand.key("End").await;
        hand.key("ctrl+a").await;
        hand.key("j").await;
        hand.shows("Keys jPj").await;
        hand.key("x").await;
        hand.shows("Draft x").await;
        hand.shows("Keys jPj").await;
        hand.0.close();
    });
}

#[cfg(all(test, feature = "context-menus"))]
mod tests {
    use super::*;
    use layers::tests::{in_app, in_window, Hand};
    const PAGE: &str = r#"component App:
  state keys = ""
  action key(k: string):
    if k == "Enter":
      preventDefault()
    keys = keys + k
  action saved:
    keys = keys + "!"
  action open:
    showModal("card")
  action card(k: string):
    keys = keys + "dialog" + k
  view:
    column keydown=key:
      button "Open" press=open width=120 height=32
      button "More" popovertarget="menu" width=120 height=32
      button "Save" press=saved -exact-menu="file" aria-keyshortcuts="Control+S" width=120 height=32
      column id="menu" popover="auto" role="menu" position="absolute":
        button "Inside" press=saved role="menuitem" popovertarget="menu" popovertargetaction="hide"
      text `Log ${keys}`
      dialog id="card" keydown=card aria-label="Card" width=200:
        text `Card ${keys}`
"#;

    #[test]
    #[ignore = "requires an isolated X11 display with xdotool"]
    fn a_dialog_and_a_menu_take_keys_from_the_page() {
        let name = "keydown::tests::a_dialog_and_a_menu_take_keys_from_the_page";
        in_window(name, contract::compile(PAGE).unwrap(), async {
            let hand = Hand::opened("Open").await;
            gtk4::prelude::GtkWindowExt::set_focus(&hand.0, None::<&Widget>);
            hand.key("j").await;
            hand.shows("Log j").await;
            hand.click("1", "Open").await;
            hand.shows("Card j").await;
            hand.key("k").await;
            hand.shows("Card jdialogk").await;
            hand.key("Escape").await;
            hand.shows("Log jdialogkdialogEscape").await;
            hand.focused("Open").await;
            hand.key("ctrl+s").await;
            hand.shows("Log jdialogkdialogEscapeControls!").await;
            hand.click("1", "More").await;
            hand.focused("Inside").await;
            hand.key("Return").await;
            hand.shows("Log jdialogkdialogEscapeControls!!").await;
            hand.focused("More").await;
            hand.0.close();
        });
    }

    #[test]
    #[ignore = "requires an isolated X11 display with xdotool"]
    fn enter_releases_in_the_dialog_it_opens() {
        let name = "keydown::tests::enter_releases_in_the_dialog_it_opens";
        let page = PAGE.replace(r#"k == "Enter""#, r#"k == "j""#).replace(
            "        text `Card",
            "        button \"Done\" width=100 height=32\n        text `Card",
        );
        in_window(name, contract::compile(&page).unwrap(), async {
            let hand = Hand::opened("Open").await;
            let open = layers::tests::labelled(hand.0.upcast_ref(), "Open").unwrap();
            assert!(open.parent().unwrap().grab_focus());
            let releases = Rc::new(Cell::new(0));
            let seen = releases.clone();
            let capture = gtk4::EventControllerLegacy::new();
            capture.set_propagation_phase(gtk4::PropagationPhase::Capture);
            capture.connect_event(move |_, event| {
                if event.event_type() == gdk::EventType::KeyRelease
                    && event
                        .downcast_ref::<gdk::KeyEvent>()
                        .is_some_and(|key| key.keyval() == gdk::Key::Return)
                {
                    seen.set(seen.get() + 1);
                }
                Proceed
            });
            hand.0.child().unwrap().add_controller(capture);
            hand.run(&["keydown", "Return"]).await;
            hand.shows("Card Enter").await;
            hand.focused("Done").await;
            hand.run(&["keyup", "Return"]).await;
            hand.key("k").await;
            hand.shows("Card Enterdialogk").await;
            assert_eq!(releases.get(), 1);
            hand.0.close();
        });
    }

    #[test]
    #[ignore = "requires an isolated X11 display with xdotool"]
    fn tab_visits_a_view_beside_a_reorder_handle() {
        let source = r#"component App:
  state rows = ["a", "b"]
  action move(key: string, before: string?):
    rows = [key]
  view:
    column:
      button "Before" width=120 height=32
      column tabindex=0:
        text "Mailbox"
      button "After" width=120 height=32
      list id="rows" virtualized=true reorderdrop=move height=100 estimated-item-height=44:
        for n in rows key=n:
          row height=44:
            box reorderFor="rows" width=44 height=44 touch-action="none" aria-label="Move"
            text n
"#;
        let name = "keydown::tests::tab_visits_a_view_beside_a_reorder_handle";
        in_app(
            name,
            contract::compile(source).unwrap(),
            async {
                let hand = Hand::opened("Before").await;
                hand.click("1", "Before").await;
                hand.focused("Before").await;
                hand.key("Tab").await;
                hand.focused("Mailbox").await;
                hand.key("Tab").await;
                hand.focused("After").await;
                hand.key("shift+Tab").await;
                hand.focused("Mailbox").await;
                hand.0.close();
            },
            |app, plan| start::show::<true, ()>(app, plan, LaunchUrl::default(), false, |_| Ok(())),
        );
    }
}

#[cfg(test)]
#[test]
fn names_follow_the_logical_key() {
    use gdk::Key as K;
    let cases = [
        (K::ISO_Enter, "Enter"),
        (K::KP_Tab, "Tab"),
        (K::Shift_L, "Shift"),
        (K::Control_R, "Control"),
        (K::Alt_L, "Alt"),
        (K::Super_R, "Meta"),
        (K::Meta_L, "Meta"),
        (K::Hyper_R, "Hyper"),
        (K::ISO_Level3_Shift, "AltGraph"),
        (K::Caps_Lock, "CapsLock"),
        (K::Num_Lock, "NumLock"),
        (K::Scroll_Lock, "ScrollLock"),
    ];
    let names = cases.map(|(key, _)| name(key).unwrap_or_default());
    assert_eq!(names, cases.map(|(_, expected)| expected));
}
