//! Android's NDK window and per-thread choreographer (LLP 1187.001 B4).
use super::platform::{self, Choreographer};
use crate::pacing::worker::{self, Worker};
use crate::{
    Capabilities, Format, Size, SurfaceId, SurfacePlatform, UpdateRequest, UpdateSink,
    UpdateSource, VulkanFrameExecutor, monotonic_ns,
};
use ash::{khr, vk};
use std::{
    ffi::{CStr, c_char, c_int, c_void},
    num::NonZeroU32,
    ptr::{self, NonNull},
    sync::{
        Arc, Mutex,
        atomic::{AtomicBool, Ordering},
        mpsc,
    },
    thread,
    time::{Duration, Instant},
};

#[link(name = "android")]
unsafe extern "C" {
    // Any thread can call these three with any argument: they return a number, or null on failure.
    pub(super) safe fn android_get_device_api_level() -> c_int;
    safe fn ALooper_prepare(opts: c_int) -> *mut c_void;
    safe fn AChoreographer_getInstance() -> *mut c_void;
    fn ALooper_pollOnce(
        timeout: c_int,
        fd: *mut c_int,
        events: *mut c_int,
        data: *mut *mut c_void,
    ) -> c_int;
    fn ALooper_wake(looper: *mut c_void);
    fn ANativeWindow_acquire(window: *mut c_void);
    fn ANativeWindow_release(window: *mut c_void);
}

#[link(name = "dl")]
unsafe extern "C" {
    fn dlopen(name: *const c_char, flags: c_int) -> *mut c_void;
    fn dlsym(handle: *mut c_void, name: *const c_char) -> *mut c_void;
    fn dlclose(handle: *mut c_void) -> c_int;
}

struct Library(NonNull<c_void>);

impl Library {
    fn open(name: &CStr) -> Result<Self, String> {
        // Bionic assigns different values to RTLD_NOW in its two ABIs.
        #[cfg(target_pointer_width = "32")]
        const RTLD_NOW: c_int = 0;
        #[cfg(target_pointer_width = "64")]
        const RTLD_NOW: c_int = 2;
        // SAFETY: The library name is terminated and the handle is kept until drop.
        NonNull::new(unsafe { dlopen(name.as_ptr(), RTLD_NOW) })
            .map(Self)
            .ok_or_else(|| {
                format!(
                    "{} did not open; fix: use the Android system library",
                    name.to_string_lossy()
                )
            })
    }

    fn symbol(&self, name: &CStr, api: u32) -> Result<NonNull<c_void>, String> {
        // SAFETY: The library is open and the symbol name is terminated.
        NonNull::new(unsafe { dlsym(self.0.as_ptr(), name.as_ptr()) }).ok_or_else(|| {
            format!(
                "Android does not export {}; fix: use Android API {api} or later",
                name.to_string_lossy()
            )
        })
    }
}

impl Drop for Library {
    fn drop(&mut self) {
        // SAFETY: This is the reference obtained by this Library's dlopen.
        unsafe { dlclose(self.0.as_ptr()) };
    }
}

/// One owned reference to the Android window, released after its Vulkan surface.
pub struct AndroidWindow(NonNull<c_void>);

// SAFETY: The wrapper transfers one owned NDK reference from the Activity to the frame
// thread (LLP 1187.001 B1). The wrapper is neither cloned nor shared across threads.
unsafe impl Send for AndroidWindow {}

const _: fn() = {
    fn assert_send<T: Send>() {}
    assert_send::<AndroidWindow>
};

impl AndroidWindow {
    /// Takes an existing owned NDK window reference.
    ///
    /// # Safety
    /// The pointer must be a live ANativeWindow with one reference transferred to this value.
    pub unsafe fn from_owned_raw(window: NonNull<c_void>) -> Self {
        Self(window)
    }

    pub(super) fn set_rate(&self, hz: NonZeroU32) -> Result<(), String> {
        let native_window = Library::open(c"libnativewindow.so")?;
        // SAFETY: The retained window is live, and the library is the system's.
        unsafe {
            platform::set_rate(self.0.as_ptr(), hz.get(), |name, api| {
                native_window.symbol(name, api)
            })
        }
    }
}

