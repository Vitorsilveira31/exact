//! `pointerdown`, `pointermove`, `pointerup` and `pointercancel` of an element. The innermost
//! element that hears one of them keeps a press until its end (LLP 1231.000).
use super::*;
use exact_core_engine::PointerHandlers;
use exact_engine_api::{Contact, ContactEdge, PointerType};
use gtk4::{EventSequenceState::Denied, GestureDrag, ScrolledWindow};

/// How far the pointer moves before a press becomes a drag, in layout pixels.
const DRAG: f64 = 4.;
/// How far a finger moves in a scroller before the scroller takes it.
const PAN: f64 = 8.;
/// Names the controllers that make a widget the innermost one for a press.
const PRESSES: &str = "exact-presses";
/// Names the controllers that make a widget the innermost one for a move with no button down.
const MOVES: &str = "exact-moves";
/// The class of a button that is a field, and keeps its press as other fields do.
pub(super) const FIELD: &str = "exact-field";

/// The last place of the pointer of an element.
#[derive(Default)]
pub(super) struct Trail {
    last: Cell<Option<[f32; 2]>>,
    held: Cell<bool>,
}

impl Trail {
    /// The pointer came over the element. A held one was followed outside it too.
    fn enter(&self) {
        if !self.held.get() {
            self.last.set(None);
        }
    }

    /// Tell an element of the pointer, if it hears this edge.
    pub fn tell(
        &self,
        hears: PointerHandlers,
        target: Target,
        tx: &Sender<Action>,
        mut contact: Contact,
    ) {
        use ContactEdge::{Cancel, Down, Move, Over, Up};
        let to = contact.at.client;
        let from = self.last.replace(Some(to));
        let from = from.filter(|_| contact.edge != Down).unwrap_or(to);
        contact.moved = [to[0] - from[0], to[1] - from[1]];
        self.held.set(matches!(contact.edge, Down | Move));
        if !self.held.get() {
            contact.pressure = 0.;
        }
        let heard = match contact.edge {
            // The engine finds what a press is on, which its later events can keep.
            Down => hears.down || contact.aim.is_some(),
            Move | Over => hears.moves,
            Up => hears.up,
            Cancel => hears.cancel || hears.up,
        };
        if heard {
            let _ = tx.send(Action::Contact(target, Box::new(contact)));
        }
    }
}

/// The scrollers at and around an element with `touch-action="none"`, which take no finger during its press.
struct Still(Vec<ScrolledWindow>);

impl Still {
    fn around(widget: &Widget) -> Self {
        let around = std::iter::successors(Some(widget.clone()), WidgetExt::parent);
        let scrollers = around
            .filter_map(|w| w.downcast::<ScrolledWindow>().ok())
            .filter(ScrolledWindow::is_kinetic_scrolling)
            .inspect(|scroller| scroller.set_kinetic_scrolling(false))
            .collect();
        Self(scrollers)
    }
}

impl Drop for Still {
    fn drop(&mut self) {
        for scroller in &self.0 {
            scroller.set_kinetic_scrolling(true);
        }
    }
}

struct Hold {
    contact: Contact,
    /// The innermost widget under the press.
    hit: Widget,
    dragged: bool,
    claimed: bool,
    still: Option<Still>,
}

impl Hold {
    /// Take the pointer's new place. A finger keeps the target of its press, and a mouse targets
    /// what it is over, until the element captures the pointer.
    fn place(&mut self, contact: Contact) {
        let over = match contact.pointer {
            PointerType::Touch => self.contact.aim,
            _ => contact.aim,
        };
        let aim = self.contact.aim.and(over);
        self.contact = Contact { aim, ..contact };
    }
}

struct Listener {
    target: Target,
    hears: PointerHandlers,
    tx: Sender<Action>,
    held: RefCell<Option<Hold>>,
    trail: Rc<Trail>,
}

impl Listener {
    fn tell(&self, edge: ContactEdge, mut contact: Contact) {
        let moves = matches!(edge, ContactEdge::Move | ContactEdge::Over);
        if moves && self.trail.last.get() == Some(contact.at.client) {
            return;
        }
        contact.edge = edge;
        (self.trail).tell(self.hears, self.target, &self.tx, contact);
    }

