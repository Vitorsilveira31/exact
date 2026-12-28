//! `lower-saved-size` warns when a state can outgrow its settings or window record.
//!
//! The compiler knows the maximum of a list and not the length of a text. A list of records
//! without a maximum is named. One with a maximum is named when it is too long with
//! [`TEXT`] characters in each text. A list of plain values without a maximum is quiet: it is
//! most often a short set of ids or choices.

use crate::LowerError;
use contract_types::{Checked, Shapes, Ty};

/// The most JSON that a device saves of one state (`exact_plan_observe::PERSIST_LIMIT`).
const LIMIT: f64 = 256. * 1024.;

/// The characters of a text of unknown length, a little less than a UUID has.
const TEXT: f64 = 32.;

pub(super) fn check(checked: &Checked<'_>, out: &mut Vec<LowerError>) {
    let root = &checked.expanded.root;
    let slots = checked.types.components.first().map(|c| &c.slots);
    for (state, ty) in root.states.iter().zip(slots.into_iter().flatten()) {
        let Some(persist) = root.persist.iter().find(|p| p.name == state.name) else {
            continue;
        };
        let limit = if persist.restore {
            exact_plan::WINDOW_STATE_LIMIT as f64
        } else {
            LIMIT
        };
        let cause = match size(ty, &checked.types.shapes) {
            None => format!("nothing limits how many records `{}` holds", state.name),
            Some(full) if full > limit => format!(
                "with {TEXT} characters in each text, `{}` takes {:.0} KiB when it is full",
                state.name,
                full / 1024.
            ),
            Some(_) => continue,
        };
        let remedy = if persist.restore {
            "All `restore` values in a window share 16 KiB including their names and the record header. Save fewer items or keep the list in a collection."
        } else {
            "A device saves at most 256 KiB of a `persist` state, counted as JSON, and a browser 65,536 characters. A longer value is not saved, the app is not told, and the next launch reads the last value that fitted. Give the list a maximum that fits, as in `Row[200]`, and add to it only while it has room. Keep more than that in a `collection`"
        };
        out.push(LowerError {
            id: "lower-saved-size",
            message: format!("{cause}. {remedy}"),
            span: persist.span,
        });
    }
}

/// About the JSON of the longest value of `ty`, or `None` where a list of records has no maximum.
fn size(ty: &Ty, shapes: &Shapes) -> Option<f64> {
    Some(match ty {
        Ty::String | Ty::Id(..) => TEXT + 2.,
        Ty::Option(of) => size(of, shapes)?,
        Ty::List(of) if matches!(**of, Ty::Record(_)) => return None,
        Ty::BoundedList(of, most) => (size(of, shapes)? + 1.) * f64::from(*most),
        Ty::Record(name) => {
            let fields = shapes.map.get(name)?.iter();
            fields
                .map(|(_, ty)| Some(size(ty, shapes)? + 1.))
                .sum::<Option<f64>>()?
                + 1.
        }
        _ => 1.,
    })
}
