use super::*;

/// Called on the engine owner after taking a revision, including a revision with no visual delta.
/// Zero where no session is open, or before the display has been read.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_orientation_OrientationNative_observe(
    _env: JNIEnv,
    _class: JClass,
    handle: JLong,
    base: JInt,
    natural: JInt,
    observed: JInt,
) -> JInt {
    let Some(session) = (handle as *mut Session).as_mut() else {
        return 0;
    };
    // Android has no list of the directions that a display refuses.
    let platform = exact_plan::orientation::ALL;
    session
        .engine
        .observe_orientation(base as u8, platform, natural as u8, observed as u8)
        .map_or(0, |state| state.mask.into())
}
