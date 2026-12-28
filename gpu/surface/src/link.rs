use crate::steps::Steps;
use crate::{Input, Refusal, Rows};
use std::collections::VecDeque;
use std::sync::{Arc, Mutex, MutexGuard, PoisonError};

/// The most messages that wait for the app at once.
pub const MAX_MESSAGES: usize = 64;
/// The most bytes that they hold together.
pub const MAX_MESSAGE_BYTES: usize = 65_536;

/// The app has not taken the messages before this one, and there is no room for it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Full;
impl std::fmt::Display for Full {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(
            f,
            "At most {MAX_MESSAGES} messages and {MAX_MESSAGE_BYTES} bytes wait for the app. Send this one later."
        )
    }
}
impl std::error::Error for Full {}
impl From<Full> for Refusal {
    fn from(full: Full) -> Self {
        full.to_string().into()
    }
}

/// What a mount's host and its frame thread pass each other. Neither waits for the other.
#[doc(hidden)]
#[derive(Clone)]
pub struct Link {
    passed: Arc<Mutex<Passed>>,
    /// Tells the host that a message waits.
    tell: Arc<dyn Fn() + Send + Sync>,
}
#[derive(Default)]
struct Passed {
    /// The newest arguments, as [`Args::read`](crate::Args::read) takes them.
    args: Option<Vec<u8>>,
    /// Whether the frame thread has yet to take them.
    fresh: bool,
    messages: VecDeque<String>,
    bytes: usize,
    steps: Steps,
    #[cfg(feature = "edits")]
    edits: Vec<crate::Edit>,
    #[cfg(feature = "edits")]
    edit_bytes: usize,
    described: Option<Rows>,
    read: bool,
    /// Whether the last reader has stopped since the last frame.
    stopped: bool,
}
impl Link {
    pub fn new(tell: Arc<dyn Fn() + Send + Sync>) -> Self {
        let passed = Arc::default();
        Self { passed, tell }
    }
    fn passed(&self) -> MutexGuard<'_, Passed> {
        self.passed.lock().unwrap_or_else(PoisonError::into_inner)
    }
    /// Keeps the newest arguments, and answers whether they differ from the ones before.
    pub fn set_args(&self, args: &[u8]) -> bool {
        let mut passed = self.passed();
        let differ = passed.args.as_deref() != Some(args);
        if differ {
            passed.args = Some(args.into());
            passed.fresh = true;
        }
        differ
    }
    /// The arguments that came since the last call.
    pub fn take_args(&self) -> Option<Vec<u8>> {
        let mut passed = self.passed();
        std::mem::take(&mut passed.fresh).then(|| passed.args.clone())?
    }
    /// Adds a contact, hover, wheel or pinch step to those that wait. It takes no place in the
    /// mount's queue.
    pub fn step(&self, step: Input<'_>) {
        self.passed().steps.add(step);
    }
    pub fn take_steps(&self) -> Vec<Input<'static>> {
        self.passed().steps.take()
    }
    /// Edits wait in order. Reserve a slot for cancelling a draft when the editor leaves.
    #[cfg(feature = "edits")]
    pub fn edit(&self, edit: crate::Edit) -> bool {
        use crate::Edit;
        let mut passed = self.passed();
        let bytes = match &edit {
            Edit::Compose { text, .. } | Edit::Commit(text) => text.len(),
            Edit::Delete { .. } => 0,
        };
        let cancel = matches!(&edit, Edit::Commit(text) if text.is_empty());
        if passed.edits.len() >= MAX_MESSAGES - usize::from(!cancel)
            || bytes > MAX_MESSAGE_BYTES - passed.edit_bytes
        {
            return false;
        }
        passed.edit_bytes += bytes;
        passed.edits.push(edit);
        true
    }

    #[cfg(feature = "edits")]
    pub fn take_edits(&self) -> Vec<crate::Edit> {
        let mut passed = self.passed();
        passed.edit_bytes = 0;
        std::mem::take(&mut passed.edits)
    }

    pub(crate) fn describe(&self, rows: Rows) {
        let rows = rows.cut();
        let mut passed = self.passed();
        // A service can stop while a frame is drawing.
        if rows.height > 0.0 && !passed.read {
            return;
        }
        passed.described = Some(rows);
        drop(passed);
        (self.tell)();
    }
    /// The text that the surface described last, if it is a new one.
    pub fn take_description(&self) -> Option<String> {
        self.take_rows().map(|rows| rows.text)
    }
    /// The same text with its line and selection information.
    pub fn take_rows(&self) -> Option<Rows> {
        self.passed().described.take()
    }
    /// A change in whether a service reads the canvas asks the host for a draw.
    pub fn read(&self, read: bool) -> bool {
        let mut passed = self.passed();
        if !read
            && passed
                .described
                .as_ref()
                .is_some_and(|rows| rows.height > 0.0)
        {
            passed.described = None;
        }
        passed.stopped |= !read;
        std::mem::replace(&mut passed.read, read) != read
    }
    /// What the next frame says after one that said `seen`. A reader that stopped and started
    /// between two frames is new, so one frame says that nobody reads.
    pub(crate) fn is_read(&self, seen: bool) -> bool {
        let passed = self.passed();
        passed.read && !(seen && passed.stopped)
    }
    /// The same, for the frame that is drawn now.
    pub(crate) fn take_read(&self, seen: bool) -> bool {
        let mut passed = self.passed();
        let stopped = std::mem::take(&mut passed.stopped);
        passed.read && !(seen && stopped)
    }
    pub(crate) fn send(&self, text: String) -> Result<(), Full> {
        let mut passed = self.passed();
        let bytes = passed.bytes + text.len();
        if passed.messages.len() == MAX_MESSAGES || bytes > MAX_MESSAGE_BYTES {
            return Err(Full);
        }
        passed.bytes = bytes;
        passed.messages.push_back(text);
        drop(passed);
        (self.tell)();
        Ok(())
    }
    pub fn has_message(&self) -> bool {
        !self.passed().messages.is_empty()
    }
    /// The oldest message that waits.
    pub fn take_message(&self) -> Option<String> {
        let mut passed = self.passed();
        let text = passed.messages.pop_front()?;
        passed.bytes -= text.len();
        Some(text)
    }
}
