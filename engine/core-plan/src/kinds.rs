//! The build record and the installed app compare an update's kinds with the release's
//! (LLP 1172.014 E2). Even a plan that reuses every expression can need a new native view.
use crate::{
    sites,
    sites::BindingKey,
    vocab::{NodeType, PropId},
    Counts,
};
use alloc::{format, string::String, vec::Vec};
use exact_core::layout_seam::LayoutKind;
use exact_core::SmallSort;
use exact_plan::Plan;

/// A press handler or href on a run needs the geometry of its enclosing paragraph.
pub fn plan_uses_inline_controls(plan: &Plan) -> bool {
    crate::any_run(plan, |n| crate::has_press_action(plan, n))
}

/// A press on a paragraph uses its own presenter, even when it has no runs.
pub fn plan_uses_text_control(mounts: &crate::Mounts) -> bool {
    let plan = mounts.plan();
    plan.nodes.iter().any(|node| {
        node.node_type == NodeType::Text as u8
            && crate::has_press_action(plan, &node)
            && !crate::runs::in_text(mounts, &node)
    })
}

/// Native requirements that older expression records did not distinguish.
pub fn native_controls(plan: &Plan) -> impl Iterator<Item = &'static str> {
    let mut cache = Default::default();
    let mounts = crate::Mounts::new(plan, &mut cache);
    let field = plan.nodes.iter().any(|node| {
        node.node_type == NodeType::TextInput as u8 && !sites::color_input(plan, &node)
    });
    [
        field.then_some("node.TextInput.field"),
        sites::needs_color_well(plan).then_some("node.TextInput.color"),
        plan_uses_text_control(&mounts).then_some("layout.text-control"),
        plan_uses_inline_controls(plan).then_some("layout.run-control"),
        crate::swipes::has_swipe_toggles(plan).then_some("handlers.swipe-toggle"),
    ]
    .into_iter()
    .flatten()
}

/// The keys of the census that an expression can add, and those that another check covers: a
/// record holds each style value. An entry with a final dot names a whole group. A first
/// `testId` is among them, because without its reader only UI tests miss it.
const OPEN: &str =
    "header. nodes. opcode. pool. slots. stdlib. style. style-binding. types. value. \
    prop.testId table.actions table.args table.bindings table.date_styles table.derives \
    table.fields table.functions table.handlers table.list_maxima table.nodes table.params \
    table.scalar_counts table.send_keys table.slots table.time_zones table.timer_delays \
    table.types table.writes";

fn open(key: &str) -> bool {
    let group = |entry: &str| entry.ends_with('.') && key.starts_with(entry);
    OPEN.split(' ').any(|entry| entry == key || group(entry))
}

/// The kinds of `plan`, whose census is `used`, sorted. One census key can stand for controls
/// and paragraphs that a host draws with different code, so each of those has a kind as well.
pub fn kinds(plan: &Plan, used: &Counts) -> Vec<String> {
    let mut kinds: Vec<_> = used.keys().filter(|key| !open(key)).cloned().collect();
    for binding in plan.bindings.iter() {
        if binding.is_prop(PropId::Type) {
            let closed = crate::closed_words(plan, &binding, |word| {
                kinds.push(format!("prop.type.{}", word.to_ascii_lowercase()));
            });
            // A value that only a run can tell needs the code of every type.
            if !closed {
                kinds.push("prop.type.*".into());
            }
        }
    }
    for node in plan.nodes.iter() {
        match sites::form_control(plan, &node) {
            Some(LayoutKind::Switch) => kinds.push("control.switch".into()),
            Some(LayoutKind::Stepper) => kinds.push("control.stepper".into()),
            _ => {}
        }
        let tag = sites::literal_text(plan, &node, PropId::SemanticTag);
        if let Some(tag @ ("dialog" | "label" | "textarea")) = tag {
            kinds.push(format!("prop.semanticTag.{tag}"));
        }
    }
    kinds.extend(native_controls(plan).map(String::from));
    if crate::any_run(plan, |_| true) {
        kinds.push("layout.run".into());
    }
    if crate::pads_runs(plan) {
        kinds.push("layout.run-padding".into());
    }
    if crate::inline_pills(plan) {
        kinds.push("layout.run-pill".into());
    }
    kinds.small_sort();
    kinds.dedup();
    kinds
}

/// Count each kind of `plan` that is not in `own`, the release's kinds, as missing.
#[cfg(exact_update_kinds)]
pub(crate) fn refuse_others(plan: &Plan, own: &str, admission: &mut crate::Admission) {
    for kind in kinds(plan, &admission.used) {
        if !own.split(' ').any(|name| name == kind) {
            admission.missing.entry(kind).or_insert(1);
        }
    }
}
