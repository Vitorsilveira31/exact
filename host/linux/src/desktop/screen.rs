//! A window that fills its display (LLP 1231.000 D15). GTK hides the title bar, and the window
//! manager keeps the size and place that the window goes back to.
use super::*;

pub(super) struct Screen {
    window: Window,
    pub escape: Rc<Escape>,
}

#[derive(Default)]
pub(super) struct Escape {
    /// The app asked for this full screen, so Escape ends it. No window manager says that it
    /// refused, so this can also be the next full screen after a refusal.
    asked: Cell<bool>,
    held: Cell<bool>,
}

impl Escape {
    pub fn owns(&self, window: &Window) -> bool {
        self.held.get() || self.asked.get() && window.is_fullscreen()
    }
}

impl Screen {
    /// Tell the app when the window fills its display and when it stops.
    pub fn follow(window: &Window, editors: Rc<native::Editors>, input: Sender<Action>) -> Self {
        let escape = Rc::<Escape>::default();
        let ours = escape.clone();
        let tell = move |window: &Window| {
            let full = window.is_fullscreen();
            // The next full screen can be the person's own.
            ours.asked.set(ours.asked.get() && full);
            let _ = input.send(Action::Screen(full));
        };
        // Some window managers open every window full screen.
        tell(window);
        window.connect_fullscreened_notify(tell);
        // The app hears neither the Escape that leaves nor its repeats.
        let keys = gtk4::EventControllerKey::new();
        keys.set_propagation_phase(gtk4::PropagationPhase::Capture);
        let down = escape.clone();
        let weak = window.downgrade();
        keys.connect_key_pressed(move |_, key, _, _| {
            let Some(window) = weak.upgrade().filter(|_| key == gdk::Key::Escape) else {
                return glib::Propagation::Proceed;
            };
            if down.asked.get() && window.is_fullscreen() && !editors.composing(&window) {
                down.asked.set(false);
                down.held.set(true);
                window.unfullscreen();
            }
            down.held.get().into()
        });
        let up = escape.clone();
        keys.connect_key_released(move |_, key, _, _| {
            if key == gdk::Key::Escape {
                up.held.set(false);
            }
        });
        window.add_controller(keys);
        // Another window gets the release of a key that is still down.
        let active = escape.clone();
        window.connect_is_active_notify(move |_| active.held.set(false));
        Self {
            window: window.clone(),
            escape,
        }
    }

    /// Fill the display, or go back to the window.
    pub fn fill(&self, full: bool) {
        self.escape.asked.set(full);
        self.window.set_fullscreened(full);
    }
}

#[cfg(all(test, any(feature = "origin", feature = "commands")))]
#[path = "screen_tests.rs"]
pub(super) mod tests;
