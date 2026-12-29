//! The event fields that only some hosts can answer for, and what works on the others.
use super::press_detail;
use contract_lower::{EventFields, LowerError, Sites};
use exact_plan::{ActionsId, EventKind, Plan};
use std::collections::BTreeSet;

/// Only these hosts send the fields of a key and of a press. The web answers for all of them.
fn sends(target: &str, record: &str, field: &str) -> bool {
    if field == "samples" {
        return target == "ios";
    }
    match target {
        "macos" | "linux" => true,
        "ios" | "android" => record != "PointerEvent",
        _ => false,
    }
}

fn remedy(record: &str, field: &str) -> &'static str {
    match (record, field) {
        ("KeyboardEvent", "target") => "Use `keydown` on the element itself and bind its name, as in `keydown=pressed(\"title\")`.",
        (_, "target") => "Put the handler on the element itself and bind its name, as in `press=choose(\"title\")`.",
        (_, "defaultPrevented") => "Set a state in the inner action and read it in this one.",
        (_, "pointerType") => "To tell a key from a pointer, compare `detail` with 0.",
        (_, "movementX" | "movementY") => "Keep the last `clientX` and `clientY` in the state and subtract them.",
        (_, "samples") => "Use `offsetX` and `offsetY` for the latest point.",
        (_, "width" | "height") => "Omit the size of the contact.",
        _ => "It answers for `Shift`, `Control`, `Alt` and `Meta` on every host.",
    }
}

/// Whether one of these actions takes the record of a `contextmenu`.
fn opens_menu(plan: &Plan, readers: &BTreeSet<ActionsId>) -> bool {
    let menus = plan.handlers.iter();
    let menus = menus.filter(|h| h.event == EventKind::Contextmenu);
    plan.takes_record(menus, 0, |id| readers.contains(&id))
}

pub(super) fn refusals(
    fields: &EventFields,
    plan: &Plan,
    sites: &Sites,
    target: &str,
) -> Vec<LowerError> {
    let mut errors = Vec::new();
    for name in contract_types::OPTIONAL_EVENT_FIELDS {
        let Some(read) = fields.get(name) else {
            continue;
        };
        let (record, field) = name.split_once('.').expect("a record and its field");
        if matches!(field, "isPrimary" | "characterRange") {
            continue;
        }
        if !sends(target, record, field) {
            let hosts = match record {
                "PointerEvent" if field == "samples" => "web or iOS",
                "PointerEvent" => "web, macOS or Linux",
                _ => "web, macOS, iOS, Android or Linux",
            };
            let remedy = remedy(record, field);
            errors.push(LowerError {
                id: "event-field-target",
                message: format!("`{target}` does not send `{name}`. {remedy} Or target {hosts}."),
                span: read.first,
            });
        } else if target == "linux" && record == "PointerEvent" && opens_menu(plan, &read.actions) {
            errors.push(LowerError {
                id: "event-field-target",
                message: format!("On `linux` a `contextmenu` action gets no `PointerEvent`. Omit `{name}` there and bind what the action needs, as in `contextmenu=open(\"title\")`."),
                span: read.first,
            });
        } else if target != "macos"
            && record == "MouseEvent"
            && !matches!(field, "target" | "defaultPrevented")
        {
            let native = press_detail::unsupported(plan, &read.actions, target);
            if let Some((node, kind)) = native {
                errors.push(LowerError {
                    id: "event-field-target",
                    message: format!("On `{target}` a native {kind} does not say what pressed it. Omit `{name}` here or use an ordinary button in the page."),
                    span: sites.nodes[node].span,
                });
            }
        }
    }
    errors
}
