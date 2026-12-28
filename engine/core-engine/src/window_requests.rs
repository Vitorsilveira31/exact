//! What displayed elements ask of the window itself (LLP 1172.008.001 D4, D5). The wake result's
//! holders decide it, so the same rules say when an element is displayed.
use crate::wake::{Requests, WakeChange};
use alloc::boxed::Box;
use exact_core_plan::vocab::PropId;

const BRIGHTNESS: u16 = PropId::Screenbrightness as u16;

#[derive(Default)]
pub(crate) struct Window {
    capture: Requests<{ PropId::Screencapture as u16 }>,
    brightness: Requests<BRIGHTNESS>,
    /// The brightest level that a displayed element asks for.
    level: Option<f64>,
}

/// The changes of one revision, read before the revision takes them.
pub(crate) struct WindowChange {
    capture: WakeChange,
    brightness: WakeChange,
}

impl Window {
    /// Nothing where no element of `plan` asks.
    pub fn of(plan: &exact_plan::Plan) -> Option<Box<Self>> {
        exact_core_plan::window_requests_required(plan).then(|| {
            Box::new(Self {
                capture: Requests::of(plan),
                brightness: Requests::of(plan),
                level: None,
            })
        })
    }
}

/// `screencapture="none"` in the last revision.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Capture {
    /// An element that asks is displayed.
    pub shown: bool,
    /// An element that asks is mounted. A page under another one is, and a back gesture shows it.
    pub mounted: bool,
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    crate::CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub(crate) fn open_window_requests(&mut self) {
        if let Some(window) = &mut self.window_requests {
            window.capture.open();
            window.brightness.open();
            window.level = None;
        }
    }

    pub(crate) fn close_window_requests(&mut self) {
        if let Some(window) = &mut self.window_requests {
            window.capture.close();
            window.brightness.close();
            window.level = None;
        }
    }

    pub fn capture(&self) -> Capture {
        let held = self.window_requests.as_ref().map(|w| &w.capture);
        held.map_or_else(Capture::default, |held| Capture {
            shown: held.state().held,
            mounted: held.mounted(),
        })
    }

    /// The brightness from 0 to 1 that the last revision asks of the window.
    pub fn screen_brightness(&self) -> Option<f64> {
        self.window_requests.as_ref()?.level
    }

    pub(crate) fn window_change(&self) -> Option<WindowChange> {
        let window = self.window_requests.as_ref()?;
        Some(WindowChange {
            capture: self.request_change(&window.capture),
            brightness: self.request_change(&window.brightness),
        })
    }

    pub(crate) fn refresh_window(&mut self, change: Option<WindowChange>) {
        let (Some(change), Some(mut window)) = (change, self.window_requests.take()) else {
            return;
        };
        self.revise_requests(&mut window.capture, change.capture);
        window.capture.commit();
        self.revise_requests(&mut window.brightness, change.brightness);
        window.level = self.brightest(&window.brightness);
        self.window_requests = Some(window);
    }

    /// The highest level wins, so the order in which elements mount decides nothing.
    fn brightest(&self, held: &Requests<BRIGHTNESS>) -> Option<f64> {
        use exact_core::scene_delta::columns::Value;
        let reader = self.session.as_ref()?.reader();
        let level = |id| match reader.get(id)?.properties.carried()?.get(BRIGHTNESS)? {
            Value::Float(bits) => Some(f64::from_bits(*bits)),
            _ => None,
        };
        held.displayed().filter_map(level).reduce(f64::max)
    }
}

#[cfg(all(test, exact_engine_development))]
#[path = "window_requests_tests.rs"]
mod tests;
