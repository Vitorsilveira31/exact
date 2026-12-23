//! Build-time selection of the optional browser role keys (LLP 1172.011 E6).
use crate::events::Template;
use crate::{expr, plan::Plan, projection::props, routes::select_template};
use exact_kernel_style::{NodeType, PropId, RoleAxis, ROLE_KEYS};
use std::collections::{BTreeMap, BTreeSet};

#[derive(Clone, Default)]
pub(crate) struct Selection {
    pub(crate) script: Option<Script>,
    pub(crate) authored: BTreeSet<u32>,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(crate) enum Script {
    Tabs,
    Guarded,
    Roving,
}

pub(crate) fn select(plan: &Plan) -> Selection {
    select_arms(plan, plan.facts.route_arms.clone().unwrap_or_default())
}

pub(crate) fn select_arms(plan: &Plan, mut arms: BTreeMap<u32, usize>) -> Selection {
    if !crate::plan::has_prop(plan.bindings.iter(), PropId::AccessibilityRole) {
        return Selection::default();
    }
    let mut lists = BTreeMap::new();
    let mut members = Vec::new();
    let mut authored = BTreeSet::new();
    // A `keydown` action of a toolbar or a menu button can take a key first. A `keyup` action
    // hears a key only where the button keeps the focus.
    let (mut released, mut openers) = (BTreeSet::new(), BTreeSet::new());
    // The lists that can open as an automatic popover. An empty `popover` is one too.
    let mut opening = BTreeSet::new();
    for &(id, arm) in expr::constant_guards(plan) {
        arms.entry(id).or_insert(arm);
    }
    let mut guarded = plan.unselected();
    guarded.facts.route_arms = (!arms.is_empty()).then_some(arms);
    // Passes on each text that a binding can have, and tells whether it found all of them.
    let texts = |code, arm, each: &mut dyn FnMut(&str)| {
        let mut scope = crate::expr::Scope::at_arm(&guarded, arm);
        scope.finite_items = true;
        scope.budget = Some(Default::default());
        let found = expr::finite(&guarded, code, &scope, &mut |value| {
            value.as_str().into_iter().for_each(&mut *each);
            Ok(String::new())
        });
        found.is_ok()
    };
    for (id, node) in plan.nodes.iter().enumerate() {
        let role = props::binding(plan, id, PropId::AccessibilityRole);
        let button = node.node_type == NodeType::Control as u8
            || node.node_type == NodeType::Pressable as u8;
        if (role.is_none() && !button) || !crate::regions::included(&guarded, node.parent, node.arm)
        {
            continue;
        }
        let mut roles = BTreeSet::new();
        if let Some(binding) = role {
            texts(binding.expr, node.arm, &mut |role| {
                roles.insert(role.to_owned());
            });
        }
        let handles = |names: &[&str]| {
            node.handlers.iter().any(|h| {
                crate::active::events::admit(plan.handler(h).event)
                    .is_ok_and(|row| names.contains(&row.dom))
            })
        };
        let handles_keys = handles(&["keydown", "keyup", "keypress"]);
        if (button || roles.contains("toolbar")) && handles(&["keyup"]) {
            released.insert(id as u32);
        }
        if roles
            .iter()
            .any(|r| r == "toolbar" || ROLE_KEYS.iter().any(|k| k.role == r))
        {
            if handles_keys && !roles.contains("toolbar") {
                authored.insert(id as u32);
            }
            if let Some(binding) = props::binding(plan, id, PropId::Popover) {
                let mut automatic = false;
                let all = texts(binding.expr, node.arm, &mut |kind| {
                    automatic |= kind.is_empty() || kind.eq_ignore_ascii_case("auto");
                });
                opening.extend((automatic || !all).then_some(id as u32));
            }
            lists.insert(id as u32, roles);
        } else if button {
            members.push((id, roles, handles_keys));
        }
    }
    let mut roving = BTreeSet::new();
    // A single fixed menu item has no arrow destination. An automatic popover still takes focus.
    let mut seen_menus = BTreeSet::new();
    for (id, roles, handles_keys) in members {
        let has = |prop| props::binding(plan, id, prop).is_some();
        let names = has(PropId::Popovertarget) || has(PropId::Commandfor);
        let keeps = |holder| names && released.contains(&holder);
        openers.extend(keeps(id as u32).then_some(id as u32));
        let indexed = has(PropId::TabIndex);
        let mut changing = indexed || has(PropId::Disabled) || has(PropId::AccessibilityDisabled);
        let mut node = plan.node(exact_plan::NodesId(id as u32));
        while let Some(parent) = crate::mode::parent(plan, &node) {
            let child = node;
            node = plan.node(parent);
            changing |= child.arm != node.arm;
            let Some(groups) = lists.get(&parent.0) else {
                continue;
            };
            let tab = groups.contains("tablist") && roles.contains("tab");
            let radio = groups.contains("radiogroup") && roles.contains("radio");
            let menu = groups.contains("menu");
            if handles_keys && (tab || radio || menu) {
                authored.insert(parent.0);
            }
            openers.extend(keeps(parent.0).then_some(id as u32));
            if tab && changing
                || radio
                || groups.contains("toolbar") && indexed
                || menu && (changing || !seen_menus.insert(parent.0) || opening.contains(&parent.0))
            {
                roving.insert(parent.0);
            }
            if groups.len() == 1 {
                break;
            }
        }
    }
    let mut script = None;
    for (id, groups) in lists {
        if authored.contains(&id) {
            continue;
        }
        if roving.contains(&id) {
            script = Some(Script::Roving);
            break;
        }
        if groups.contains("tablist") {
            script = Some(if authored.is_empty() {
                Script::Tabs
            } else {
                Script::Guarded
            });
        }
    }
    match script {
        None => authored.clear(),
        Some(Script::Roving) => authored.append(&mut openers),
        Some(_) => {}
    }
    Selection { script, authored }
}

pub(crate) fn emit(html: &mut Vec<u8>, root: Option<&str>, script: Script) {
    let keys = install(script, root.is_some());
    if root.is_none() {
        let end = "<script></script>".len() + crate::output::DOCUMENT_END.len();
        html.reserve_exact(keys.len() + end);
    }
    html.extend_from_slice(b"<script>");
    if let Some(root) = root {
        // A script inside a shadow tree has no currentScript.
        html.extend_from_slice(b"(()=>{const h=document.getElementById(");
        html.extend_from_slice(crate::resource::quote(root).as_bytes());
        html.extend_from_slice(b");const r=document.currentScript?h:h?.shadowRoot;if(!r||h.hasAttribute('data-exact-tabs'))return;h.setAttribute('data-exact-tabs','');");
    }
    html.extend_from_slice(keys.as_bytes());
    if root.is_some() {
        html.extend_from_slice(b"})();");
    }
    html.extend_from_slice(b"</script>");
}

// The web projects only focusable button and link members. Plain toolbars
// keep authored keys. An explicit index identifies their roving buttons.
fn rules() -> String {
    let mut rules = serde_json::json!({"toolbar": {"selector": "[tabindex]"}});
    for row in ROLE_KEYS {
        let mut selectors = row.member_tags.join(",");
        if selectors.is_empty() {
            selectors =
                crate::resource::comma(row.member_roles.iter().map(|r| format!("[role={r}]")));
        }
        let axis = match row.axis {
            RoleAxis::Both => "both",
            RoleAxis::Horizontal => "horizontal",
            RoleAxis::Vertical => "vertical",
        };
        rules[row.role] = serde_json::json!({
            "selector": selectors, "direct": !row.descendants, "axis": axis,
            "orient": row.orientation, "press": row.press,
        });
    }
    rules.to_string()
}

fn install(script: Script, fragment: bool) -> String {
    let root = if fragment { "r" } else { "document" };
    let roving = script == Script::Roving;
    let mut out = String::new();
    if roving {
        out = format!("(()=>{{const root={root},rules={};", rules());
        out.extend(include_str!("tab-recovery.js").lines().map(str::trim));
    }
    let keys = select_template(include_str!("tab-keys.js"), "fragment", fragment);
    let keys = select_template(&keys, "guarded", script != Script::Tabs);
    let keys = select_template(&keys, "roving", roving);
    out.extend(keys.lines().map(str::trim));
    out.push_if(roving, "})();");
    out
}

pub(crate) fn idempotent_inline_install(script: Script) -> String {
    format!(
        "if(!r._exactTabs){{r._exactTabs=1;{}}}",
        install(script, false)
    )
}

#[cfg(test)]
#[path = "tab_keys_tests.rs"]
mod tests;
