//! Name the expression that reads a state which the page does not publish.
use crate::plan::Plan;
use exact_diag::Range;
use exact_plan::{Code, ComponentUsesId, Opcode};
use std::path::Path;

/// An expression of the view, its source text and the range of that text.
type Reader<'a> = (Code, Option<(&'a str, Range)>);
type Places<'a> = Option<(&'a contract::SourceMap, &'a Path)>;

fn readers<'a>(plan: &'a Plan<'_>, places: Places<'a>) -> impl Iterator<Item = Reader<'a>> + 'a {
    let bindings = plan.nodes.iter().enumerate().flat_map(move |(site, node)| {
        let place = move |row: &exact_plan::BindingsRow| {
            let (map, app) = places?;
            // The content of a `text` has no name of its own.
            crate::provenance::binding(map, site, row, app)
                .or_else(|| crate::provenance::first_line(map, map.node(site)?, app))
        };
        crate::plan::bindings(plan, &node)
            .map(move |row| (row.expr, place(&row)))
            .collect::<Vec<_>>()
    });
    let regions = plan.regions.iter().enumerate().flat_map(move |(id, row)| {
        let place =
            places.and_then(|(map, app)| crate::provenance::first_line(map, map.region(id)?, app));
        [(row.subject, place.clone()), (row.key, place)]
    });
    let calls = plan.component_uses.iter().enumerate();
    let calls = calls.flat_map(move |(id, row)| {
        let place = places.and_then(|(map, app)| {
            let call = map.component_use(ComponentUsesId(id as u32))?;
            crate::provenance::first_line(map, call, app)
        });
        row.args
            .iter()
            .map(|id| (plan.arg(id).expr, place.clone()))
            .collect::<Vec<_>>()
    });
    bindings.chain(regions).chain(calls)
}

fn message(plan: &Plan, slot: u32, place: Option<&(&str, Range)>) -> String {
    let name = plan.str(plan.slots[slot as usize].name);
    let reader = place.map_or_else(
        || "The view".into(),
        |(text, at)| format!("`{text}` at {}:{}:{}", at.file, at.line, at.column),
    );
    format!("{reader} reads the state `{name}`, which is missing from the page's dependencies")
}

/// Why the page cannot print or follow a read of this slot in `code`.
pub(crate) fn why(plan: &Plan, slot: u32, code: Code) -> String {
    // A read in a derive belongs to the expression that takes the derive.
    let reads = |root: Code| root == code || crate::active::walks_through(plan, root, code);
    let reader = readers(plan, plan.places).find(|&(root, _)| reads(root));
    message(plan, slot, reader.and_then(|(_, place)| place).as_ref())
}

/// The range that a message of [`why`] names.
pub(crate) fn range(
    plan: &Plan,
    map: &contract::SourceMap,
    app: &Path,
    why: &str,
) -> Option<Range> {
    readers(plan, Some((map, app))).find_map(|(code, place)| {
        let place = place?;
        crate::active::access(plan, code, Opcode::LoadSlot)
            .into_iter()
            .any(|slot| message(plan, slot, Some(&place)) == why)
            .then_some(place.1)
    })
}

#[cfg(test)]
#[path = "binding_missing_tests.rs"]
mod tests;
