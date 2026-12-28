//! The mouse, the fingers, the wheel and the keys of a canvas that a surface draws.
use super::{
    thread::{Input, Point, HOVER},
    Live, View,
};
use gtk4::{gdk, glib, graphene, prelude::*, subclass::prelude::*};
use std::rc::Rc;

const DOWN: u8 = 0;
const MOVE: u8 = 1;
const UP: u8 = 2;
const CANCEL: u8 = 3;
const LEAVE: u8 = 5;
/// A wheel with steps has no phase.
const STEP: u8 = 255;

/// What stays down between two events.
#[derive(Default)]
pub(super) struct Held {
    /// A second button is not heard until the release of this one.
    button: Option<u32>,
    fingers: Vec<Option<gdk::EventSequence>>,
    keys: Vec<&'static str>,
    at: [f32; 2],
    hovers: bool,
    /// Whether the surface takes the scroll that goes on. None until its first step.
    scrolls: Option<bool>,
    pinched: f64,
}

fn flags(state: gdk::ModifierType) -> u8 {
    use gdk::ModifierType as M;
    let held = [
        (M::SHIFT_MASK, 1),
        (M::CONTROL_MASK, 2),
        (M::ALT_MASK, 4),
        (M::SUPER_MASK | M::META_MASK, 8),
    ];
    let down = held.iter().filter(|(mask, _)| state.intersects(*mask));
    down.map(|(_, bit)| bit).sum()
}

// The numbers of `MouseEvent.button`. GDK counts from 1 and keeps 4 to 7 for wheels.
fn number(button: u32) -> u8 {
    let number = if button > 7 { button - 5 } else { button - 1 };
    u8::try_from(number).unwrap_or(u8::MAX)
}

fn place(view: &View, event: &gdk::Event) -> Option<[f32; 2]> {
    let (x, y) = event.position()?;
    let native = view.native()?;
    let (left, top) = native.surface_transform();
    let at = graphene::Point::new((x - left) as f32, (y - top) as f32);
    let at = native.compute_point(view, &at)?;
    Some([at.x(), at.y()])
}

impl Live {
    /// Hands a point of the canvas to the surface, which counts from the first pixel of its picture.
    fn push(&self, mut point: Point) {
        if let Some(view) = self.view.upgrade() {
            let [x, y, ..] = view.imp().placed.get();
            point.at = [point.at[0] - x, point.at[1] - y];
        }
        self.inbox.push(Input::Point(point));
    }

    fn point(&self, phase: u8, contact: usize, button: u8, flags: u8, at: [f32; 2]) {
        self.push(Point {
            phase,
            contact: u8::try_from(contact).unwrap_or(u8::MAX),
            button,
            flags,
            at,
            ..Default::default()
        });
    }

    /// Cancels each contact.
    fn cancel(&self) {
        let (button, fingers, at) = {
            let mut held = self.held.borrow_mut();
            let fingers = std::mem::take(&mut held.fingers);
            (held.button.take(), fingers, held.at)
        };
        if let Some(button) = button {
            self.point(CANCEL, 0, number(button), 0, at);
        }
        for contact in (0..fingers.len()).filter(|&i| fingers[i].is_some()) {
            self.point(CANCEL, contact, 0, 0, at);
        }
    }

    fn release_keys(&self) {
        let keys = std::mem::take(&mut self.held.borrow_mut().keys);
        for code in keys {
            self.inbox.push(Input::Key { code, down: false });
        }
    }

    pub(super) fn let_go(&self) {
        self.cancel();
        self.release_keys();
    }

    fn mouse(&self, view: &View, event: &gdk::Event) -> glib::Propagation {
        use gdk::EventType::{ButtonPress, ButtonRelease, GrabBroken, MotionNotify};
        use glib::Propagation::{Proceed, Stop};
        let kind = event.event_type();
        if kind == GrabBroken {
            self.cancel();
            return Proceed;
        }
        let Some(at) = place(view, event) else {
            return Proceed;
        };
        let flags = flags(event.modifier_state());
        let button = event.downcast_ref::<gdk::ButtonEvent>().map(|e| e.button());
        let before = std::mem::replace(&mut self.held.borrow_mut().at, at);
        let held = self.held.borrow().button;
        match (kind, held) {
            (ButtonPress, None) => {
                let Some(button) = button.filter(|_| view.is_under(at)) else {
                    return Proceed;
                };
                view.grab_focus();
                self.held.borrow_mut().button = Some(button);
                self.point(DOWN, 0, number(button), flags, at);
                // A box around the canvas can open its menu.
                return if button == gdk::BUTTON_SECONDARY {
                    Proceed
                } else {
                    Stop
                };
            }
            (MotionNotify, Some(button)) => self.point(MOVE, 0, number(button), flags, at),
            (MotionNotify, None) if view.is_under(at) => {
                let hovered = std::mem::replace(&mut self.held.borrow_mut().hovers, true);
                // GTK repeats the last move after each new layout of the window.
                if !hovered || at != before {
                    self.point(HOVER, 0, 0, flags, at);
                }
            }
            (MotionNotify, None) => self.leave(),
            (ButtonRelease, Some(down)) if button == Some(down) => {
                self.held.borrow_mut().button = None;
                self.point(UP, 0, number(down), flags, at);
                if !view.contains(at[0].into(), at[1].into()) {
                    self.held.borrow_mut().hovers = true;
                    self.leave();
                }
            }
            _ => {}
        }
        Proceed
    }

