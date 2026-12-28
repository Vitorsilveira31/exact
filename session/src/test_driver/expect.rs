//! What a check says of a reading. The session and a browser page both supply readings.
use contract_syntax::Step;

pub(crate) fn tree(target: &str, present: bool, found: bool) -> Option<String> {
    let verb = if present { "have" } else { "omit" };
    (present != found).then(|| format!("expected tree to {verb} {target:?}"))
}

/// `actual` is `None` when no node has the test ID. `hint` then says what may be meant.
pub(crate) fn text(
    target: &str,
    value: &str,
    actual: Option<&str>,
    hint: impl FnOnce() -> String,
) -> Option<String> {
    let found = match actual {
        Some(actual) if actual == value => return None,
        Some(actual) => format!("got Some({actual:?})"),
        None => format!("but no node has testId {target:?}{}", hint()),
    };
    Some(format!("expected text {target:?} to be {value:?}, {found}"))
}

pub(crate) fn name(step: &Step, read: Result<String, String>) -> Option<String> {
    let Step::ExpectName { target, value, .. } = step else {
        unreachable!("only a name check reads a name")
    };
    match read {
        Ok(name) if name == *value => None,
        Ok(name) => Some(format!(
            "expected name {target:?} to be {value:?}, got {name:?}"
        )),
        Err(why) => Some(why),
    }
}

pub(crate) fn focused(target: &str, read: Result<bool, String>) -> Option<String> {
    match read {
        Ok(true) => None,
        Ok(false) => Some(format!("expected {target:?} to be focused")),
        Err(why) => Some(why),
    }
}

/// `actual` is `None` when no node has the test ID.
pub(crate) fn disabled(step: &Step, actual: Option<bool>) -> Option<String> {
    let Step::ExpectDisabled {
        target, disabled, ..
    } = step
    else {
        unreachable!("only `expect disabled` and `expect enabled` read this")
    };
    match actual {
        None => Some(format!("no node has test ID {target:?}")),
        Some(actual) if actual == *disabled => None,
        Some(_) => {
            let expected = if *disabled { "disabled" } else { "enabled" };
            Some(format!("expected {expected} {target:?}"))
        }
    }
}
