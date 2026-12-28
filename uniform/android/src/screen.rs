//! The window beneath the host's view, which shows whole frames: buffers as large as it, given to the
//! window system in turn (<https://developer.android.com/ndk/reference/group/native-activity>).
use exact_gpu_vulkan::LayerMemory;
use std::{
    collections::VecDeque,
    ffi::{CStr, c_char, c_int, c_void},
    ptr::NonNull,
    sync::{Arc, Condvar, Mutex, MutexGuard, PoisonError},
    time::Duration,
};

const NAME: &CStr = c"uniform page";
/// `ASURFACE_TRANSACTION_TRANSPARENCY_OPAQUE` and `ASURFACE_TRANSACTION_VISIBILITY_SHOW`.
const OPAQUE: i8 = 2;
const SHOWS: i8 = 1;
const POLLIN: i16 = 1;
/// The longest wait for the window system, which can stop to answer for a window that is gone.
const LONGEST: Duration = Duration::from_millis(100);

type Complete = unsafe extern "C" fn(context: *mut c_void, stats: *mut c_void);

#[link(name = "android")]
unsafe extern "C" {
    fn ANativeWindow_fromSurface(env: *mut c_void, surface: *mut c_void) -> *mut c_void;
    fn ANativeWindow_release(window: *mut c_void);
    fn ASurfaceControl_createFromWindow(window: *mut c_void, name: *const c_char) -> *mut c_void;
    fn ASurfaceControl_release(control: *mut c_void);
    fn ASurfaceTransaction_create() -> *mut c_void;
    fn ASurfaceTransaction_delete(change: *mut c_void);
    fn ASurfaceTransaction_apply(change: *mut c_void);
    fn ASurfaceTransaction_reparent(change: *mut c_void, control: *mut c_void, to: *mut c_void);
    fn ASurfaceTransaction_setVisibility(change: *mut c_void, control: *mut c_void, shows: i8);
    fn ASurfaceTransaction_setBufferTransparency(
        change: *mut c_void,
        control: *mut c_void,
        kind: i8,
    );
    fn ASurfaceTransaction_setBuffer(
        change: *mut c_void,
        control: *mut c_void,
        buffer: *mut c_void,
        fence: c_int,
    );
    fn ASurfaceTransaction_setDesiredPresentTime(change: *mut c_void, nanoseconds: i64);
    fn ASurfaceTransaction_setOnComplete(change: *mut c_void, context: *mut c_void, call: Complete);
    fn ASurfaceTransactionStats_getPreviousReleaseFenceFd(
        stats: *mut c_void,
        control: *mut c_void,
    ) -> c_int;
}

unsafe extern "C" {
    fn poll(files: *mut Poll, count: usize, wait: c_int) -> c_int;
    fn close(file: c_int) -> c_int;
}

#[repr(C)]
struct Poll {
    file: c_int,
    events: i16,
    happened: i16,
}

/// How many frames the window system has shown, and for each since the last wait the fence that says
/// when it no longer reads the one before, or a negative number where it does not read that.
#[derive(Default)]
struct Told {
    count: u64,
    fences: VecDeque<(u64, c_int)>,
}

/// Which frames the window system has shown. They count from 1 for each window.
#[derive(Clone, Default)]
pub struct Shown(Arc<(Mutex<Told>, Condvar)>);

pub struct Screen {
    window: NonNull<c_void>,
    /// The layer that shows the frames.
    layer: Option<NonNull<c_void>>,
    shown: Shown,
    given: u64,
}

// SAFETY: The window and the layer count their references across threads, and one thread has both.
unsafe impl Send for Screen {}

/// What a transaction gives to [`complete`]. The layer lives until all that name it are complete.
struct Given(Shown, *mut c_void);

/// The window system calls this once for each transaction, on a thread of its own.
unsafe extern "C" fn complete(context: *mut c_void, stats: *mut c_void) {
    // SAFETY: `show` made the context from a box, and `stats` has the layer of its transaction.
    let (Given(shown, _), fence) = unsafe {
        let given = *Box::from_raw(context.cast::<Given>());
        let fence = ASurfaceTransactionStats_getPreviousReleaseFenceFd(stats, given.1);
        (given, fence)
    };
    let mut told = shown.lock();
    told.count += 1;
    let count = told.count;
    told.fences.push_back((count, fence));
    shown.0.1.notify_all();
}