    /// Start the press, if no element or control inside takes it.
    fn press(&self, widget: &Widget, event: &gdk::Event) -> bool {
        let second = event
            .downcast_ref::<gdk::TouchEvent>()
            .is_some_and(|touch| !touch.is_emulating_pointer());
        let hit = gesture::gesture_target(widget, event).filter(|hit| {
            !inside(widget, hit).any(|w| w.has_css_class(FIELD) || hears(&w, PRESSES))
        });
        let (false, Some(hit), Some(contact)) = (second, hit, forms::contact(widget, event)) else {
            return false;
        };
        // As in a browser, `touch-action` counts up to the first scroller around the finger.
        let still = self.hears.keeps_touch
            && contact.pointer == PointerType::Touch
            && !inside(widget, &hit).any(|w| w.is::<ScrolledWindow>());
        *self.held.borrow_mut() = Some(Hold {
            contact,
            hit,
            dragged: false,
            claimed: false,
            still: still.then(|| Still::around(widget)),
        });
        self.tell(ContactEdge::Down, contact);
        true
    }

    /// Follow the pointer by its way from the press. An element with `pointermove` takes a drag
    /// from the controls and the text under it.
    fn follow(&self, gesture: &GestureDrag, event: &gdk::Event, [dx, dy]: [f64; 2]) {
        let Some(widget) = gesture.widget() else {
            return;
        };
        let Some(contact) = forms::contact(&widget, event) else {
            return;
        };
        let mut held = self.held.borrow_mut();
        let Some(hold) = held.as_mut() else { return };
        hold.place(contact);
        let contact = hold.contact;
        hold.dragged |= dx.hypot(dy) > DRAG;
        // As on the web, an element that hears a whole drag captures its pointer, and is the target
        // from the next event on (https://www.w3.org/TR/pointerevents3/#pointer-capture).
        let hears = self.hears;
        if hold.dragged && hears.down && hears.moves && (hears.up || hears.cancel) {
            hold.contact.aim = None;
        }
        let finger = contact.pointer == PointerType::Touch && hold.still.is_none();
        if finger && scrolls_inside(&hold.hit, &widget, [dx, dy]) {
            drop(held);
            self.end(ContactEdge::Cancel);
            gesture.set_state(Denied);
            return;
        }
        let free = !finger || !scrolls_at(&hold.hit);
        let claims = self.hears.moves && hold.dragged && free && !hold.claimed;
        hold.claimed |= claims;
        let hit = hold.hit.clone();
        // A claim ends the gestures of other widgets, whose handlers can come back here.
        drop(held);
        if claims {
            gesture::claim(gesture, &hit);
        }
        self.tell(ContactEdge::Move, contact);
    }

    /// The pointer lifted. After a drag, the button under it hears no release.
    fn release(&self, gesture: &GestureDrag, event: &gdk::Event) {
        let place = gesture.widget().and_then(|w| forms::contact(&w, event));
        let taken = self.held.borrow_mut().as_mut().and_then(|hold| {
            if let Some(contact) = place {
                hold.place(contact);
            }
            let claims = self.hears.moves && hold.dragged && !hold.claimed;
            claims.then(|| hold.hit.clone())
        });
        if let Some(hit) = taken {
            gesture::claim(gesture, &hit);
        }
        self.end(ContactEdge::Up);
    }

    fn end(&self, edge: ContactEdge) {
        let held = self.held.take();
        if let Some(hold) = held {
            self.tell(edge, hold.contact);
        }
    }
}

/// The widgets from the one under the pointer up to an element, without the element.
fn inside<'a>(widget: &'a Widget, hit: &Widget) -> impl Iterator<Item = Widget> + 'a {
    let around = std::iter::successors(Some(hit.clone()), WidgetExt::parent);
    around.take_while(move |w| w != widget)
}

/// Whether a widget has the controller of this name, or a page of its own that hears the pointer.
fn hears(widget: &Widget, name: &str) -> bool {
    let controllers = widget.observe_controllers();
    let named = controllers.iter::<glib::Object>().flatten().any(|c| {
        let controller = c.downcast_ref::<gtk4::EventController>();
        controller.and_then(|c| c.name()).as_deref() == Some(name)
    });
    named || widget.type_().name().starts_with("WebKit")
}

fn room(scroller: &ScrolledWindow) -> [bool; 2] {
    let [across, down] = scroller.policy().into();
    [
        (across, scroller.hadjustment()),
        (down, scroller.vadjustment()),
    ]
    .map(|(policy, axis)| {
        policy != gtk4::PolicyType::Never && axis.upper() - axis.lower() > axis.page_size()
    })
}

