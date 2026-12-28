use super::{JClass, JLong, JNIEnv};
use crate::Session;

#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_PictureNative_unavailable(
    _env: JNIEnv,
    _class: JClass,
    handle: JLong,
) {
    if handle != 0 {
        (*(handle as *mut Session)).picture_unavailable();
    }
}
