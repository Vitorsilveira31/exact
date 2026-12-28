use super::*;

/// Called on the engine owner after each scene read, as the next one is. The bits are those of `WindowRequests.kt`.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_power_WindowNative_capture(
    _env: JNIEnv,
    _class: JClass,
    handle: JLong,
) -> JInt {
    (handle as *mut Session).as_ref().map_or(0, |session| {
        let capture = session.engine.capture();
        JInt::from(capture.shown) | JInt::from(capture.mounted) << 1
    })
}

#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_power_WindowNative_brightness(
    _env: JNIEnv,
    _class: JClass,
    handle: JLong,
) -> JFloat {
    let level = (handle as *mut Session)
        .as_ref()
        .and_then(|session| session.engine.screen_brightness());
    level.map_or(-1., |level| level as JFloat)
}
