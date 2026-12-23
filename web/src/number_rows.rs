//! Decoded immutable records retain their identity and their parsed fields.
use crate::{active::events::replace_once, control_emission::choose, plan::Plan};
use exact_plan::{bytecode::is_literal, Opcode, ResourcesId, TypeKind};

/// Whether an answer keeps the records of the last one that did not change. A cache compares its
/// inputs by content, and equal records compare at once only when they are the same objects.
pub(crate) fn retained(plan: &Plan) -> bool {
    let facts = &plan.facts;
    let again = || {
        let mut refreshed = std::collections::BTreeSet::new();
        for action in plan.actions.iter() {
            refreshed.extend(crate::active::access(plan, action.body, Opcode::Refresh));
        }
        for mutation in plan.mutations.iter() {
            refreshed.extend(mutation.refreshes.iter().map(|id| id.0));
        }
        (0..).zip(plan.resources.iter()).any(|(id, resource)| {
            let kind = plan.type_(resource.ty).kind;
            matches!(kind, TypeKind::List | TypeKind::Record)
                && plan.pagination(ResourcesId(id)).is_none()
                && (refreshed.contains(&id)
                    || resource.keep
                    || crate::active::resource_inputs(plan, resource)
                        .any(|input| !is_literal(plan, plan.code(input))))
        })
    };
    !plan.resources.is_empty() && crate::expr::Helper::Parsed.needed(plan)
        || (facts.binding_graph.get() || facts.derive_cache.get()) && again()
}

pub(crate) fn wire(plan: &Plan, source: String, transaction: bool) -> Result<String, String> {
    if !retained(plan) {
        return Ok(source);
    }
    let (from, to) = if transaction {
        (
            "row.decode(parsed)",
            // A paginated resource would copy its pages to answer `value`.
            choose(
                plan.resource_pages.is_empty(),
                "$retain(row.value,row.decode(parsed))",
                "$retain(row.chunks?0:row.value,row.decode(parsed))",
            ),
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
