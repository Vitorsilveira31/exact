//! Hints that hover or keyboard focus opens beside a button or link (LLP 1231.000 D27).
//! The worker stages the authored content. This display owns the delays and the popover.
use super::*;
use exact_core_engine::terminal_menus::Binding;

/// GTK shows its own tooltips after this many milliseconds.
const DELAY: u16 = 500;
/// GTK takes 200 ms to scroll a newly focused button into view.
const SETTLE: u16 = 300;
/// The space between a button and its hint, in pixels.
const GAP: i32 = 4;

#[derive(Default)]
struct State {
    pointer: Option<Target>,
    focus: Option<Target>,
    /// The last input was a key, so a focus change comes from the keyboard.
    keys: bool,
    /// Focus, not the pointer, asked for the current hint.
    by_focus: bool,
    /// GTK put the pointer over a button, but it has not moved there yet.
    rests: bool,
    timer: Option<glib::SourceId>,
    asked: Option<Target>,
    scrolls: Vec<(gtk4::Adjustment, glib::SignalHandlerId)>,
}

pub(super) struct Hints {
    root: gtk4::Overlay,
    tx: Sender<Action>,
    delays: [Option<u16>; 2],
    popover: gtk4::Popover,
    /// Gives the content the size that the engine measured.
    content: Fixed,
    state: RefCell<State>,
}

impl Drop for Hints {
    fn drop(&mut self) {
        self.dismiss();
        self.popover.unparent();
    }
}

impl Hints {
    pub fn attach(root: &gtk4::Overlay, tx: Sender<Action>, delays: [Option<u16>; 2]) -> Rc<Self> {
        let content = Fixed::new();
        let popover = gtk4::Popover::builder()
            .accessible_role(gtk4::AccessibleRole::Tooltip)
            .autohide(false)
            .can_focus(false)
            .can_target(false)
            .has_arrow(false)
            .child(&content)
            .build();
        popover.set_parent(root);
        let hints = Rc::new(Self {
            root: root.clone(),
            tx,
            delays,
            popover,
            content,
            state: RefCell::default(),
        });
        if let Some(window) = root.root().and_downcast::<Window>() {
            hints.observe(&window);
        }
        hints
    }

    /// Handle a key before the menus do. Returns whether it closed a visible hint for Escape.
    pub fn key(&self, key: gdk::Key) -> bool {
        use gdk::Key as K;
        self.state.borrow_mut().keys = true;
        let closes = matches!(
            key,
            K::Escape
                | K::Return
                | K::KP_Enter
                | K::ISO_Enter
                | K::space
                | K::KP_Space
                | K::Page_Up
                | K::Page_Down
                | K::Home
                | K::End
                | K::KP_Page_Up
                | K::KP_Page_Down
                | K::KP_Home
                | K::KP_End
        );
        // Escape during the delay still reaches a dialog or menu.
        closes && self.dismiss() && key == K::Escape
    }

    fn observe(self: &Rc<Self>, window: &Window) {
        let press = gtk4::GestureClick::new();
        press.set_button(0);
        press.set_propagation_phase(gtk4::PropagationPhase::Capture);
        let weak = Rc::downgrade(self);
        press.connect_pressed(move |_, _, _, _| {
            if let Some(hints) = weak.upgrade() {
                let mut state = hints.state.borrow_mut();
                state.keys = false;
                state.rests = false;
                drop(state);
                hints.dismiss();
            }
        });
        window.add_controller(press);
        let wheel = gtk4::EventControllerScroll::new(gtk4::EventControllerScrollFlags::BOTH_AXES);
        wheel.set_propagation_phase(gtk4::PropagationPhase::Capture);
        let weak = Rc::downgrade(self);
        wheel.connect_scroll(move |_, _, _| {
            if let Some(hints) = weak.upgrade() {
                hints.state.borrow_mut().rests = false;
                hints.dismiss();
            }
            glib::Propagation::Proceed
        });
        window.add_controller(wheel);
        let weak = Rc::downgrade(self);
        window.connect_is_active_notify(move |window| {
            if let Some(hints) = weak.upgrade().filter(|_| !window.is_active()) {
                // Returning to the window restores its focus without a key.
                hints.state.borrow_mut().keys = false;
                hints.dismiss();
            }
        });
    }

    /// Follow the pointer and the focus over one button.
    pub fn watch(self: &Rc<Self>, button: &Widget, target: Target) {
        let motion = gtk4::EventControllerMotion::new();
        let weak = Rc::downgrade(self);
        motion.connect_enter(move |motion, _, _| {
            let touch = motion
                .current_event_device()
                .is_some_and(|d| d.source() == gdk::InputSource::Touchscreen);
            if let Some(hints) = weak.upgrade().filter(|_| !touch) {
                let mut state = hints.state.borrow_mut();
                let hint = state.timer.is_some() || state.asked.is_some();
                // GTK can first tell of a pointer that rested here before the window opened after
                // the first key. The hint of the focus stays until the pointer moves.
                if state.by_focus && hint {
                    state.pointer = Some(target);
                    state.rests = true;
                    return;
                }
                drop(state);
                hints.enter(motion.widget(), target, false);
            }
        });
        let weak = Rc::downgrade(self);
        motion.connect_motion(move |motion, _, _| {
            // A motion that GTK makes up after a layout has no time.
            let moved = motion.current_event_time() != 0;
            if let Some(hints) = weak.upgrade().filter(|h| moved && h.state.borrow().rests) {
                hints.enter(motion.widget(), target, false);
            }
        });
        let weak = Rc::downgrade(self);
        motion.connect_leave(move |_| {
            if let Some(hints) = weak.upgrade() {
                hints.leave(target, false);
            }
        });
        button.add_controller(motion);
        let focus = gtk4::EventControllerFocus::new();
        let weak = Rc::downgrade(self);
        focus.connect_enter(move |focus| {
            if let Some(hints) = weak.upgrade().filter(|h| h.state.borrow().keys) {
                hints.enter(focus.widget(), target, true);
            }
        });
        let weak = Rc::downgrade(self);
        focus.connect_leave(move |_| {
            if let Some(hints) = weak.upgrade() {
                hints.leave(target, true);
            }
        });
        button.add_controller(focus);
    }

