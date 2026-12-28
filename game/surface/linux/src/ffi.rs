//! The C interface between a window and an app's library. One thread opens a session, makes
//! every call on it and closes it. The window declares the same functions in
//! `host/linux/src/desktop/surface/library.rs`.
//!
//! A failure or a panic ends the surface and not the app: later calls do nothing, and the
//! reason waits at [`exact_linux_surface_take_v1`].
use super::{Again, Canvas, Make, Mounted};
use exact_gpu_device::NoticeWake;
use exact_gpu_surface::{Input, Key, Link, Modifiers, Phase, Pinch, Pointer, Wheel};
use exact_gpu_vulkan::VulkanDevice;
use std::ffi::c_void;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::sync::Arc;

/// One surface of an app: its name in `app.json`, its type and its shaders.
pub struct Row {
    name: &'static str,
    make: Make,
    shaders: &'static [u8],
}
impl Row {
    /// # Safety
    /// `exact_gpu_bake::bake_surface` wrote `shaders` for `exact_gpu_bake::Spirv`, and nothing has
    /// changed them since. The driver trusts them.
    pub const unsafe fn new(name: &'static str, make: Make, shaders: &'static [u8]) -> Self {
        Self {
            name,
            make,
            shaders,
        }
    }
    pub(super) fn name(&self) -> &'static str {
        self.name
    }
    pub(super) fn make(&self, wake: NoticeWake, link: Link) -> Mounted {
        (self.make)(self.name, self.shaders, wake, link)
    }
    /// Registers the manifest that the row's own bundle ends with.
    pub(super) fn register(&self, gpu: &mut VulkanDevice, manifest: &[u8]) -> Result<(), String> {
        if !self.shaders.ends_with(manifest) {
            return Err("The shaders are not those of this surface. Build the app again.".into());
        }
        let shaders = exact_gpu_manifest::decode_vulkan_manifest(manifest)?;
        // SAFETY: `new` promises that they are baked and validated.
        unsafe { gpu.register_shaders(shaders) }
    }
}

/// How a surface reaches the window that shows it.
#[repr(C)]
pub struct Host {
    pub context: *mut c_void,
    /// Asks for a frame, from any thread.
    pub signal: extern "C" fn(*mut c_void),
    /// Gives the context back once no thread of the app can call `signal`.
    pub release: extern "C" fn(*mut c_void),
}
// SAFETY: The window takes `signal` from any thread, and `release` once from the last one.
unsafe impl Send for Host {}
// SAFETY: As above.
unsafe impl Sync for Host {}
impl Drop for Host {
    fn drop(&mut self) {
        (self.release)(self.context);
    }
}

pub struct Session {
    canvas: Option<Canvas>,
    /// Holds what the surface sent, also after its end.
    link: Option<Link>,
    /// Why the surface ended, until the window takes it.
    error: Option<String>,
    /// The text that the last take gave.
    taken: String,
}
impl Session {
    fn run<T>(&mut self, call: impl FnOnce(&mut Canvas) -> Result<T, String>) -> Option<T> {
        let canvas = self.canvas.as_mut()?;
        match guard(|| call(canvas)) {
            Ok(value) => Some(value),
            Err(why) => {
                self.error = Some(why);
                // The surface's own code runs when it drops.
                let canvas = self.canvas.take();
                let _ = guard(|| {
                    drop(canvas);
                    Ok(())
                });
                None
            }
        }
    }
}

fn guard<T>(call: impl FnOnce() -> Result<T, String>) -> Result<T, String> {
    catch_unwind(AssertUnwindSafe(call)).unwrap_or_else(|panic| {
        let text = panic.downcast_ref::<String>().map(String::as_str);
        let text = text.or_else(|| panic.downcast_ref::<&str>().copied());
        Err(format!(
            "The surface panicked: {}",
            text.unwrap_or("unknown")
        ))
    })
}

/// # Safety
/// `ptr` is readable for `len` bytes until the caller of this function returns.
unsafe fn bytes<'a>(ptr: *const u8, len: usize) -> &'a [u8] {
    if len == 0 {
        return &[];
    }
    // SAFETY: Passed on from the caller.
    unsafe { std::slice::from_raw_parts(ptr, len) }
}

fn utf8(bytes: &[u8]) -> Result<&str, String> {
    std::str::from_utf8(bytes).map_err(|e| e.to_string())
}

/// Opens the surface called `name`. The answer is never null.
///
/// # Safety
/// The name is readable during the call. `host` works from any thread until its release.
pub unsafe fn open(rows: &'static [Row], name: *const u8, len: usize, host: Host) -> *mut Session {
    // SAFETY: The caller keeps the name readable.
    let name = unsafe { bytes(name, len) };
    let signal = Arc::new(move || {
        let host = &host;
        (host.signal)(host.context)
    });
    let opened = guard(|| Canvas::open(rows, utf8(name)?, signal));
    let (canvas, error) = match opened {
        Ok(canvas) => (Some(canvas), None),
        Err(why) => (None, Some(why)),
    };
    Box::into_raw(Box::new(Session {
        link: canvas.as_ref().map(|canvas| canvas.link.clone()),
        canvas,
        error,
        taken: String::new(),
    }))
}

/// Passes the `canvas`'s arguments (0), a message (1), or the press (2) or release (3) of a key.
///
/// # Safety
/// The session is open and this is its thread. The bytes are readable during the call.
#[no_mangle]
pub unsafe extern "C" fn exact_linux_surface_pass_v1(
    session: *mut Session,
    at: u64,
    kind: u8,
    ptr: *const u8,
    len: usize,
) {
    // SAFETY: The caller's guarantees.
    let (session, bytes) = unsafe { (&mut *session, bytes(ptr, len)) };
    session.run(|canvas| match kind {
        0 => {
            canvas.args(bytes);
            Ok(())
        }
        1 => canvas.post(at, utf8(bytes)?),
        _ => {
            let (code, down) = (utf8(bytes)?, kind == 2);
            canvas.input(at, Input::Key(Key { code, down }))
        }
    });
}

