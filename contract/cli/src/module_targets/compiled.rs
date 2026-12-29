//! The module calls and events that a compiled plan holds.

use super::owner_of;
use exact_plan::{Opcode, Plan, StrId};
use serde_json::Value;
use std::collections::BTreeSet;

pub(super) struct CompiledCall<'a> {
    pub package: &'a str,
    pub operation: &'a str,
    /// The plan row's kind: a `send`, or else a `source`.
    pub send: bool,
    pub owner: Option<String>,
    pub schema: Option<&'a str>,
}

pub(super) fn compiled_calls(plan: &Plan) -> impl Iterator<Item = CompiledCall<'_>> {
    // Legacy packages also emit sibling signatures for their substitutes.
    // Resources, route lists and sends name their sources. Lowering marks
    // checked unit effects because their opcode is shared with host commands.
    let legacy_sources = std::cell::LazyCell::new(|| {
        plan.resources
            .iter()
            .map(|resource| resource.source)
            .chain(plan.routes.iter().map(|route| route.pages))
            .chain(
                plan.actions
                    .iter()
                    .flat_map(|action| exact_plan::bytecode::instructions(plan.code(action.body)))
                    .flatten()
                    .filter_map(|instruction| match instruction.op {
                        Opcode::Send => Some(StrId(instruction.args[1] as u32)),
                        _ => None,
                    }),
            )
            .collect::<BTreeSet<_>>()
    });
    plan.modules.iter().filter_map(move |module| {
        let schema = plan
            .str(module.request)
            .strip_prefix("schema:")
            .and_then(|request| request.split_once(':').map(|(_, digest)| digest));
        let source = plan.sources[module.source.0 as usize].name;
        let substitute: Value =
            serde_json::from_str(plan.str(module.substitute)).unwrap_or_default();
        (schema.is_some()
            || legacy_sources.contains(&source)
            || substitute["compiledEffect"] == true)
            .then(|| CompiledCall {
                package: plan.str(module.package),
                operation: plan.str(module.declared),
                send: module.send,
                owner: owner_of(&substitute),
                schema,
            })
    })
}

pub(super) struct CompiledEvent<'a> {
    pub package: &'a str,
    pub name: &'a str,
    pub raised: &'a str,
    pub hold: u32,
    pub budget: u32,
}

pub(super) fn compiled_events(plan: &Plan) -> impl Iterator<Item = CompiledEvent<'_>> {
    plan.module_events.iter().map(|event| CompiledEvent {
        package: plan.str(event.package),
        name: plan.str(event.declared),
        raised: plan.str(event.raised),
        hold: event.hold,
        budget: event.budget,
    })
}

/// Whether a declaration declares this compiled call. A schema call names
/// its schema's digest; a legacy one needs the declaration's own entry of
/// the row's kind, a `send` for a send and a `source` for a source.
pub(super) fn declares_call(declaration: &Value, call: &CompiledCall<'_>) -> bool {
    let kind = if call.send { "send" } else { "source" };
    call.schema.is_some()
        || declaration["names"]
            .as_array()
            .into_iter()
            .flatten()
            .any(|entry| entry[kind] == call.operation)
}

/// Whether a declaration's own entry compiles to this event row.
pub(super) fn declares_event(declaration: &Value, event: &CompiledEvent<'_>) -> bool {
    let group = if declaration["kind"] == "module-schema" {
        "events"
    } else {
        "names"
    };
    declaration[group]
        .as_array()
        .into_iter()
        .flatten()
        .any(|entry| {
            entry["event"] == event.name
                && entry["raised"] == event.raised
                && entry["hold"].as_u64() == Some(event.hold.into())
                && entry["budget"].as_u64().unwrap_or(0) == u64::from(event.budget)
        })
}
