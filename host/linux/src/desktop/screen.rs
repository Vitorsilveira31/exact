//! A window that fills its display (LLP 1231.000 D15). GTK hides the title bar, and the window
//! manager keeps the size and place that the window goes back to.
use super::*;

pub(super) struct Screen {
    window: Window,
    /// The app asked for this full screen, so Escape ends it. No window manager says that it
    /// refused, so this can also be the next full screen after a refusal.
    asked: Rc<Cell<bool>>,
}

impl Screen {
    /// Tell the app when the window fills its display and when it stops.
    pub fn follow(window: &Window, editors: Rc<native::Editors>, input: Sender<Action>) -> Self {
        let asked = Rc::new(Cell::new(false));
        let ours = asked.clone();
        let tell = move |window: &Window| {
            let full = window.is_fullscreen();
            // The next full screen can be the person's own.
            ours.set(ours.get() && full);
            let _ = input.send(Action::Screen(full));
        };
        // Some window managers open every window full screen.
        tell(window);
        window.connect_fullscreened_notify(tell);
        // The app hears neither the Escape that leaves nor its repeats.
        let held = Rc::new(Cell::new(false));
        let keys = gtk4::EventControllerKey::new();
        keys.set_propagation_phase(gtk4::PropagationPhase::Capture);
        let (filled, down) = (asked.clone(), held.clone());
        let weak = window.downgrade();
        keys.connect_key_pressed(move |_, key, _, _| {
            let Some(window) = weak.upgrade().filter(|_| key == gdk::Key::Escape) else {
                return glib::Propagation::Proceed;
            };
            if filled.get() && window.is_fullscreen() && !editors.composing(&window) {
                filled.set(false);
                down.set(true);
                window.unfullscreen();
            }
            down.get().into()
        });
        let up = held.clone();
        keys.connect_key_released(move |_, key, _, _| {
            if key == gdk::Key::Escape {
                up.set(false);
            }
        });
        window.add_controller(keys);
        // Another window gets the release of a key that is still down.
        window.connect_is_active_notify(move |_| held.set(false));
        Self {
            window: window.clone(),
            asked,
        }
    }

    /// Fill the display, or go back to the window.
    pub fn fill(&self, full: bool) {
        self.asked.set(full);
        self.window.set_fullscreened(full);
    }
}

#[cfg(all(test, any(feature = "origin", feature = "commands")))]
#[path = "screen_tests.rs"]
pub(super) mod tests;
