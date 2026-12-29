//! The module borrows the current worker on main. The worker consumes each retained
//! context once and returns it to Swift for invalidation on drop.
use super::Worker;
use exact_apple_keychain::{Protection, Unlock};
use std::ffi::c_void;

unsafe fn swap(
    raw: *const c_void,
    name: *const u8,
    len: usize,
    mut next: Option<Unlock>,
    retired: &mut *const c_void,
) -> Option<Protection> {
    let policy = if raw.is_null() || name.is_null() || len == 0 {
        None
    } else {
        let worker = &*raw.cast::<Worker>();
        std::str::from_utf8(std::slice::from_raw_parts(name, len))
            .ok()
            .and_then(|name| worker.unlocks.swap(name, &mut next))
    };
    *retired = next.map_or(std::ptr::null(), Unlock::into_context);
    policy
}

/// Revoke any previous unlock and return the item's retained access control.
///
/// # Safety
/// A non-null worker is borrowed on main. A non-null name points to len readable bytes.
/// Swift must invalidate and release any returned `retired` context outside the carrier lock.
#[no_mangle]
pub unsafe extern "C" fn exact_secret_begin(
    raw: *const c_void,
    name: *const u8,
    len: usize,
    retired: &mut *const c_void,
) -> *const c_void {
    swap(raw, name, len, None, retired)
        .and_then(|policy| policy.access_control().ok())
        .unwrap_or(std::ptr::null())
}

/// Install one evaluated context, or revoke it on expiry or module destruction.
///
/// # Safety
/// As for `exact_secret_begin`. A non-null context is a retained, evaluated LAContext
/// with interaction disabled. The callback invalidates it and releases that reference.
#[no_mangle]
pub unsafe extern "C" fn exact_secret_set(
    raw: *const c_void,
    name: *const u8,
    len: usize,
    context: *const c_void,
    end: unsafe extern "C" fn(*const c_void),
    retired: &mut *const c_void,
) -> bool {
    let unlock = (!context.is_null()).then(|| Unlock::new(context, move |ctx| end(ctx)));
    swap(raw, name, len, unlock, retired).is_some()
}
