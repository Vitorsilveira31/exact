//! The thread that owns an open surface. It sleeps until the window, the app or a wake of the
//! surface asks for something.
#[path = "library.rs"]
mod library;
pub use library::Point;
use library::{Again, Session, Text, Told};

use std::{
    collections::VecDeque,
    path::Path,
    sync::{Arc, Condvar, Mutex, MutexGuard, PoisonError},
    time::Duration,
};

pub enum Said {
    Message(Message),
    Record(String),
    Failed(String),
}

/// Both desktop hosts keep the previous record when the page refuses a replacement.
pub fn report_record(name: &str, verdict: exact_engine_api::Verdict, mut log: impl std::io::Write) {
    if verdict != exact_engine_api::Verdict::Accepted {
        let _ = writeln!(
            log,
            "exact: surface {name}: The record does not have the shape that exactSurface reads."
        );
    }
}

pub trait Output {
    fn name(&self) -> &str;
    fn say(&self, said: Said);
    fn picture(&self, width: u32, height: u32, rgba: &[u8]);
    fn describe(&self, text: String);
}
/// The most messages that wait in either direction, and the bytes of those from the app.
const MESSAGES: usize = 64;
const MESSAGE_BYTES: usize = 65_536;
/// Beyond this many inputs a busy surface misses moves, but no press, key or message.
const INPUTS: usize = 1024;

pub const HOVER: u8 = 4;

#[derive(Debug)]
pub enum Input {
    Args(Vec<u8>),
    Message(String),
    Key { code: &'static str, down: bool },
    Point(Point),
    Focus(bool),
    Show(bool),
}
impl Input {
    fn passing(&self) -> bool {
        matches!(self, Self::Point(p) if p.phase == 1 || p.phase == HOVER)
    }
}

/// The size in pixels, and the pixels of a point.
type Size = ([u32; 2], f32);

#[derive(Default)]
struct State {
    inputs: VecDeque<(u64, Input)>,
    messages: (usize, usize),
    size: Option<Size>,
    period: u64,
    asked: bool,
    closed: bool,
    /// The window has yet to paint the last picture.
    unpainted: bool,
    /// Messages that the app has yet to hear.
    said: usize,
}

/// What the window and the surface's thread pass each other.
pub struct Inbox {
    origin: std::time::Instant,
    state: Mutex<State>,
    changed: Condvar,
}

/// The place of a message among those that the app has yet to hear.
struct Place(Arc<Inbox>);
impl Drop for Place {
    fn drop(&mut self) {
        self.0.change(|state| {
            // More can wait in the surface when no place was left.
            state.asked |= state.said == MESSAGES;
            state.said -= 1;
        });
    }
}

struct Turn {
    inputs: VecDeque<(u64, Input)>,
    /// Set when the surface can draw.
    draw: Option<(Size, u64)>,
}

impl Default for Inbox {
    fn default() -> Self {
        Self {
            origin: std::time::Instant::now(),
            state: Mutex::default(),
            changed: Condvar::new(),
        }
    }
}

impl Inbox {
    fn now(&self) -> u64 {
        self.origin.elapsed().as_nanos() as u64
    }

    fn state(&self) -> MutexGuard<'_, State> {
        self.state.lock().unwrap_or_else(PoisonError::into_inner)
    }
    fn change<T>(&self, change: impl FnOnce(&mut State) -> T) -> T {
        let value = change(&mut self.state());
        self.changed.notify_one();
        value
    }
    pub fn message(self: &Arc<Self>, text: String) -> Message {
        self.state().said += 1;
        Message {
            text,
            _place: Place(self.clone()),
        }
    }

    pub fn wake(&self) {
        self.change(|state| state.asked = true);
    }
    pub fn close(&self) {
        self.change(|state| {
            state.closed = true;
            state.inputs.clear();
        });
    }
    pub fn closed(&self) -> bool {
        self.state().closed
    }
    pub fn push(&self, input: Input) {
        self.change(|state| {
            if state.closed {
                return;
            }
            if let Input::Message(text) = &input {
                let (count, bytes) = (state.messages.0 + 1, state.messages.1 + text.len());
                if count > MESSAGES || bytes > MESSAGE_BYTES {
                    eprintln!("exact: The surface is busy and misses a message of postMessage.");
                    return;
                }
                state.messages = (count, bytes);
            }
            if state.inputs.len() < INPUTS || !input.passing() {
                state.inputs.push_back((self.now(), input));
            }
        });
    }
    pub fn suspend(&self) {
        if self.state().size.is_some() {
            self.change(|state| state.size = None);
        }
    }
    pub fn resize(&self, size: Size) {
        if self.state().size != Some(size) {
            self.change(|state| (state.size, state.asked) = (Some(size), true));
        }
    }
    /// The window has painted the last picture, or will not.
    pub fn painted(&self, period: u64) {
        self.change(|state| (state.unpainted, state.period) = (false, period));
    }

