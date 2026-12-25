//! The end of a call in the library of an app's Rust provider, on Linux and Windows
//! (LLP 1172.008.003 D3). The build compiles this file into the provider's own crate, whose lock
//! belongs to the app, so it uses only `std`.
use super::{
    interface::{Call, Interface, Text, VERSION},
    json,
    module::{Context, Module, Service},
};
use std::{
    ffi::c_void,
    panic::{catch_unwind, AssertUnwindSafe},
    path::Path,
};

pub const fn interface<P: Service + Default>(build: u64) -> Interface {
    Interface {
        version: VERSION,
        build,
        open: open::<P>,
        call: call::<P>,
        close: close::<P>,
    }
}

extern "C" fn open<P: Service + Default>() -> *mut c_void {
    Box::into_raw(Box::new(Module::<P>::default())).cast()
}

unsafe extern "C" fn call<P: Service + Default>(module: *mut c_void, call: *const Call) {
    // SAFETY: the program makes one call at a time, and its texts and flag outlive the call.
    unsafe {
        let (module, call) = (&mut *module.cast::<Module<P>>(), &*call);
        let context = Context::new(Path::new(call.folder.get()), &*call.cancelled);
        let fields = json::read(call.fields.get());
        let result = module.call(&context, call.operation.get(), fields);
        let result = result.and_then(|value| json::write(&value));
        let (answered, text) = match &result {
            Ok(text) => (true, text),
            Err(reason) => (false, reason),
        };
        (call.reply)(call.owner, answered, Text::new(text));
    }
}

unsafe extern "C" fn close<P>(module: *mut c_void) {
    let module = unsafe { Box::from_raw(module.cast::<Module<P>>()) };
    let _ = catch_unwind(AssertUnwindSafe(|| drop(module)));
}
