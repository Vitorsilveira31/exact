//! What an app and its placed widgets give each other (LLP 1126.000).

use crate::{quote_json, save_entries, PERSIST_LIMIT};
use exact_plan::{Plan, SlotsId, TypeKind, TypesId, Value};
use std::collections::{BTreeMap, BTreeSet};

/// The text that an app saves for its widgets: the dated props of [`save_entries`], or the rows
/// that a person can choose from, as JSON. `None` when it is too long.
pub fn save_widget_value(plan: &Plan, ty: TypesId, value: &Value) -> Option<String> {
    let entry = plan.type_(plan.type_(ty).elem?);
    let mut fields = entry.fields.iter().map(|id| plan.field(id));
    if fields.any(|field| plan.str(field.name) == "props") {
        save_entries(plan, ty, value)
    } else {
        save_rows(plan, ty, value)
    }
}

/// A row without an `id` or with that of an earlier one cannot be chosen.
fn save_rows(plan: &Plan, ty: TypesId, value: &Value) -> Option<String> {
    let row = plan.type_(plan.type_(ty).elem?);
    let names = row.fields.iter().map(|id| plan.str(plan.field(id).name));
    let names: Vec<_> = names.collect();
    let Value::List(list) = value else {
        return None;
    };
    let mut seen = BTreeSet::new();
    let mut rows = Vec::new();
    for row in list.iter() {
        let Value::Record(values) = row else {
            return None;
        };
        let texts = values.iter().map(|value| match value {
            Value::Option(text) => text.as_ref().and_then(|text| text.as_str()),
            value => value.as_str(),
        });
        let fields = names.iter().zip(texts);
        let row: BTreeMap<_, _> = fields
            .filter_map(|(name, text)| Some((*name, text?)))
            .collect();
        let id = row.get("id").copied().unwrap_or_default();
        if !id.is_empty() && !id.contains('\0') && seen.insert(id) {
            rows.push(object(
                row.into_iter().map(|(name, text)| (name, Some(text))),
            ));
        }
    }
    let text = format!("[{}]", rows.join(","));
    (text.len() <= PERSIST_LIMIT).then_some(text)
}

/// Write a JSON object. A field without a value is `null`.
fn object<'a>(fields: impl IntoIterator<Item = (&'a str, Option<&'a str>)>) -> String {
    let mut text = String::from("{");
    for (name, value) in fields {
        if text.len() > 1 {
            text.push(',');
        }
        quote_json(name, &mut text);
        text.push(':');
        match value {
            Some(value) => quote_json(value, &mut text),
            None => text.push_str("null"),
        }
    }
    text + "}"
}

/// The state of a widget's plan that holds the person's choices, and their value in `text`: each
/// parameter's name and its value, separated by NUL. `defaults` is the state's value before any
/// choice, which stays for a value that this version of the app does not offer. A chosen row of
/// the app is any text, and `none` without one.
pub fn restore_choices(
    plan: &Plan,
    defaults: Option<&Value>,
    text: &str,
) -> Result<(SlotsId, Value), String> {
    let choices: Vec<_> = text.split('\0').collect();
    let mut slots = plan.slots.iter();
    let index = slots.position(|slot| plan.str(slot.name) == "snapshot_configuration");
    let id = SlotsId(index.ok_or("the plan has no choices")? as u32);
    let Some(Value::Record(defaults)) = defaults else {
        return Err("the choices have no defaults".into());
    };
    let fields = plan.type_(plan.slot(id).ty).fields.iter();
    let fields = fields.zip(defaults.iter()).map(|(field, default)| {
        let field = plan.field(field);
        let ty = plan.type_(field.ty);
        let mut choices = choices.chunks_exact(2);
        let chosen = choices.find(|choice| choice[0] == plan.str(field.name));
        let chosen = chosen.map(|choice| choice[1]);
        if ty.kind == TypeKind::Option {
            return chosen.map_or(Value::NONE, |row| Value::some(Value::str(row)));
        }
        let mut offered = ty.fields.iter();
        let chosen = chosen.filter(|value| {
            ty.fields.len == 0 || offered.any(|member| plan.str(plan.field(member).name) == *value)
        });
        chosen.map_or_else(|| default.clone(), Value::str)
    });
    Ok((id, Value::Record(fields.collect())))
}

/// The answer to `placedWidgets(kind=…)` that a host read at `read_at`. `values` holds those of
/// `names` for each placement in turn, separated by NUL, and an empty text for a parameter without
/// a choice. Each distinct placement is there once, in an order that does not depend on that of the
/// widgets, and the placements of the answer `last` keep the time of their first read.
pub fn placed_answer(last: &str, read_at: f64, names: &str, values: &str) -> String {
    let names: Vec<_> = names.split('\0').collect();
    let values: Vec<_> = values.split('\0').collect();
    let placements = values.chunks_exact(names.len()).map(|values| {
        let values = values
            .iter()
            .map(|text| Some(*text).filter(|t| !t.is_empty()));
        object(names.iter().copied().zip(values))
    });
    // Without a placement `values` is one empty text, and each placement has a `family`.
    let placements = placements.filter(|_| values != [""]);
    let placements: Vec<_> = placements.collect::<BTreeSet<_>>().into_iter().collect();
    let placements = placements.join(",");
    let answer = format!("\"placements\":[{placements}]}}");
    if last.ends_with(&answer) {
        last.to_owned()
    } else {
        format!("{{\"readAt\":{read_at},{answer}")
    }
}
