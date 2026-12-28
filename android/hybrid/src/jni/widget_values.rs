//! What the app and its placed widgets give each other (LLP 1126.000 D15, D16).
use super::*;

/// The text that the app saves for the value in `names`. `long` says that it is too long, an empty
/// text that a list of dated props has no entry, and null that a resource which the value reads
/// has no answer yet.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_WidgetValuesNative_read(
    env: JNIEnv,
    _class: JClass,
    handle: JLong,
    names: JString,
) -> JString {
    let Some(session) = (handle as *mut Session).as_mut() else {
        return ptr::null_mut();
    };
    let engine = &session.engine;
    let Some((ty, value)) = engine.answered_value(&read_jstring(env, names)) else {
        return ptr::null_mut();
    };
    let saved = exact_plan_observe::save_widget_value(engine.plan(), ty, value);
    new_jstring(env, &saved.unwrap_or_else(|| "long".into()))
}

/// Answers `placedWidgets(kind=…)`, and whether the session has something to take.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_WidgetValuesNative_placed(
    env: JNIEnv,
    _class: JClass,
    handle: JLong,
    now_ms: JLong,
    kind: JString,
    read_at: JDouble,
    names: JString,
    values: JString,
) -> JBoolean {
    let Some(session) = (handle as *mut Session).as_mut() else {
        return 0;
    };
    let [kind, names, values] = [kind, names, values].map(|text| read_jstring(env, text));
    session
        .place_widgets(now_ms.max(0) as u64, &kind, read_at, &names, &values)
        .into()
}