/// Changes what a layer shows.
fn change(layer: NonNull<c_void>, change: impl FnOnce(*mut c_void, *mut c_void)) {
    // SAFETY: The transaction lives until it is deleted, and the caller has the layer.
    unsafe {
        let transaction = ASurfaceTransaction_create();
        change(transaction, layer.as_ptr());
        ASurfaceTransaction_apply(transaction);
        ASurfaceTransaction_delete(transaction);
    }
}

/// Whether what a fence is for is done, after it was waited for as long as `wait`.
fn is_done(fence: c_int, wait: Duration) -> bool {
    let mut file = Poll {
        file: fence,
        events: POLLIN,
        happened: 0,
    };
    // SAFETY: It is one file, which is open until `shut`.
    fence < 0 || unsafe { poll(&mut file, 1, wait.as_millis() as c_int) } > 0
}

fn shut(fence: c_int) {
    if fence >= 0 {
        // SAFETY: The window system gave the file to this process, and nothing else has it.
        unsafe { close(fence) };
    }
}

impl Shown {
    fn lock(&self) -> MutexGuard<'_, Told> {
        self.0.0.lock().unwrap_or_else(PoisonError::into_inner)
    }

    /// Whether the window system no longer reads the frame of this number.
    pub fn is_past(&self, frame: u64) -> bool {
        let told = self.lock();
        let next = told.fences.iter().find(|(count, _)| *count == frame + 1);
        told.count > frame && next.is_none_or(|(_, fence)| is_done(*fence, Duration::ZERO))
    }

    /// Waits until the window system has shown so many frames, and no longer reads the one before the
    /// last of them.
    fn wait(&self, frames: u64) {
        let news = &self.0.1;
        let wait = news.wait_timeout_while(self.lock(), LONGEST, |told| told.count < frames);
        drop(wait.unwrap_or_else(PoisonError::into_inner));
        loop {
            let next = self
                .lock()
                .fences
                .pop_front_if(|(count, _)| *count <= frames);
            let Some((_, fence)) = next else { return };
            is_done(fence, LONGEST);
            shut(fence);
        }
    }
}

impl Screen {
    /// # Safety
    /// `env` is this thread's, and `surface` is a live `Surface`.
    pub unsafe fn open(env: *mut c_void, surface: *mut c_void) -> Option<Self> {
        let window = NonNull::new(unsafe { ANativeWindow_fromSurface(env, surface) })?;
        Some(Self {
            window,
            layer: None,
            shown: Shown::default(),
            given: 0,
        })
    }

    pub fn shown(&self) -> Shown {
        self.shown.clone()
    }

    /// Waits until the window system no longer reads the frame of this number.
    pub fn wait(&self, frame: u64) {
        // The next one takes its place.
        self.shown.wait(frame + 1);
    }

    /// Shows a frame that the GPU has done from the first refresh of the screen that is not before `due`, in
    /// nanoseconds of the system's monotonic clock.
    pub fn show(&mut self, memory: &LayerMemory, due: i64) {
        if self.layer.is_none() {
            // SAFETY: The window is live.
            let control =
                unsafe { ASurfaceControl_createFromWindow(self.window.as_ptr(), NAME.as_ptr()) };
            self.layer = NonNull::new(control);
        }
        let Some(layer) = self.layer else { return };
        self.given += 1;
        let context = Box::new(Given(self.shown(), layer.as_ptr()));
        // SAFETY: The buffer is live, the transaction holds it from here on, and `complete` takes the box.
        change(layer, |change, layer| unsafe {
            ASurfaceTransaction_setVisibility(change, layer, SHOWS);
            ASurfaceTransaction_setBufferTransparency(change, layer, OPAQUE);
            ASurfaceTransaction_setBuffer(change, layer, memory.as_ptr(), -1);
            ASurfaceTransaction_setDesiredPresentTime(change, due);
            ASurfaceTransaction_setOnComplete(change, Box::into_raw(context).cast(), complete);
        });
    }

    /// Shows nothing until the next frame.
    pub fn end(&mut self) {
        let Some(layer) = self.layer.take() else {
            return;
        };
        // SAFETY: Without a parent nothing shows it.
        change(layer, |change, layer| unsafe {
            ASurfaceTransaction_reparent(change, layer, std::ptr::null_mut());
        });
        // Its last transaction names it.
        self.shown.wait(self.given);
        // SAFETY: `createFromWindow` gave this reference.
        unsafe { ASurfaceControl_release(layer.as_ptr()) };
    }
}

impl Drop for Screen {
    fn drop(&mut self) {
        self.end();
        // SAFETY: `fromSurface` gave this reference.
        unsafe { ANativeWindow_release(self.window.as_ptr()) };
    }
}
