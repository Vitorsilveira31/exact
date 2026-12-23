//! Decoded immutable records retain their identity and their parsed fields.
use crate::{active::events::replace_once, plan::Plan};
use exact_plan::{bytecode::is_literal, TypeKind};

/// Whether an answer keeps the records of the last one that did not change. A cache compares its
/// inputs by content, and equal records compare at once only when they are the same objects.
pub(crate) fn retained(plan: &Plan) -> bool {
    let facts = &plan.facts;
    let records = plan.resources.iter().any(|resource| {
        let kind = plan.type_(resource.ty).kind;
        matches!(kind, TypeKind::List | TypeKind::Record)
    });
    let again = || {
        crate::routes::requests::has_refresh(plan)
            || plan.mutations.iter().any(|m| !m.refreshes.is_empty())
            || plan.resources.iter().any(|resource| {
                resource.keep
                    || crate::active::resource_inputs(plan, resource)
                        .any(|input| !is_literal(plan, plan.code(input)))
            })
    };
    !plan.resources.is_empty() && crate::expr::Helper::Parsed.needed(plan)
        || (facts.binding_graph.get() || facts.derive_cache.get()) && records && again()
}

pub(crate) fn wire(plan: &Plan, source: String, transaction: bool) -> Result<String, String> {
    if !retained(plan) {
        return Ok(source);
    }
    let (from, to) = if transaction {
        (
            "row.decode(parsed)",
            "$retain(row.value,row.decode(parsed))",
        )
    } else {
        (
            "value=resource.decode(parsed)",
            "value=$retain(resource.value,resource.decode(parsed))",
        )
    };
    Ok(format!(
        "{}{}",
        include_str!("number-retain.js"),
        replace_once(&source, from, to)?
    ))
}
#[cfg(test)]
#[path = "number_rows_tests.rs"]
mod tests;
