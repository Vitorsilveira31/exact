//! Colour tokens that a mode or a dial changes. The engine publishes such a colour, as it does one bound to state.

use super::*;
use exact_color::dial::follows;

/// What each mode gives the colour token `name`, if a mode or a dial changes it.
fn values<'a>(plan: &'a Plan, name: &str) -> Option<impl Iterator<Item = &'a str>> {
    let token = plan.theme.iter().find(|t| t.kind == 0 && plan.str(t.name) == name)?;
    let slices = token.slices.start as usize..(token.slices.start + token.slices.len) as usize;
    let own = Some(plan.str(token.value)).filter(|_| slices.is_empty());
    if own.is_some_and(|value| !follows(value)) {
        return None;
    }
    Some(own.into_iter().chain(slices.map(|at| plan.str(plan.theme_slices[at].value))))
}

fn plain(value: &str) -> bool {
    follows(value) || matches!(parse_color_value(value), Some(ParsedColor::Fixed(_) | ParsedColor::LightDark(..)))
}

/// Whether a mode or a dial changes `name`, and a drawing can take each of its colours.
pub(super) fn published(plan: &Plan, name: &str) -> bool {
    values(plan, name).is_some_and(|mut values| values.all(plain))
}

/// The first colour a mode gives `name` that a drawing cannot take.
pub(super) fn refused<'a>(plan: &'a Plan, name: &str) -> Option<&'a str> {
    values(plan, name)?.find(|value| !plain(value))
}
