//! What a desktop program and the library of an app's Rust provider know of each other
//! (LLP 1172.008.003 D3). Both compile this file. Each side frees only what it allocated.
use std::{ffi::c_void, slice, str, sync::atomic::AtomicBool};

/// Changes with anything below. A program refuses a library that has another.
pub const VERSION: u32 = 1;

/// The library exports one function, `exact_module`, which gives this.
#[repr(C)]
pub struct Interface {
    /// The first field in every version, so a program can read it from any library.
    pub version: u32,
    /// Names the sources that the library and the program were built from.
    pub build: u64,
    pub open: extern "C" fn() -> *mut c_void,
    /// Runs one operation and calls `reply` once before it returns.
    pub call: unsafe extern "C" fn(module: *mut c_void, call: *const Call),
    pub close: unsafe extern "C" fn(module: *mut c_void),
}

#[repr(C)]
pub struct Call {
    pub operation: Text,
    pub fields: Text,
    /// Empty when the session keeps no files.
    pub folder: Text,
    pub cancelled: *const AtomicBool,
    pub owner: *mut c_void,
    /// Copies the answer, or the reason that there is none.
    pub reply: unsafe extern "C" fn(owner: *mut c_void, answered: bool, text: Text),
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Text {
    bytes: *const u8,
    length: usize,
}

impl Text {
    pub fn new(text: &str) -> Self {
        Self {
            bytes: text.as_ptr(),
            length: text.len(),
        }
    }

    /// # Safety
    /// The text that `new` got must live as long as `'a`.
    pub unsafe fn get<'a>(self) -> &'a str {
        unsafe { str::from_utf8_unchecked(slice::from_raw_parts(self.bytes, self.length)) }
    }
}