impl Drop for AndroidWindow {
    fn drop(&mut self) {
        // SAFETY: This releases the one reference transferred to the owner.
        unsafe { ANativeWindow_release(self.0.as_ptr()) };
    }
}

impl<M: crate::Mode> crate::GraphicsQueue<M> {
    /// Attaches an NDK window for presentation and pacing, retaining its own reference.
    /// Frames skip the window until its buffers have `size`.
    pub fn attach_android_surface(
        &mut self,
        id: SurfaceId,
        size: Size,
        format: Format,
        window: &AndroidWindow,
    ) -> Result<(), String> {
        self.attach_android(
            id,
            size,
            format,
            window,
            crate::present::Attachment::AndroidWindow,
        )
    }

    fn attach_android(
        &mut self,
        id: SurfaceId,
        size: Size,
        format: Format,
        window: &AndroidWindow,
        attachment: crate::present::Attachment,
    ) -> Result<(), String> {
        if self.cx.platform() != Some(SurfacePlatform::Android) {
            return Err(
                "VK_KHR_android_surface is disabled; fix: open for SurfacePlatform::Android".into(),
            );
        }
        // SAFETY: The borrowed window owns a live NDK reference. The acquired reference
        // keeps it alive until the fresh surface on this instance is destroyed.
        unsafe {
            ANativeWindow_acquire(window.0.as_ptr());
            let window = AndroidWindow(window.0);
            let create = |entry: &ash::Entry, instance: &ash::Instance, window: &AndroidWindow| {
                let wsi = khr::android_surface::Instance::new(entry, instance);
                let info = vk::AndroidSurfaceCreateInfoKHR::default().window(window.0.as_ptr());
                wsi.create_android_surface(&info, None)
            };
            self.attach_native_window(id, size, format, window, create, attachment)
        }
    }
}

struct Pending {
    api: Choreographer,
    sink: UpdateSink,
    request: Option<UpdateRequest>,
    _library: Library,
}

impl Pending {
    /// The request that this callback answers, unless its run has stopped.
    fn answered(&mut self) -> Option<UpdateRequest> {
        self.request
            .take()
            .filter(|request| self.sink.requested() == Some(*request))
    }
}

unsafe extern "C" fn vsync(data: *const c_void, context: *mut c_void) {
    // SAFETY: This callback runs inside pollOnce on the owning thread while Pending
    // is alive. The NDK's data is valid during this call and indices are checked.
    unsafe {
        let state = &mut *context.cast::<Pending>();
        let Some(request) = state.answered() else {
            return;
        };
        let Choreographer::Timeline(api) = &state.api else {
            return;
        };
        state.sink.timeline(
            request,
            monotonic_ns(),
            ((api.length)(data), (api.preferred)(data)),
            |index| (api.deadline)(data, index),
            |index| (api.target)(data, index),
        );
    }
}

unsafe extern "C" fn frame(started: i64, context: *mut c_void) {
    // SAFETY: As in `vsync`, this runs inside pollOnce while Pending is alive.
    let state = unsafe { &mut *context.cast::<Pending>() };
    if let Some(request) = state.answered() {
        state.sink.frame_time(request, monotonic_ns(), started);
    }
}

#[derive(Default)]
struct Control {
    // The address is published only while the owning thread's looper is alive.
    looper: Mutex<Option<usize>>,
    stop: AtomicBool,
}

impl Control {
    fn wake(&self) {
        if let Some(looper) = *self.looper.lock().unwrap() {
            // SAFETY: The worker cannot unpublish and drop the looper under this guard.
            unsafe { ALooper_wake(looper as *mut c_void) };
        }
    }
}

impl worker::Control for Arc<Control> {
    fn stop(&self) {
        self.stop.store(true, Ordering::Release);
        self.wake();
    }
}

