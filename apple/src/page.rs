//! The state of a UIKit scene in `exactPage()` (LLP 1212.003 D3).
use crate::Session;

/// Answers 1 when the session has something to take, 0 when nothing it reads changed or it is
/// not open yet, and -1 with the session's error when it refuses.
///
/// # Safety
/// The caller exclusively owns this live session for the turn.
#[no_mangle]
pub unsafe extern "C" fn exact_session_window_visibility(
    raw: *mut core::ffi::c_void,
    focused: bool,
    hidden: bool,
) -> i32 {
    let session = &mut *raw.cast::<Session>();
    let result = session.engine().and_then(|loaded| {
        (loaded.engine.set_window_visibility(focused, hidden))
            .map(|changed| changed && loaded.engine.is_open())
            .map_err(|_| "window visibility refused".into())
    });
    let changed = result == Ok(true);
    let kept = session.record(result.map(drop)) && (!changed || session.run());
    if kept {
        changed.into()
    } else {
        -1
    }
}
