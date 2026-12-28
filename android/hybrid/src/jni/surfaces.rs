use super::*;

session_jni!(Java_exact_android_SurfaceNative_takeShown(
    env, session: &mut Session
) -> JByteArray, fallback(ptr::null_mut()) {
    match session.take_shown_surfaces() {
        Some(rows) => new_byte_array(env, &rows),
        None => ptr::null_mut(),
    }
});

session_jni!(Java_exact_android_SurfaceNative_report(
    env, session: &mut Session,
    node: JInt,
    generation: JInt,
    failed: JBoolean,
    text: JString,
    now_ms: JLong,
) -> JBoolean, fallback(0) {
    let Some(text) = try_read_jstring_utf16(env, text) else {
        return 1;
    };
    u8::from(session.surface_event(
        node as u32,
        generation as u32,
        failed != 0,
        text,
        now_ms.max(0) as u64,
    ))
});
