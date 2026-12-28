//! ActivityKit's side of `exactActivities()` and of the sends that start, update and end a
//! Live Activity (LLP 1126.001 WP9).
use crate::Session;
use exact_engine_api::{CallFailure, CallFailureKind, Engine as _, Reply};
use exact_js_value::activity_row;
use exact_plan::Value;
use serde_json::json;
use std::ffi::c_void;

/// `json` holds the fields of `exactActivities()`. Answers as [`crate::take_facts`] does.
///
/// # Safety
/// The caller exclusively owns this live session for the turn. `json` is readable for `len`.
#[no_mangle]
pub unsafe extern "C" fn exact_session_activities(
    raw: *mut c_void,
    json: *const u8,
    len: usize,
) -> i32 {
    let session = &mut *raw.cast::<Session>();
    let json = crate::read(json, len);
    crate::take_facts(session, json, |facts, json| {
        facts.activities_linked = true;
        facts.activities_json = Some(json.into());
    })
}

/// Put the sends that wait in `text`, as a JSON array that lives until the session's next output.
/// Answers whether there is one. The host answers each with `exact_session_activity_answer`.
///
/// # Safety
/// The session is live and exclusive. `text` and `size` are writable.
#[no_mangle]
pub unsafe extern "C" fn exact_session_activity_sends(
    raw: *mut c_void,
    text: *mut *const u8,
    size: *mut usize,
) -> bool {
    let session = &mut *raw.cast::<Session>();
    let Ok(loaded) = session.engine() else {
        return false;
    };
    let sends = loaded.engine.take_activity_sends();
    if sends.is_empty() {
        return false;
    }
    let plan = loaded.engine.plan();
    let rows: Vec<_> = sends
        .iter()
        .map(|send| activity_row(plan, send.ticket, send.name, &send.args))
        .collect();
    let waiting = sends.into_iter();
    let waiting = waiting.map(|send| (send.ticket, send.capability));
    session.activity_sends.extend(waiting);
    let bytes = session.output(json!(rows).to_string());
    (*text, *size) = (bytes.as_ptr(), bytes.len());
    true
}

/// What a refusal of ActivityKit means, for the app's log and `failure`.
fn reason(code: &str) -> &'static str {
    match code {
        "denied" => "Live Activities are off for this app in Settings",
        "visibility" => "an activity starts only while the app is in front",
        "limit" => "too many activities are active",
        "size" => "the activity attributes and state together exceed 4 KB",
        "encoding" => "the activity attributes or state could not be encoded as JSON",
        "unknown" => "no activity matches this kind or id",
        "unsupported" => "this version of iOS shows no activity",
        _ => "ActivityKit refused it",
    }
}

/// Answer a send with the activity's id, or with the code of a refusal. Answers whether the
/// session has something to take.
///
/// # Safety
/// The caller exclusively owns this live session. `text` is readable for `len`.
#[no_mangle]
pub unsafe extern "C" fn exact_session_activity_answer(
    raw: *mut c_void,
    ticket: u64,
    done: bool,
    text: *const u8,
    len: usize,
) -> bool {
    let session = &mut *raw.cast::<Session>();
    let waiting = &mut session.activity_sends;
    let at = waiting.iter().position(|(waits, _)| *waits == ticket);
    let (Some(at), Ok(text)) = (at, crate::read(text, len)) else {
        return false;
    };
    let (_, capability) = waiting.swap_remove(at);
    let answer = if done {
        Ok(Value::record(vec![Value::str(text)]).to_bytes())
    } else {
        let kind = CallFailureKind::Unavailable;
        Err(CallFailure::with_source_code(
            kind,
            reason(text),
            Some(text.into()),
        ))
    };
    let settle = session.settler();
    let Ok(loaded) = session.engine() else {
        return false;
    };
    let before = loaded.engine.next_turn_index();
    let _ = loaded.engine.deliver(&capability, Reply::Called(answer));
    if loaded.engine.next_turn_index() == before {
        return false;
    }
    settle(loaded);
    true
}