fn run(control: Arc<Control>, sink: UpdateSink, ready: impl FnOnce(Result<(), String>) -> bool) {
    let open = || {
        let library = Library::open(c"libandroid.so")?;
        let api = Choreographer::load(|name, api| library.symbol(name, api))?;
        // Both belong to this dedicated thread. The frame thread only uses the looper for
        // the thread-safe wake.
        let looper = ALooper_prepare(0);
        if looper.is_null() {
            return Err("ALooper_prepare failed; fix: restart the Android pacing thread".into());
        }
        let choreographer = AChoreographer_getInstance();
        if choreographer.is_null() {
            return Err(
                "AChoreographer_getInstance failed; fix: restart the Android pacing thread".into(),
            );
        }
        Ok((library, api, looper, choreographer))
    };
    let (library, api, looper, choreographer) = match open() {
        Ok(opened) => opened,
        Err(reason) => {
            ready(Err(reason));
            return;
        }
    };
    *control.looper.lock().unwrap() = Some(looper as usize);
    let mut state = Pending {
        api,
        sink,
        request: None,
        _library: library,
    };
    if ready(Ok(())) {
        // The callback reaches the state through this pointer alone. Each borrow made
        // here from it ends before the looper can run the callback.
        let context: *mut Pending = &raw mut state;
        while !control.stop.load(Ordering::Acquire) {
            // SAFETY: Posting and polling happen on this looper's thread, and `state`
            // outlives the loop. A queued callback only runs inside pollOnce, while no
            // borrow derived from `context` is live. Both callbacks take `context`.
            unsafe {
                let mut should_post = false;
                {
                    let pending = &mut *context;
                    pending
                        .sink
                        .post_callback(&mut pending.request, || should_post = true);
                }
                if should_post {
                    match &(*context).api {
                        Choreographer::Timeline(api) => {
                            (api.post)(choreographer, vsync, context.cast());
                        }
                        Choreographer::Frame(post) => post(choreographer, frame, context.cast()),
                    }
                }
                let result =
                    ALooper_pollOnce(-1, ptr::null_mut(), ptr::null_mut(), ptr::null_mut());
                if !worker::poll_continues(result, &(*context).sink) {
                    break;
                }
            }
        }
    }
    *control.looper.lock().unwrap() = None;
}

/// The Android update source. It opens a looper only when updates are first enabled.
#[derive(Default)]
pub struct AndroidUpdateSource {
    worker: Option<Worker<Arc<Control>>>,
}

impl UpdateSource for AndroidUpdateSource {
    fn now(&self) -> u64 {
        monotonic_ns()
    }

    fn start(&mut self, sink: UpdateSink) -> Result<(), String> {
        if self.worker.is_some() {
            return Err(
                "Android pacing thread is already open; fix: close it before starting another"
                    .into(),
            );
        }
        let control = Arc::new(Control::default());
        let worker_control = control.clone();
        let (ready, opened) = mpsc::sync_channel(1);
        let frame = thread::current();
        let worker = thread::Builder::new()
            .name("Vulkan pacing".into())
            .spawn(move || {
                run(worker_control, sink, |result| {
                    let sent = ready.send(result).is_ok();
                    frame.unpark();
                    sent
                })
            })
            .map_err(|e| {
                format!("Android pacing thread did not start ({e}); fix: retry updates")
            })?;
        self.worker = Some(Worker::new(control, worker, opened));
        Ok(())
    }

    fn ready(&mut self) -> Result<bool, String> {
        self.worker
            .as_mut()
            .expect("starting pacing worker")
            .ready()
    }

    fn resume(&mut self) {
        if let Some(worker) = &self.worker {
            worker.control.wake();
        }
    }

    fn stop(&mut self) {
        if let Some(worker) = &mut self.worker {
            worker.stop();
        }
    }

    fn end(&mut self, until: Instant) -> Result<bool, String> {
        Worker::close(&mut self.worker, until)
    }

    fn park(&mut self, duration: Option<Duration>) {
        match duration {
            Some(duration) => thread::park_timeout(duration),
            None => thread::park(),
        }
    }
}

impl VulkanFrameExecutor<AndroidUpdateSource> {
    pub fn android(requested: Capabilities, validation: bool) -> Self {
        Self::with_source(
            AndroidUpdateSource::default(),
            requested,
            validation,
            Some(SurfacePlatform::Android),
        )
    }
}

#[cfg(test)]
mod window_tests;
