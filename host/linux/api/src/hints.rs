//! Hints that `interestfor` names (LLP 1231.000 D27).
use super::*;
use std::collections::BTreeSet;

/// Hover and focus delays in milliseconds. `None` keeps the host's own.
pub type Delays = [Option<u16>; 2];

pub(super) fn unset(delays: &Delays) -> bool {
    *delays == Delays::default()
}

/// Read the delays for a plan that shows a hint.
pub(super) fn delays(manifest: &serde_json::Value, plan: &Plan) -> Result<Delays, String> {
    match named(plan).is_empty() {
        true => Ok(Delays::default()),
        false => declared(manifest),
    }
}

/// Read the delays from app.json.
pub fn declared(manifest: &serde_json::Value) -> Result<Delays, String> {
    let Some(settings) = manifest.get("web_tooltips") else {
        return Ok(Delays::default());
    };
    if !settings.is_object() {
        return Err("Check web_tooltips in app.json. It must be an object.".into());
    }
    let delay = |name: &str| match &settings[name] {
        serde_json::Value::Null => Ok(None),
        value => (value.as_u64().and_then(|v| u16::try_from(v).ok()))
            .map(Some)
            .ok_or_else(|| {
                format!("Set web_tooltips.{name} in app.json to a whole number from 0 to 65535.")
            }),
    };
    Ok([delay("hover_delay_ms")?, delay("focus_delay_ms")?])
}

/// The ids that `interestfor` names.
pub fn named(plan: &Plan) -> BTreeSet<&str> {
    let props = plan.bindings.iter();
    props
        .filter(|b| b.kind == BindingKind::Prop && b.id == PropId::Interestfor as u16)
        .filter_map(|b| exact_core_plan::direct(plan.code(b.expr), exact_plan::Opcode::Str))
        .map(|id| plan.str(exact_plan::StrId(id)))
        .collect()
}

/// Refuse a `popovertarget` that can name a hint.
pub(super) fn check_target(
    plan: &Plan,
    target: &exact_plan::BindingsRow,
    hints: &BTreeSet<&str>,
) -> Result<(), String> {
    let mut hint = false;
    let known = exact_core_plan::closed_words(plan, target, |id| hint |= hints.contains(id));
    if hint {
        return Err(
            "On Linux, only `interestfor` opens a hint. Give `popovertarget` the id of a menu."
                .into(),
        );
    }
    if !known {
        return Err("This computed `popovertarget` can name a hint, and on Linux only `interestfor` opens one. Choose between literal menu ids.".into());
    }
    Ok(())
}
