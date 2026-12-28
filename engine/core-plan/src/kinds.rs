//! The kinds of element, attribute, event, command and declaration in a plan. A release that
//! takes any expression links native code for the kinds of its own plan alone, and admission
//! passes an element that the app has no view for. So the build's record and the installed
//! app compare an update's kinds with the release's (LLP 1172.014 E2).
use crate::{sites, sites::BindingKey, vocab::PropId, Counts};
use alloc::{format, string::String, vec::Vec};
use exact_core::layout_seam::LayoutKind;
use exact_core::SmallSort;
use exact_plan::Plan;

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
    if crate::any_run(plan, |_| true) {
        kinds.push("layout.run".into());
    }
    // The selection of native sources asks these two questions as well.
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
