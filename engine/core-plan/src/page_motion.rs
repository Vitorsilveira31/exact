//! How a route enters and leaves (LLP 1013 D1). The compiler keeps the text of each `animation`
//! under a reserved key of the route's dataset.
use alloc::string::String;
use exact_core_eval::native_props::string_property;
#[cfg(not(exact_core_no_std))]
use {
    crate::{node_bindings, presentation::holds_dataset_key, vocab::PropId, BindingKey as _},
    alloc::vec::Vec,
    exact_plan::{bytecode::instructions_of, NodesRow, Opcode, Plan, StrId, Value},
};

/// The keys of `::view-transition-new` and `::view-transition-old`.
pub const KEYS: [&str; 2] = ["exact-view-transition-new", "exact-view-transition-old"];

/// Whether a route of this plan says how it enters or leaves.
#[cfg(not(exact_core_no_std))]
pub fn has_page_motion(plan: &Plan) -> bool {
    plan.nodes.iter().any(|node| has_block(plan, &node))
}

#[cfg(not(exact_core_no_std))]
fn has_block(plan: &Plan, node: &NodesRow) -> bool {
    KEYS.iter()
        .any(|key| crate::presentation::may_have_dataset_key(plan, node, key))
}

/// Whether the dataset of `node` can hold nothing but blocks. A host that changes pages at once
/// ignores it.
#[cfg(not(exact_core_no_std))]
pub fn only_blocks(plan: &Plan, node: &NodesRow) -> bool {
    only_keys(plan, node, KEYS)
}

/// A literal dataset must round-trip with only the known keys. For a computed
/// dataset, account for every pair the compiler emits.
#[cfg(not(exact_core_no_std))]
pub(crate) fn only_keys(plan: &Plan, node: &NodesRow, keys: [&str; 2]) -> bool {
    let mut datasets = node_bindings(plan, node).filter(|b| b.is_prop(PropId::Dataset));
    let (Some(dataset), None) = (datasets.next(), datasets.next()) else {
        return false;
    };
    if let Some(json) = crate::native_tables::literal_string(plan, dataset.expr) {
        let mut pairs = Vec::new();
        for key in keys {
            if let Some(text) = string_property(json, key) {
                pairs.extend([Value::str(key), Value::str(&text)]);
            }
        }
        return exact_core_eval::native_props::serialize(&pairs).as_deref() == Some(json);
    }
    let held = keys.map(|key| holds_dataset_key(plan, node, key));
    let mut code = instructions_of(plan.code_at(dataset.expr)).flatten();
    let pairs = code.find(|op| op.op == Opcode::NativeProps);
    held.iter().all(Option::is_some)
        && pairs
            .is_some_and(|op| op.args[0] as usize == held.iter().flatten().filter(|h| **h).count())
}

/// The texts that the blocks of this plan can choose, among others from the same datasets.
#[cfg(not(exact_core_no_std))]
pub fn texts(plan: &Plan) -> Vec<String> {
    let mut texts = Vec::new();
    for node in plan.nodes.iter().filter(|node| has_block(plan, node)) {
        for dataset in node_bindings(plan, &node).filter(|b| b.is_prop(PropId::Dataset)) {
            if let Some(json) = crate::native_tables::literal_string(plan, dataset.expr) {
                texts.extend(page_motion(json).into_iter().flatten());
                continue;
            }
            let code = instructions_of(plan.code_at(dataset.expr)).flatten();
            let literals = code.filter(|op| op.op == Opcode::Str);
            texts.extend(literals.map(|op| plan.str(StrId(op.args[0] as u32)).to_owned()));
        }
    }
    texts
}

/// How a page comes in and how it goes away, `None` for the platform's own movement.
pub fn page_motion(dataset: &str) -> [Option<String>; 2] {
    KEYS.map(|key| string_property(dataset, key))
}
