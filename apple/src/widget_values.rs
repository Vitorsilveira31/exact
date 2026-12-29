//! The values that the app saves for its placed widgets (LLP 1126.000 D8).
use crate::Session;
use exact_core_plan::host_facts::placed_widgets;
use std::ffi::c_void;

/// Put the saved text of a value in `text`, which lives until the session's next output: the dated
/// props of a widget, or the rows that its Edit Widget sheet offers. `names`
/// holds the value and the resources that it reads, separated by NUL. Answers 0 while a resource
/// has no answer, and -1 for a value that is too large.
///
/// # Safety
/// The session is live and exclusive. `names` is readable for `len`; `text` and `size` are writable.
#[no_mangle]
pub unsafe extern "C" fn exact_session_widget_values(
    raw: *mut c_void,
    names: *const u8,
    len: usize,
    text: *mut *const u8,
    size: *mut usize,
) -> i32 {
    let session = &mut *raw.cast::<Session>();
    let (Ok(names), Ok(loaded)) = (crate::read(names, len), session.engine()) else {
        return 0;
    };
    let saved = match snapshot(&loaded.engine, names) {
        Ok(value) => value,
        Err(status) => return status,
    };
    let bytes = session.output(saved);
    (*text, *size) = (bytes.as_ptr(), bytes.len());
    1
}

/// Read the current value from the engine that owns the displayed view.
pub fn snapshot(engine: &crate::CoreEngine, names: &str) -> Result<String, i32> {
    let (ty, value) = engine.answered_value(names).ok_or(0)?;
    exact_plan_observe::save_widget_value(engine.plan(), ty, value).ok_or(-1)
}

/// `json` holds the answer to `placedWidgets(kind=…)` for `kind`. Answers as [`crate::take_facts`]
/// does.
///
/// # Safety
/// The caller exclusively owns this live session for the turn. `kind` and `json` are readable for
/// their lengths.
#[no_mangle]
pub unsafe extern "C" fn exact_session_placed_widgets(
    raw: *mut c_void,
    kind: *const u8,
    kind_len: usize,
    json: *const u8,
    len: usize,
) -> i32 {
    let session = &mut *raw.cast::<Session>();
    let texts = crate::read(kind, kind_len).and_then(|kind| Ok((kind, crate::read(json, len)?)));
    if let (Ok((kind, _)), Ok(state)) = (&texts, session.engine()) {
        let plan = state.engine.plan();
        if !plan.resources.iter().any(|row| {
            plan.str(row.source) == exact_plan::PLACED_WIDGETS
                && exact_core_plan::host_facts::literal_target(plan, row) == Some(*kind)
        }) {
            return 0;
        }
    }
    crate::take_facts(session, texts, |facts, (kind, json)| {
        facts.surfaces.insert(placed_widgets(kind), json.into());
    })
}

#[cfg(test)]
#[path = "widget_values_tests.rs"]
mod tests;
