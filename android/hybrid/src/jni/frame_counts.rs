//! The counter of one window. Its frame listener owns a share of it, on a thread of its own.
use super::{JBoolean, JClass, JInt, JLong, JNIEnv};
use crate::Session;
use exact_core_plan::host_facts::FrameCounts;

/// A counter for [`Java_exact_android_FrameCountNative_close`] to free, or 0 when the app does not
/// read `exactFrames()`.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_FrameCountNative_open(
    _env: JNIEnv,
    _class: JClass,
    handle: JLong,
) -> JLong {
    let counts = (handle as *mut Session)
        .as_mut()
        .and_then(Session::frame_counts);
    counts.map_or(0, |counts| Box::into_raw(Box::new(counts)) as JLong)
}

#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_FrameCountNative_add(
    _env: JNIEnv,
    _class: JClass,
    counts: JLong,
    updates: JInt,
    late: JInt,
) {
    (*(counts as *const FrameCounts)).add(updates as u32, late as u32);
}

#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_FrameCountNative_close(
    _env: JNIEnv,
    _class: JClass,
    counts: JLong,
) {
    drop(Box::from_raw(counts as *mut FrameCounts));
}

#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_FrameCountNative_refresh(
    _env: JNIEnv,
    _class: JClass,
    handle: JLong,
    now_ms: JLong,
) -> JBoolean {
    let session = (handle as *mut Session).as_mut();
    u8::from(session.is_some_and(|session| session.refresh_frame_counts(now_ms.max(0) as u64)))
}