    fn enter(self: &Rc<Self>, button: Option<Widget>, target: Target, by_focus: bool) {
        let Some(button) = button else { return };
        self.dismiss();
        let ports: Vec<_> = std::iter::successors(button.parent(), WidgetExt::parent)
            .filter_map(|w| w.downcast::<gtk4::ScrolledWindow>().ok())
            .collect();
        let mut delay = self.delays[usize::from(by_focus)].unwrap_or(DELAY);
        if by_focus && ports.iter().any(|port| clipped(&button, port)) {
            delay = delay.max(SETTLE);
        }
        // The scroll that brings a focused button into view does not cancel its hint.
        if !by_focus {
            self.follow(&ports);
        }
        let weak = Rc::downgrade(self);
        let after = std::time::Duration::from_millis(delay.into());
        // After a stall the scroll is as late as this timer. Its frame goes first.
        let timer = glib::timeout_add_local_full(after, glib::Priority::DEFAULT_IDLE, move || {
            let Some(hints) = weak.upgrade() else {
                return glib::ControlFlow::Break;
            };
            if by_focus {
                hints.follow(&ports);
            }
            let mut state = hints.state.borrow_mut();
            state.timer = None;
            state.asked = Some(target);
            let _ = hints.tx.send(Action::Hint(Some(target)));
            glib::ControlFlow::Break
        });
        let mut state = self.state.borrow_mut();
        state.timer = Some(timer);
        state.by_focus = by_focus;
        state.rests &= by_focus;
        let source = if by_focus {
            &mut state.focus
        } else {
            &mut state.pointer
        };
        *source = Some(target);
    }

    /// Close the hint when a scroller around its button moves.
    fn follow(self: &Rc<Self>, ports: &[gtk4::ScrolledWindow]) {
        let along = ports
            .iter()
            .flat_map(|p| [p.vadjustment(), p.hadjustment()]);
        let scrolls = along.map(|adjustment| {
            let weak = Rc::downgrade(self);
            let id = adjustment.connect_value_changed(move |_| {
                if let Some(hints) = weak.upgrade() {
                    hints.dismiss();
                }
            });
            (adjustment, id)
        });
        self.state.borrow_mut().scrolls = scrolls.collect();
    }

    fn leave(&self, target: Target, by_focus: bool) {
        let mut state = self.state.borrow_mut();
        state.rests &= by_focus;
        let source = if by_focus {
            &mut state.focus
        } else {
            &mut state.pointer
        };
        if source.take_if(|t| *t == target).is_some() && state.by_focus == by_focus {
            drop(state);
            self.dismiss();
        }
    }

    /// Cancel the delay or close the hint until the pointer or the focus enters a button.
    /// Says whether a hint was visible.
    pub fn dismiss(&self) -> bool {
        let scrolls = std::mem::take(&mut self.state.borrow_mut().scrolls);
        for (adjustment, id) in scrolls {
            adjustment.disconnect(id);
        }
        let mut state = self.state.borrow_mut();
        if let Some(timer) = state.timer.take() {
            timer.remove();
        }
        let asked = state.asked.take();
        drop(state);
        if asked.is_some() {
            let _ = self.tx.send(Action::Hint(None));
        }
        let shown = self.popover.is_visible();
        self.popover.popdown();
        // A surface that closes before its first frame keeps its size for the next hint, and GTK
        // closes a popover whose surface is too small.
        WidgetExt::unrealize(&self.popover);
        shown
    }

    /// Mount the content that the worker staged for the next `present`.
    pub fn hold(&self, widget: &Widget) {
        self.content.put(widget, 0., 0.);
    }

    pub fn present(&self, hint: Option<&Binding>, opener: Option<(Target, &Widget)>) {
        let Some((hint, (target, opener))) = hint.zip(opener) else {
            // The request can still be on its way while an earlier frame arrives.
            if self.popover.is_visible() {
                self.dismiss();
            }
            return;
        };
        if self.state.borrow().asked != Some(target) {
            return;
        }
        let Some(rect) = opener.compute_bounds(&self.root) else {
            return;
        };
        use gtk4::PositionType::{Bottom, Left, Right, Top};
        self.popover.set_position(match hint.side() {
            1 => Top,
            3 => Left,
            4 => Right,
            _ => Bottom,
        });
        let [x, y, w, h] =
            [rect.x(), rect.y(), rect.width(), rect.height()].map(|v| v.round() as i32);
        let around = gdk::Rectangle::new(x - GAP, y - GAP, w + 2 * GAP, h + 2 * GAP);
        self.popover.set_pointing_to(Some(&around));
        self.popover.popup();
    }
}

/// Whether part of the button lies outside this scroller.
fn clipped(button: &Widget, port: &gtk4::ScrolledWindow) -> bool {
    button.compute_bounds(port).is_none_or(|b| {
        b.x() < 0.
            || b.y() < 0.
            || b.x() + b.width() > port.width() as f32
            || b.y() + b.height() > port.height() as f32
    })
}
