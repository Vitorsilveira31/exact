use super::{raw::read_byte_array, JBoolean, JByteArray, JClass, JLong, JNIEnv};
use crate::window::AndroidApp;
use crate::Session;

/// `refusal` is `<reason> <sequence>`, as `libexact_delivery.so` writes it.
///
/// # Safety
/// `app` is a handle that the delivery host created and never frees.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_RefusalNative_set(
    env: JNIEnv,
    _class: JClass,
    app: JLong,
    refusal: JByteArray,
) {
    let Some(refusal) = read_byte_array(env, refusal) else {
        return;
    };
    let refusal = String::from_utf8_lossy(&refusal);
    if let Some((reason, sequence)) = refusal.split_once(' ') {
        let app = &*(app as *const AndroidApp);
        *app.refused() = (reason.to_owned(), sequence.parse().unwrap_or(0));
    }
}

/// # Safety
/// `app` is as in `set`, and the owner thread of the live `session` makes the call.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_RefusalNative_show(
    _env: JNIEnv,
    _class: JClass,
    app: JLong,
    session: JLong,
    now_ms: JLong,
) -> JBoolean {
    let app = &*(app as *const AndroidApp);
    let session = &mut *(session as *mut Session);
    u8::from(session.show_refusal(app, now_ms.max(0) as u64))
}
