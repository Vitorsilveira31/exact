//! The sender's half for a body that is an open app file. The host reads the file while it
//! sends, so no byte of it crosses into Rust.
use exact_js_ibex::upload::{FilePart, Progress};
use std::ffi::c_void;
use std::fs::File;
use std::os::fd::{FromRawFd, IntoRawFd};
use std::sync::{mpsc::SyncSender, Arc};

/// An owned descriptor of the file an `app:/` path names, or a negated errno.
pub(crate) type Open = unsafe extern "C" fn(*const u8, usize) -> i32;
/// Like [`super::Start`], for `len` bytes from `start` of a descriptor it owns. Event 5 carries
/// in its length the bytes of the part sent so far.
pub(crate) type Start = unsafe extern "C" fn(
    *const u8,
    usize,
    i32,
    u64,
    u64,
    *const c_void,
    super::Event,
) -> *mut c_void;

#[derive(Clone, Copy)]
pub(crate) struct Upload {
    pub open: Open,
    pub start: Start,
}

struct Hop {
    out: *const c_void,
    progress: Arc<Progress>,
}

impl Upload {
    pub fn open(self, path: &str) -> std::io::Result<File> {
        match unsafe { (self.open)(path.as_ptr(), path.len()) } {
            fd @ 0.. => Ok(unsafe { File::from_raw_fd(fd) }),
            code => Err(std::io::Error::from_raw_os_error(-code)),
        }
    }

    pub fn start(
        self,
        head: &str,
        file: File,
        part: &FilePart,
        events: SyncSender<super::Message>,
    ) -> *mut c_void {
        let hop = Box::into_raw(Box::new(Hop {
            out: Box::into_raw(Box::new(events)).cast(),
            progress: part.progress.clone(),
        }));
        unsafe {
            (self.start)(
                head.as_ptr(),
                head.len(),
                file.into_raw_fd(),
                part.start,
                part.len,
                hop.cast(),
                event,
            )
        }
    }
}

unsafe extern "C" fn event(
    out: *const c_void,
    kind: u8,
    status: u16,
    data: *const u8,
    len: usize,
) -> bool {
    let hop = out.cast::<Hop>();
    if kind == 5 {
        (*hop).progress.record(len as u64);
        return true;
    }
    let sent = super::event((*hop).out, kind, status, data, len);
    if matches!(kind, 2 | 3) {
        drop(Box::from_raw(hop.cast_mut()));
    }
    sent
}

#[cfg(all(test, target_os = "macos"))]
#[path = "upload_tests.rs"]
pub(super) mod tests;
