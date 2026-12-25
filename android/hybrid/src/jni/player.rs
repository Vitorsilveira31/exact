use super::*;

session_jni!(Java_exact_android_PlayerNative_report(
    env, session: &mut Session,
    revision: JLong,
    node: JInt,
    generation: JInt,
    kind: JInt,
    seconds: JDouble,
    source: JString,
    now_ms: JLong,
) -> (), fallback(()) {
    let target = exact_scene::Target::new(revision as u64, node as u32, generation as u32);
    if let Some(source) = try_read_jstring_utf16(env, source) {
        session.player_report(target, kind as u32, seconds, source, now_ms.max(0) as u64);
    }
});
