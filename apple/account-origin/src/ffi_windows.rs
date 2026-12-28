//! The C entries of an app with several windows (LLP 1172.009.001 §3, §4). A window's id is its
//! view's session, and never names a second window.
use super::*;
use std::time::Duration;

/// Open `window` at the location of `len` bytes at `url`.
///
/// # Safety
/// The origin is live and exclusive, and `url` holds `len` bytes.
#[no_mangle]
pub unsafe extern "C" fn exact_account_origin_open_window(
    raw: *mut c_void,
    window: u64,
    url: *const u8,
    len: usize,
) {
    let url = String::from_utf8_lossy(bytes(url, len));
    product(raw).origin.open_window(window, &url);
}

/// `window` closed: its own requests and its own sign-in end, and its edits are still saved.
///
/// # Safety
/// The origin is live and exclusive.
#[no_mangle]
pub unsafe extern "C" fn exact_account_origin_close_window(raw: *mut c_void, window: u64) {
    product(raw).origin.close_window(window);
}

/// The engine that `window` shows now, counted from 1 for the whole app; 0 while it shows none.
///
/// # Safety
/// The origin is live.
#[no_mangle]
pub unsafe extern "C" fn exact_account_origin_window_mount(raw: *mut c_void, window: u64) -> u64 {
    product(raw).origin.mount_in(window)
}

/// A session view's handle for the mount that `window` shows now.
///
/// # Safety
/// The origin is live and outlives the view.
#[no_mangle]
pub unsafe extern "C" fn exact_account_origin_window_view(
    raw: *mut c_void,
    window: u64,
) -> *mut c_void {
    AccountOrigin::view_in(origin(raw), window)
}

/// Whether the login changed. The host then takes every window's view out in this turn and
/// calls [`exact_account_origin_views_gone`]. Nothing is answered or handed out before.
///
/// # Safety
/// The origin is live.
#[no_mangle]
pub unsafe extern "C" fn exact_account_origin_leaving(raw: *mut c_void) -> bool {
    product(raw).origin.leaving()
}

/// No window has a view of the login that ended any more.
///
/// # Safety
/// The origin is live and exclusive.
#[no_mangle]
pub unsafe extern "C" fn exact_account_origin_views_gone(raw: *mut c_void) {
    product(raw).origin.views_gone();
}

/// The window that asked for the sign-in now open; 0 without one.
///
/// # Safety
/// The origin is live.
#[no_mangle]
pub unsafe extern "C" fn exact_account_origin_signing_in(raw: *mut c_void) -> u64 {
    product(raw).origin.signing_in()
}

/// The app quits: close every window and wait, for `milliseconds` at most, until the admitted
/// edits are saved.
///
/// # Safety
/// The origin is live and exclusive.
#[no_mangle]
pub unsafe extern "C" fn exact_account_origin_finish(raw: *mut c_void, milliseconds: u64) {
    let within = Duration::from_millis(milliseconds);
    product(raw).origin.finish(within);
}
