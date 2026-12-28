//! What roles, states and VoiceOver need.
use super::{
    appearance_none, hrefs, instructions_of, listens, native_kind, native_property,
    property_values, scene_table, separator_keys,
};
use exact_core_plan::BindingKey;
use exact_plan::{BindingsRow, Code, EventKind, Plan};
use exact_scene::Role;
use exact_schema::PropId;

pub(crate) fn access_disabled(plan: &Plan) -> bool {
    native_property(plan, &[PropId::AccessibilityDisabled])
}

pub(crate) fn accessibility_focus(plan: &Plan) -> bool {
    listens(plan, EventKind::Accessibilityfocuschange)
}

/// Select the presenter for mapped roles, computed roles and states
/// (LLP 1172.023.000 R11). The scene can also infer the link role from
/// href without a role binding.
pub fn accessibility(plan: &Plan) -> bool {
    hrefs(plan)
        || accessibility_focus(plan)
        || accessibility_rows(plan, None)
        || exact_core_plan::presentation::has_swipe_groups(plan)
        || exact_core_plan::access_actions(plan)
        || exact_core_plan::list_rotors(plan)
        || exact_core_plan::access_details(plan)
        || exact_core_plan::speak_as(plan)
        || exact_core_plan::text_language(plan)
        || separator_keys(plan)
        // Its reader leaves out a button that only a menu shows.
        || exact_core_plan::native_tables::plan_uses_menu_placement(plan, "only")
}

/// Whether VoiceOver reads parts of a name in a way of their own.
pub fn spoken_ranges(plan: &Plan) -> bool {
    exact_core_plan::speak_as(plan) || exact_core_plan::text_language(plan)
}

/// The Swift files for the actions and the details that elements offer and for the ranges that
/// VoiceOver reads in their own way.
pub(crate) fn element_access(plan: &Plan, reloadable: bool) -> Vec<&'static str> {
    let parts: [(fn(&Plan) -> bool, &[&str]); 4] = [
        (exact_core_plan::list_rotors, &["accessibility/ListRotors"]),
        (
            exact_core_plan::access_actions,
            &["accessibility/AccessActions"],
        ),
        (
            exact_core_plan::access_details,
            &["accessibility/AccessDetails", "scene/SceneDetails"],
        ),
        (
            spoken_ranges,
            &["accessibility/SpokenText", "scene/SceneSpeech"],
        ),
    ];
    parts
        .into_iter()
        .filter(move |(used, _)| reloadable || used(plan))
        .flat_map(|(_, files)| files.iter().copied())
        .collect()
}

/// Whether an element says that the content it opens is shown.
pub(crate) fn disclosures(plan: &Plan) -> bool {
    native_property(plan, &[PropId::AccessibilityExpanded])
}

pub fn landmarks(plan: &Plan) -> bool {
    accessibility_rows(plan, Some("LANDMARKS"))
}

pub(crate) fn status_announcements(plan: &Plan) -> bool {
    accessibility_rows(plan, Some("STATUS_ANNOUNCEMENTS"))
}

pub fn has_role(plan: &Plan, roles: &[&str]) -> bool {
    property_values(plan, PropId::AccessibilityRole).any(|code| names_role(plan, code, roles))
}

/// Whether the plan can have a segmented control: a `group`, native `item` buttons and the
/// `state` that chooses one. The host then decides on each group of the scene by itself.
pub fn segments(plan: &Plan, group: Role, item: Role, state: PropId) -> bool {
    let has = |role: Role| {
        plan.nodes.iter().any(|node| {
            crate::admit::last_prop(plan, &node, PropId::AccessibilityRole)
                .is_some_and(|b| names_role(plan, b.expr, &[role.name()]))
                && !appearance_none(plan, &node)
                && (role == group
                    || native_kind(plan, &node) == Some(exact_scene_images::Kind::Button))
        })
    };
    native_property(plan, &[state]) && has(group) && has(item)
}

pub(crate) fn radio_segments(plan: &Plan) -> bool {
    let checked = PropId::AccessibilityChecked;
    segments(plan, Role::Radiogroup, Role::Radio, checked)
}

fn accessibility_rows(plan: &Plan, flag: Option<&str>) -> bool {
    if flag.is_some() && !native_property(plan, &[PropId::AccessibilityRole]) {
        return false;
    }
    let scene = scene_table();
    let rows = |key: &str| scene[key].as_array().unwrap();
    if flag.is_none() {
        let states: Vec<_> = rows("states")
            .iter()
            .filter_map(|s| PropId::from_name(s["prop"].as_str()?))
            .collect();
        if native_property(plan, &states) {
            return true;
        }
    }
    let names: Vec<_> = rows("roles")
        .iter()
        .filter(|r| r["uikit"]["feature"] == "accessibility")
        .filter(|r| flag.is_none_or(|flag| r["uikit"]["swift_flag"] == flag))
        .flat_map(|r| {
            std::iter::once(&r["name"]).chain(r["aliases"].as_array().into_iter().flatten())
        })
        .map(|name| name.as_str().unwrap())
        .collect();
    !names.is_empty()
        && plan
            .bindings
            .iter()
            .filter(|b| b.is_prop(PropId::AccessibilityRole))
            .any(|b| may_name_role(plan, &b, &names))
}

/// Whether an element can be a toolbar or a grid that the arrow keys move in.
pub fn key_groups(plan: &Plan) -> bool {
    plan.bindings.iter().any(|b| {
        b.is_prop(PropId::AccessibilityRole) && may_name_role(plan, &b, &["toolbar", "grid"])
    })
}

/// Whether a role binding can name one of `roles`. A condition counts with the text of each arm.
fn may_name_role(plan: &Plan, binding: &BindingsRow, roles: &[&str]) -> bool {
    let mut named = false;
    let closed = exact_core_plan::closed_string_words(plan, binding, |text| {
        named |= has_role_token(text, roles);
    });
    named || !closed
}

fn has_role_token(text: &str, roles: &[&str]) -> bool {
    text.split_ascii_whitespace()
        .any(|token| roles.iter().any(|r| r.eq_ignore_ascii_case(token)))
}

/// Whether a role binding's code can name one of `roles`: a string it pushes has one as a
/// token, or it reads anything but constants.
pub(super) fn names_role(plan: &Plan, code: Code, roles: &[&str]) -> bool {
    use exact_plan::{Opcode, StrId};
    instructions_of(plan.code_at(code)).any(|decoded| {
        let Ok(i) = decoded else { return true };
        match i.op {
            Opcode::Str => has_role_token(plan.str(StrId(i.args[0] as u32)), roles),
            Opcode::Number | Opcode::Bool | Opcode::Return => false,
            _ => true,
        }
    })
}