/// Passes a pointer (0), a turn of the wheel (1) or a pinch (2) at `x` and `y` in points.
///
/// `phase` counts down, move, up, cancel, hover and leave from 0, and is 255 for a wheel with
/// steps. The bits of `flags` are shift, control, alt, meta and whether the wheel is precise.
/// `dx` and `dy` are the wheel's points, and `dx` is the pinch's scale.
///
/// # Safety
/// The session is open and this is its thread.
#[no_mangle]
pub unsafe extern "C" fn exact_linux_surface_point_v1(
    session: *mut Session,
    at: u64,
    kind: u8,
    phase: u8,
    contact: u8,
    button: u8,
    flags: u8,
    x: f32,
    y: f32,
    dx: f32,
    dy: f32,
) {
    // SAFETY: The caller's guarantees.
    let session = unsafe { &mut *session };
    let place = [x, y];
    let step = [
        Phase::Down,
        Phase::Move,
        Phase::Up,
        Phase::Cancel,
        Phase::Hover,
        Phase::Leave,
    ]
    .get(usize::from(phase))
    .copied();
    let flag = |bit: u8| flags >> bit & 1 == 1;
    let input = match (kind, step) {
        (0, Some(phase)) => Input::Pointer(Pointer {
            phase,
            at: place,
            contact,
            button,
            modifiers: Modifiers {
                shift: flag(0),
                control: flag(1),
                alt: flag(2),
                meta: flag(3),
            },
        }),
        (1, phase) => Input::Wheel(Wheel {
            at: place,
            delta: [dx, dy],
            precise: flag(4),
            phase,
            momentum: false,
        }),
        (2, Some(phase)) => Input::Pinch(Pinch {
            at: place,
            scale: dx,
            phase,
        }),
        _ => return,
    };
    session.run(|canvas| canvas.input(at, input));
}

/// Tells that the window lost (0) or got (1) the focus, or that the canvas hid (2) or shows (3).
///
/// # Safety
/// The session is open and this is its thread.
#[no_mangle]
pub unsafe extern "C" fn exact_linux_surface_state_v1(session: *mut Session, at: u64, state: u8) {
    // SAFETY: The caller's guarantees.
    let session = unsafe { &mut *session };
    session.run(|canvas| match state {
        0 | 1 => canvas.input(at, Input::Focus(state == 1)),
        _ => canvas.show(state == 3),
    });
}

/// Draws if anything asks for it, and answers when to call again: 0 when only a signal or a
/// call asks for more, 1 on the display's next update, or else a time on the clock of `at`.
/// `rgba` becomes the new picture's rows of RGBA8, or null when the last one stays. It is
/// readable until the next call on this session.
///
/// # Safety
/// The session is open and this is its thread. `rgba` is writable.
#[no_mangle]
pub unsafe extern "C" fn exact_linux_surface_frame_v1(
    session: *mut Session,
    width: u32,
    height: u32,
    scale: f32,
    at: u64,
    period: u64,
    rgba: *mut *const u8,
) -> u64 {
    // SAFETY: The caller's guarantees.
    let session = unsafe { &mut *session };
    let drawn = session.run(|canvas| {
        let (picture, again) = canvas.frame([width, height], scale, at, period)?;
        let picture = picture.map_or(std::ptr::null(), <[u8]>::as_ptr);
        Ok((picture, again))
    });
    let (picture, again) = drawn.unwrap_or((std::ptr::null(), Again::Rest));
    // SAFETY: The caller lends a writable place.
    unsafe { *rgba = picture };
    match again {
        Again::Rest => 0,
        Again::Frame => 1,
        Again::At(at) => at.max(2),
    }
}

/// Takes the oldest message (0), the newest record (1), the newest description (2) or the
/// reason why the surface ended (3). The text is readable until the next take.
///
/// # Safety
/// The session is open and this is its thread. `ptr` and `len` are writable.
#[no_mangle]
pub unsafe extern "C" fn exact_linux_surface_take_v1(
    session: *mut Session,
    kind: u8,
    ptr: *mut *const u8,
    len: *mut usize,
) -> bool {
    // SAFETY: The caller's guarantees.
    let session = unsafe { &mut *session };
    let link = session.link.as_ref();
    let told = match kind {
        0 => link.and_then(Link::take_message),
        1 => session.canvas.as_mut().and_then(Canvas::take_record),
        2 => link.and_then(Link::take_description),
        _ => session.error.take(),
    };
    let Some(text) = told else {
        return false;
    };
    // SAFETY: The caller lends two writable places.
    unsafe { give(session, text, ptr, len) };
    true
}

/// # Safety
/// `ptr` and `len` are writable.
unsafe fn give(session: &mut Session, text: String, ptr: *mut *const u8, len: *mut usize) {
    session.taken = text;
    // SAFETY: Passed on from the caller.
    unsafe {
        *ptr = session.taken.as_ptr();
        *len = session.taken.len();
    }
}

/// Ends the surface. A wake after this does nothing.
///
/// # Safety
/// The session is open, this is its thread, and no call follows.
#[no_mangle]
pub unsafe extern "C" fn exact_linux_surface_close_v1(session: *mut Session) {
    // SAFETY: `open` made it with `Box::into_raw`.
    let session = unsafe { Box::from_raw(session) };
    let _ = guard(|| {
        drop(session);
        Ok(())
    });
}