    fn leave(&self) {
        let (at, over) = {
            let mut held = self.held.borrow_mut();
            let over = held.button.is_none() && std::mem::take(&mut held.hovers);
            (held.at, over)
        };
        if over {
            self.point(LEAVE, 0, 0, 0, at);
        }
    }

    fn finger(&self, view: &View, event: &gdk::Event) {
        use gdk::EventType::{TouchBegin, TouchEnd, TouchUpdate};
        let Some(at) = place(view, event) else {
            return;
        };
        let (kind, sequence) = (event.event_type(), Some(event.event_sequence()));
        let (contact, phase) = {
            let mut held = self.held.borrow_mut();
            held.at = at;
            let fingers = &mut held.fingers;
            if kind == TouchBegin {
                if !view.is_under(at) {
                    return;
                }
                let free = fingers.iter().position(Option::is_none);
                let contact = free.unwrap_or(fingers.len());
                if contact == fingers.len() {
                    fingers.push(None);
                }
                fingers[contact] = sequence;
                (contact, DOWN)
            } else {
                // A pinch has cancelled the fingers that made it.
                let Some(contact) = fingers.iter().position(|held| *held == sequence) else {
                    return;
                };
                if kind == TouchUpdate {
                    (contact, MOVE)
                } else {
                    fingers[contact] = None;
                    (contact, if kind == TouchEnd { UP } else { CANCEL })
                }
            }
        };
        if phase == DOWN {
            view.grab_focus();
        }
        self.point(phase, contact, 0, flags(event.modifier_state()), at);
    }

    /// Whether `touch-action` leaves a scroll in this direction to the page.
    fn leaves(&self, dx: f64, dy: f64) -> bool {
        self.pans.get() & if dx.abs() > dy.abs() { 1 } else { 2 } != 0
    }

    fn wheel(&self, phase: u8, precise: bool, delta: [f32; 2]) {
        let at = self.held.borrow().at;
        self.push(Point {
            kind: 1,
            phase,
            flags: u8::from(precise) << 4,
            at,
            delta,
            ..Default::default()
        });
    }

    fn scroll(&self, view: &View, unit: gdk::ScrollUnit, dx: f64, dy: f64) -> glib::Propagation {
        if unit == gdk::ScrollUnit::Wheel {
            if self.leaves(dx, dy) {
                return glib::Propagation::Proceed;
            }
            // GTK's own scrollers turn a step into this many points.
            let step = f64::from(view.height().max(1)).powf(2. / 3.);
            self.wheel(STEP, false, [(dx * step) as f32, (dy * step) as f32]);
            return glib::Propagation::Stop;
        }
        let delta = [dx as f32, dy as f32];
        let first = self.held.borrow().scrolls.is_none();
        let leaves = self.leaves(dx, dy);
        let takes = *(self.held.borrow_mut().scrolls).get_or_insert(!leaves);
        if !takes {
            return glib::Propagation::Proceed;
        }
        self.wheel(if first { DOWN } else { MOVE }, true, delta);
        glib::Propagation::Stop
    }

    fn pinch(&self, phase: u8, scale: f64, at: Option<(f64, f64)>) {
        let step = {
            let mut held = self.held.borrow_mut();
            if let Some((x, y)) = at {
                held.at = [x as f32, y as f32];
            }
            let step = if phase == DOWN {
                1.
            } else {
                scale / held.pinched
            };
            held.pinched = scale;
            step as f32
        };
        let at = self.held.borrow().at;
        self.push(Point {
            kind: 2,
            phase,
            at,
            delta: [step, 0.],
            ..Default::default()
        });
    }

