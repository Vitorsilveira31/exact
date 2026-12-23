//! Build-time selection of the optional browser role keys (LLP 1172.011 E6).
use crate::events::Template;
use crate::{expr, plan::Plan, projection::props, routes::select_template};
use exact_kernel_style::{NodeType, PropId, RoleAxis, ROLE_KEYS};
use std::collections::{BTreeMap, BTreeSet};

#[derive(Clone, Debug, Default, PartialEq, Eq, Hash)]
pub(crate) struct Selection {
    pub(crate) script: Option<Script>,
    pub(crate) authored: BTreeSet<u32>,
    guarded_openers: BTreeSet<u32>,
}

impl Selection {
    pub(crate) fn menus(&self) -> bool {
        self.script == Some(Script::Menus)
    }

    // An arrow's held click opens its menu on that arrow's item. Later arrows find the menu
    // open and only tell which end takes the focus.
    pub(crate) fn replay_arrow(&self) -> &'static str {
        crate::control_emission::pick(self.menus(), "if(e._exactArrow)e._exactArrow();else ")
    }

    pub(crate) fn marker(&self, site: u32) -> Option<&'static str> {
        if self.authored.contains(&site) {
            Some("data-exact-key")
        } else if self.menus() && self.guarded_openers.contains(&site) {
            Some("data-exact-keyup")
        } else {
            None
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub(crate) enum Script {
    Tabs,
    Guarded,
    Roving,
    Menus,
}

pub(crate) fn select(plan: &Plan) -> Selection {
    select_arms(plan, plan.facts.route_arms.clone().unwrap_or_default())
}

// Match opens() in tab-recovery.js. A bound action or target may change on a later turn.
fn opens_menu(plan: &Plan, site: usize, menus: &BTreeSet<u32>) -> bool {
    let value = |prop| props::direct(plan, site, prop);
    let target = if props::has_prop(plan, site, PropId::Commandfor) {
        let Some(command) = props::binding(plan, site, PropId::Command) else {
            return false;
        };
        if crate::plan::literal_string(plan, command.expr).is_some_and(|c| {
            !c.eq_ignore_ascii_case("show-popover") && !c.eq_ignore_ascii_case("toggle-popover")
        }) {
            return false;
        }
        PropId::Commandfor
    } else {
        if value(PropId::Popovertargetaction).is_some_and(|a| a.eq_ignore_ascii_case("hide")) {
            return false;
        }
        PropId::Popovertarget
    };
    value(target)
        .and_then(|name| props::idref::target_site(plan, Some(site), name).ok())
        .is_none_or(|id| menus.contains(&(id as u32)))
}

pub(crate) fn select_arms(plan: &Plan, mut arms: BTreeMap<u32, usize>) -> Selection {
    if !crate::plan::has_prop(plan.bindings.iter(), PropId::AccessibilityRole) {
        return Selection::default();
    }
    let mut lists = BTreeMap::new();
    let mut members = Vec::new();
    let mut keyup_sites = BTreeSet::new();
    let mut authored = BTreeSet::new();
    for &(id, arm) in expr::constant_guards(plan) {
        arms.entry(id).or_insert(arm);
    }
    let mut guarded = plan.unselected();
    guarded.facts.route_arms = (!arms.is_empty()).then_some(arms);
    // Passes on each text that a binding can have, and tells whether it found all of them.
    let texts = |code, arm, each: &mut dyn FnMut(&str)| {
        let mut scope = crate::expr::Scope::at_arm(&guarded, arm);
        scope.finite_items = true;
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
        let mut handles_keys = false;
        let mut keyup = false;
        for handler in node.handlers.iter() {
            if let Ok(row) = crate::active::events::admit(plan.handler(handler).event) {
                handles_keys |= matches!(row.dom, "keydown" | "keyup" | "keypress");
                keyup |= row.dom == "keyup";
            }
        }
        if keyup && (button || roles.contains("toolbar")) {
            keyup_sites.insert(id as u32);
        }
        if roles
            .iter()
            .any(|r| r == "toolbar" || ROLE_KEYS.iter().any(|k| k.role == r))
        {
            if handles_keys && !roles.contains("toolbar") {
                authored.insert(id as u32);
            }
            lists.insert(id as u32, roles);
        } else if button {
            members.push((id, roles, handles_keys));
        }
    }
    let mut roving = BTreeSet::new();
    let mut guarded_openers = BTreeSet::new();
    // A single fixed menu item has no arrow destination. An automatic popover still takes focus.
    let mut seen_menus = BTreeSet::new();
    for (id, roles, handles_keys) in members {
        let has = |prop| props::has_prop(plan, id, prop);
        let indexed = has(PropId::TabIndex);
        let mut changing = indexed || has(PropId::Disabled) || has(PropId::AccessibilityDisabled);
        let site = exact_plan::NodesId(id as u32);
        // A toolbar can hear keyup through a nested group. Only the nearest group owns the stop.
        if !keyup_sites.is_empty()
            && (has(PropId::Popovertarget) || has(PropId::Commandfor))
            && crate::mode::ancestry(plan, Some(site)).any(|p| keyup_sites.contains(&p.0))
        {
            guarded_openers.insert(site.0);
        }
        let mut node = plan.node(site);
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
            let several = menu && !seen_menus.insert(parent.0);
            if (tab || menu) && changing
                || radio
                || groups.contains("toolbar") && indexed
                || several
            {
                roving.insert(parent.0);
            }
            if groups.len() == 1 {
                break;
            }
        }
    }
    let automatic = |&id: &u32| {
        props::binding(plan, id as usize, PropId::Popover).is_some_and(|binding| {
            let arm = plan.node(exact_plan::NodesId(id)).arm;
            let mut can_open = false;
            let complete = texts(binding.expr, arm, &mut |value| {
                can_open |= value.is_empty() || value.eq_ignore_ascii_case("auto");
            });
            can_open || !complete
        })
    };
    seen_menus.retain(|id| !authored.contains(id) && automatic(id));
    let script = if !seen_menus.is_empty() {
        guarded_openers.retain(|&site| opens_menu(plan, site as usize, &seen_menus));
        Script::Menus
    } else if !roving.is_subset(&authored) {
        Script::Roving
    } else if lists
        .iter()
        .any(|(id, roles)| roles.contains("tablist") && !authored.contains(id))
    {
        if authored.is_empty() {
            Script::Tabs
        } else {
            Script::Guarded
        }
    } else {
        return Selection::default();
    };
    Selection {
        script: Some(script),
        authored,
        guarded_openers,
    }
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
        if let Some(props::Disposition::Attribute(name, ..)) = row.tab_entry.map(props::disposition)
        {
            rules[row.role]["entry"] = name.into();
        }
    }
    rules.to_string()
}

fn install(script: Script, fragment: bool) -> String {
    let root = if fragment { "r" } else { "document" };
    let menus = script == Script::Menus;
    let roving = menus || script == Script::Roving;
    let mut out = String::new();
    if roving {
        out = format!("(()=>{{const root={root},rules={};", rules());
        let recovery = select_template(include_str!("tab-recovery.js"), "menus", menus);
        out.extend(recovery.lines().map(str::trim));
    }
    let keys = select_template(include_str!("tab-keys.js"), "fragment", fragment);
    let keys = select_template(&keys, "guarded", script != Script::Tabs);
    let keys = select_template(&keys, "menus", menus);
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