    /// Sleeps until there is something to do, or until `due` when the surface can draw then.
    fn wait(&self, due: Option<u64>) -> Option<Turn> {
        let mut state = self.state();
        loop {
            if state.closed {
                return None;
            }
            let can = state.size.filter(|_| !state.unpainted);
            let left = due.map(|due| due.saturating_sub(self.now()));
            let draws = can.is_some() && (state.asked || left == Some(0));
            if draws || !state.inputs.is_empty() {
                let inputs = std::mem::take(&mut state.inputs);
                state.messages = (0, 0);
                // Whatever came in can ask for a draw.
                state.asked = can.is_none();
                let draw = can.map(|size| (size, state.period));
                return Some(Turn { inputs, draw });
            }
            state = match left.filter(|_| can.is_some()) {
                Some(left) => {
                    let wait = Duration::from_nanos(left);
                    let woken = self.changed.wait_timeout(state, wait);
                    woken.unwrap_or_else(PoisonError::into_inner).0
                }
                None => {
                    let woken = self.changed.wait(state);
                    woken.unwrap_or_else(PoisonError::into_inner)
                }
            };
        }
    }
}

pub struct Message {
    pub text: String,
    _place: Place,
}
#[cfg(all(test, feature = "origin"))]
impl Message {
    pub fn new(text: &str) -> Self {
        Arc::<Inbox>::default().message(text.into())
    }
}

/// Drives the app's surface until it fails or the window closes it.
///
/// # Safety
/// A successful `sha` must identify `file` as the app's library built for this interface.
pub unsafe fn run(
    file: &Path,
    sha: impl FnOnce() -> Result<(), String>,
    inbox: Arc<Inbox>,
    out: impl Output,
) {
    let ended = draw(file, sha, &inbox, &out);
    inbox.close();
    if let Err(why) = ended {
        out.say(Said::Failed(why));
    }
}

/// Draws until the window closes `inbox`, or answers why the surface ended before.
fn draw(
    file: &Path,
    sha: impl FnOnce() -> Result<(), String>,
    inbox: &Arc<Inbox>,
    out: &impl Output,
) -> Result<(), String> {
    let mut session = sha().and_then(|()| Session::open(file, out.name(), inbox.clone()))?;
    let mut due = Some(0);
    while let Some(turn) = inbox.wait(due) {
        for (at, input) in turn.inputs {
            match input {
                Input::Args(args) => session.pass(at, Text::Args, &args),
                Input::Message(text) => session.pass(at, Text::Message, text.as_bytes()),
                Input::Key { code, down } => {
                    let kind = if down { Text::KeyDown } else { Text::KeyUp };
                    session.pass(at, kind, code.as_bytes());
                }
                Input::Point(point) => session.point(at, point),
                Input::Focus(focused) => session.focus(at, focused),
                Input::Show(shown) => session.show(at, shown),
            }
        }
        if let Some((([w, h], scale), period)) = turn.draw {
            let began = inbox.now();
            let (picture, again) = session.frame([w, h], scale, began, period);
            due = match again {
                Again::Rest => None,
                Again::At(at) => Some(at),
                // After a picture, the paint of it is the next update.
                Again::Frame if picture.is_some() => Some(0),
                Again::Frame => Some(began + period),
            };
            if let Some(rgba) = picture {
                inbox.state().unpainted = true;
                out.picture(w, h, rgba);
            }
        }
        if let Some(record) = session.take(Told::Record) {
            out.say(Said::Record(record));
        }
        if let Some(text) = session.take(Told::Description) {
            out.describe(text);
        }
        while inbox.state().said < MESSAGES {
            let Some(text) = session.take(Told::Message) else {
                // The reason comes after every message.
                if let Some(why) = session.take(Told::Error) {
                    return Err(why);
                }
                break;
            };
            out.say(Said::Message(inbox.message(text)));
        }
    }
    Ok(())
}

impl Inbox {
    /// Take pending input when driving a canvas without a device.
    pub fn inputs(&self) -> Vec<Input> {
        let mut state = self.state();
        state.messages = (0, 0);
        state.inputs.drain(..).map(|(_, input)| input).collect()
    }
}