    fn press_key(&self, keycode: u32, state: gdk::ModifierType) -> glib::Propagation {
        use gdk::ModifierType as M;
        // X11 and Wayland number a key 8 above Linux.
        let key = keycode.checked_sub(8);
        let Some((code, name)) = key.and_then(|key| crate::keymap::key(key, false)) else {
            return glib::Propagation::Proceed;
        };
        let mut held = self.held.borrow_mut();
        if !held.keys.contains(&code) {
            held.keys.push(code);
        }
        drop(held);
        self.inbox.push(Input::Key { code, down: true });
        // The app's shortcuts and the desktop's stay in reach, and Ctrl+Tab moves the focus on.
        let modifier = matches!(name, "Shift" | "Control" | "Alt" | "Meta");
        if modifier || state.intersects(M::CONTROL_MASK | M::ALT_MASK | M::SUPER_MASK) {
            return glib::Propagation::Proceed;
        }
        glib::Propagation::Stop
    }

    fn release_key(&self, keycode: u32) {
        let key = keycode.checked_sub(8);
        let Some((code, _)) = key.and_then(|key| crate::keymap::key(key, false)) else {
            return;
        };
        let mut held = self.held.borrow_mut();
        let Some(place) = held.keys.iter().position(|held| *held == code) else {
            return;
        };
        held.keys.remove(place);
        drop(held);
        self.inbox.push(Input::Key { code, down: false });
    }
}

impl View {
    /// Whether the canvas itself, and no element inside it, is at this place.
    fn is_under(&self, [x, y]: [f32; 2]) -> bool {
        let found = self.pick(x.into(), y.into(), gtk4::PickFlags::DEFAULT);
        found.is_some_and(|found| found == *self.upcast_ref::<gtk4::Widget>())
    }
}

pub(super) fn listen(view: &View, live: &Rc<Live>) {
    let events = gtk4::EventControllerLegacy::new();
    let (weak, to) = (view.downgrade(), live.clone());
    events.connect_event(move |_, event| {
        use gdk::EventType::*;
        let Some(view) = weak.upgrade() else {
            return glib::Propagation::Proceed;
        };
        match event.event_type() {
            ButtonPress | ButtonRelease | MotionNotify | GrabBroken => to.mouse(&view, event),
            TouchBegin | TouchUpdate | TouchEnd | TouchCancel => {
                to.finger(&view, event);
                glib::Propagation::Proceed
            }
            _ => glib::Propagation::Proceed,
        }
    });
    view.add_controller(events);

    let motion = gtk4::EventControllerMotion::new();
    let to = live.clone();
    motion.connect_leave(move |_| to.leave());
    view.add_controller(motion);

    let scroll = gtk4::EventControllerScroll::new(gtk4::EventControllerScrollFlags::BOTH_AXES);
    let (weak, to) = (view.downgrade(), live.clone());
    scroll.connect_scroll(move |scroll, dx, dy| match weak.upgrade() {
        Some(view) => {
            if let Some(at) = scroll.current_event().and_then(|e| place(&view, &e)) {
                to.held.borrow_mut().at = at;
            }
            to.scroll(&view, scroll.unit(), dx, dy)
        }
        None => glib::Propagation::Proceed,
    });
    let to = live.clone();
    scroll.connect_scroll_begin(move |_| to.held.borrow_mut().scrolls = None);
    let to = live.clone();
    scroll.connect_scroll_end(move |_| {
        let took = to.held.borrow_mut().scrolls.take();
        if took == Some(true) {
            to.wheel(UP, true, [0.; 2]);
        }
    });
    view.add_controller(scroll);

    // A finger that goes down here is the surface's, and no scroller around it takes it.
    let claim = gtk4::GestureClick::builder().touch_only(true).build();
    let to = live.clone();
    claim.connect_begin(move |claim, _| {
        if to.pans.get() == 0 {
            claim.set_state(gtk4::EventSequenceState::Claimed);
        }
    });
    let zoom = gtk4::GestureZoom::new();
    zoom.group_with(&claim);
    let to = live.clone();
    zoom.connect_begin(move |zoom, _| {
        to.cancel();
        to.pinch(DOWN, 1., zoom.bounding_box_center());
    });
    let to = live.clone();
    zoom.connect_scale_changed(move |zoom, scale| {
        to.pinch(MOVE, scale, zoom.bounding_box_center());
    });
    let to = live.clone();
    zoom.connect_end(move |_, _| {
        let scale = to.held.borrow().pinched;
        to.pinch(UP, scale, None);
    });
    view.add_controller(claim);
    view.add_controller(zoom);

    let keys = gtk4::EventControllerKey::new();
    let to = live.clone();
    keys.connect_key_pressed(move |_, _, code, state| to.press_key(code, state));
    let to = live.clone();
    keys.connect_key_released(move |_, _, code, _| to.release_key(code));
    let focus = gtk4::EventControllerFocus::new();
    let to = live.clone();
    focus.connect_leave(move |_| to.release_keys());
    view.add_controller(keys);
    view.add_controller(focus);
}
