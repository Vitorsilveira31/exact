use super::*;

#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_LiveUpdateNative_take(
    env: JNIEnv,
    _class: JClass,
    handle: JLong,
) -> JString {
    let sends = (handle as *mut Session)
        .as_mut()
        .and_then(Session::take_activity_sends);
    sends.map_or(ptr::null_mut(), |rows| new_jstring(env, &rows))
}

#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_LiveUpdateNative_answer(
    env: JNIEnv,
    _class: JClass,
    handle: JLong,
    now_ms: JLong,
    ticket: JLong,
    done: JBoolean,
    text: JString,
) -> JBoolean {
    let Some(session) = (handle as *mut Session).as_mut() else {
        return 0;
    };
    let text = read_jstring(env, text);
    u8::from(session.answer_activity(ticket as u64, done != 0, &text, now_ms.max(0) as u64))
}

#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_LiveUpdateNative_running(
    env: JNIEnv,
    _class: JClass,
    handle: JLong,
    now_ms: JLong,
    json: JString,
) -> JBoolean {
    let Some(session) = (handle as *mut Session).as_mut() else {
        return 0;
    };
    let json = read_jstring(env, json);
    u8::from(session.set_activities(&json, now_ms.max(0) as u64))
}