/// Whether a scroller around the press can take its finger.
fn scrolls_at(hit: &Widget) -> bool {
    std::iter::successors(Some(hit.clone()), WidgetExt::parent)
        .filter_map(|w| w.downcast::<ScrolledWindow>().ok())
        .any(|scroller| room(&scroller) != [false; 2])
}

/// Whether a scroller between the press and the element scrolls along this way. GTK tells only
/// the widgets inside a scroller that it took the finger.
fn scrolls_inside(hit: &Widget, widget: &Widget, [dx, dy]: [f64; 2]) -> bool {
    let along = usize::from(dy.abs() > dx.abs());
    if dx.abs().max(dy.abs()) <= PAN {
        return false;
    }
    let outside = widget.parent();
    std::iter::successors(Some(hit.clone()), WidgetExt::parent)
        .take_while(|w| Some(w) != outside.as_ref())
        .filter_map(|w| w.downcast::<ScrolledWindow>().ok())
        .any(|scroller| room(&scroller)[along])
}

/// Tell `target` of the pointer over its widget. A slider tells its own presses, and shares the
/// trail of them.
pub(super) fn attach(
    widget: &Widget,
    target: Target,
    hears: PointerHandlers,
    slider: Option<Rc<Trail>>,
    tx: Sender<Action>,
) {
    let tells_presses = slider.is_some();
    let listener = Rc::new(Listener {
        target,
        hears,
        tx,
        held: RefCell::default(),
        trail: slider.unwrap_or_default(),
    });
    if hears.moves {
        hover(widget, listener.clone());
    }
    if tells_presses {
        return;
    }
    let gesture = GestureDrag::new();
    gesture.set_name(Some(PRESSES));
    gesture.set_propagation_phase(gtk4::PropagationPhase::Capture);
    let to = listener.clone();
    gesture.connect_drag_begin(move |gesture, _, _| {
        let (widget, event) = (gesture.widget(), gesture.current_event());
        if !widget
            .zip(event)
            .is_some_and(|(widget, event)| to.press(&widget, &event))
        {
            gesture.set_state(Denied);
        }
    });
    let to = listener.clone();
    gesture.connect_drag_update(move |gesture, dx, dy| {
        if let Some(event) = gesture.current_event() {
            to.follow(gesture, &event, [dx, dy]);
        }
    });
    // GTK tells a gesture nothing when its widget goes away during the press.
    let to = listener.clone();
    widget.connect_unmap(move |_| to.end(ContactEdge::Cancel));
    let to = listener.clone();
    gesture.connect_cancel(move |_, _| to.end(ContactEdge::Cancel));
    gesture.connect_drag_end(move |gesture, _, _| {
        use gdk::EventType::{ButtonRelease, TouchEnd};
        match gesture.current_event() {
            Some(event) if matches!(event.event_type(), ButtonRelease | TouchEnd) => {
                listener.release(gesture, &event);
            }
            _ => listener.end(ContactEdge::Cancel),
        }
    });
    widget.add_controller(gesture);
}

/// Follow a pointer with no button down. Only the innermost element tells of a move, which goes on
/// to the other controllers around it.
fn hover(widget: &Widget, listener: Rc<Listener>) {
    let enters = gtk4::EventControllerMotion::new();
    let to = listener.clone();
    enters.connect_enter(move |_, _, _| to.trail.enter());
    widget.add_controller(enters);
    let events = gtk4::EventControllerLegacy::new();
    events.set_name(Some(MOVES));
    events.connect_event(move |events, event| {
        use gdk::ModifierType as M;
        let buttons =
            M::BUTTON1_MASK | M::BUTTON2_MASK | M::BUTTON3_MASK | M::BUTTON4_MASK | M::BUTTON5_MASK;
        let over = event.event_type() == gdk::EventType::MotionNotify
            && !event.modifier_state().intersects(buttons);
        if let Some(widget) = events.widget().filter(|_| over) {
            let innermost = gesture::hit(&widget, event)
                .is_some_and(|hit| !inside(&widget, &hit).any(|w| hears(&w, MOVES)));
            if let Some(contact) = forms::contact(&widget, event).filter(|_| innermost) {
                listener.tell(ContactEdge::Over, contact);
            }
        }
        glib::Propagation::Proceed
    });
    widget.add_controller(events);
}

#[cfg(test)]
#[path = "contacts_tests.rs"]
mod tests;
