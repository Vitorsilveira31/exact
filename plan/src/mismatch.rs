use crate::{Plan, TypeKind, TypesId, Value};
use alloc::{format, string::String};

/// Where a value that does not conform to `ty` first differs from it: a
/// path from the value's root and what was there, the refusal's `why`
/// (LLP 1101.002 §0 P9). Only asked once a value is refused.
pub fn mismatch(plan: &Plan, value: &Value, ty: TypesId) -> String {
    let mut path = String::from(plan.str(plan.type_(ty).name));
    let what = differs(plan, value, ty, &mut path).unwrap_or_else(|| "it conforms".into());
    format!("{path}: {what}")
}

fn differs(plan: &Plan, value: &Value, ty: TypesId, path: &mut String) -> Option<String> {
    let row = plan.type_(ty);
    match (row.kind, value) {
        (TypeKind::Option, Value::Option(Some(inner))) => differs(plan, inner, row.elem?, path),
        (TypeKind::List, Value::List(items)) => {
            if let Some(maximum) = plan.list_length_violation(ty, items.len()) {
                return Some(format!(
                    "list length {} exceeds the declared maximum {maximum}",
                    items.len()
                ));
            }
            let elem = row.elem?;
            let (i, item) = items
                .iter()
                .enumerate()
                .find(|(_, v)| !v.conforms(plan, elem))?;
            path.push_str(&format!("[{i}]"));
            differs(plan, item, elem, path)
        }
        (TypeKind::Record, Value::Record(values)) => {
            let declared = row.fields.len as usize;
            for (i, f) in row.fields.iter().enumerate() {
                let field = plan.field(f);
                let Some(v) = values.get(i) else { break };
                if !v.conforms(plan, field.ty) {
                    path.push('.');
                    path.push_str(plan.str(field.name));
                    return differs(plan, v, field.ty, path);
                }
            }
            (values.len() != declared).then(|| {
                let first = row.fields.iter().nth(values.len().min(declared));
                let missing = match first {
                    Some(f) if values.len() < declared => {
                        format!(", from `{}` on", plan.str(plan.field(f).name))
                    }
                    _ => String::new(),
                };
                format!(
                    "{} fields where the shape declares {declared}{missing}",
                    values.len()
                )
            })
        }
        _ if value.conforms(plan, ty) => None,
        (TypeKind::String, v) if v.is_str() => Some("a string outside the declared enum".into()),
        (kind, _) => Some(format!(
            "a {kind:?} was declared, and {} answered",
            found(value)
        )),
    }
}

/// A value as a refusal names it. It can reach a log, so no string's text is in it.
fn found(value: &Value) -> String {
    match value {
        Value::Number(n) => format!("{n}"),
        Value::Bool(b) => format!("{b}"),
        Value::Unit => "unit".into(),
        Value::Option(None) => "none".into(),
        Value::Option(Some(v)) => format!("some({})", found(v)),
        Value::List(items) => format!("a list of {}", items.len()),
        Value::Record(items) => format!("a record of {} fields", items.len()),
        _ => "a string".into(),
    }
}
