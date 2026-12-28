//! The senders of a stream in the library of an app's Rust provider (LLP 1172.008.003 D3). The
//! build compiles this file into the provider's own crate if `module.contract` declares a stream.
use super::{
    interface::{Hook, Stream, Text},
    json,
    module::{Context, Json},
    stream,
};
use std::{
    ffi::c_void,
    panic::{catch_unwind, AssertUnwindSafe},
    sync::Arc,
};

struct Output(Stream);

// SAFETY: any thread can use the program's end of a stream.
unsafe impl Send for Output {}
unsafe impl Sync for Output {}

/// # Safety
/// `stream` is that of the call that runs, and no one else opens it.
pub unsafe fn open(mut context: Context<'_>, stream: *const Stream) -> Context<'_> {
    let stream = unsafe { stream.as_ref() };
    context.output = stream.map(|stream| Arc::new(Output(*stream)) as _);
    context
}

// SAFETY, for each call below: the program's end stays until `release`.
impl stream::Output for Output {
    fn send(&self, value: Json) -> bool {
        let text = json::write(&value).unwrap_or_default();
        unsafe { (self.0.send)(self.0.owner, Text::new(&text)) }
    }

    fn closed(&self) -> bool {
        unsafe { (self.0.closed)(self.0.owner) }
    }

    fn on_close(&self, hook: stream::Hook) {
        let data = Box::into_raw(Box::new(hook)).cast();
        unsafe { (self.0.on_close)(self.0.owner, Hook { data, call }) }
    }
}

impl Drop for Output {
    fn drop(&mut self) {
        unsafe { (self.0.release)(self.0.owner) }
    }
}

/// # Safety
/// `data` is that of `on_close`, and this is its one call.
unsafe extern "C" fn call(data: *mut c_void, closed: bool) {
    let hook = unsafe { Box::from_raw(data.cast::<stream::Hook>()) };
    let _ = catch_unwind(AssertUnwindSafe(move || {
        if closed {
            hook()
        }
    }));
}
