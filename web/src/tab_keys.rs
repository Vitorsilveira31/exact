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
    keyed_openers: BTreeSet<u32>,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub(crate) enum Keys {
    Tabs,
    Guarded,
    Roving,
    Menus,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub(crate) struct Script {
    pub(crate) keys: Option<Keys>,
    /// Close an automatic menu popover when Tab leaves it.
    pub(crate) menu: bool,
}

impl Selection {
    // A split route can share its listener with a sibling that needs arrow keys.
    pub(crate) fn for_script(&self, script: Option<Script>) -> Self {
        if script.and_then(|s| s.keys).is_none() {
            return Self {
                script: self.script,
                ..Self::default()
            };
        }
        self.clone()
    }

    pub(crate) fn menus(&self) -> bool {
        self.script.and_then(|s| s.keys) == Some(Keys::Menus)
    }

    // An arrow's held click opens its menu on that arrow's item. Later arrows find the menu
    // open and only tell which end takes the focus.
    pub(crate) fn replay_arrow(&self) -> &'static str {
        crate::control_emission::pick(self.menus(), "if(e._exactArrow)e._exactArrow();else ")
    }

    pub(crate) fn marker(&self, site: u32) -> Option<(&'static str, &'static str)> {
        if self.authored.contains(&site) {
            Some(("data-exact-key", ""))
        } else if self.menus() && self.guarded_openers.contains(&site) {
            Some(("data-exact-keyup", ""))
        } else if self.menus() && self.keyed_openers.contains(&site) {
            // The menu around it leaves it the arrows. They still enter the menu that it opens.
            Some(("data-exact-key", "open"))
        } else {
            None
        }
    }
}

pub(crate) fn select(plan: &Plan) -> Selection {
    let all = select_arms(plan, plan.facts.route_arms.clone().unwrap_or_default());
    all.for_script(all.script)
}

// The property that names what the button opens. Match opens() in tab-recovery.js. A bound
// action may change on a later turn.
fn opens(plan: &Plan, site: usize) -> Option<PropId> {
    if props::has_prop(plan, site, PropId::Commandfor) {
        let command = props::binding(plan, site, PropId::Command)?;
        let shows = crate::plan::literal_string(plan, command.expr).is_none_or(|c| {
            c.eq_ignore_ascii_case("show-popover") || c.eq_ignore_ascii_case("toggle-popover")
        });
        return shows.then_some(PropId::Commandfor);
    }
    let action = props::direct(plan, site, PropId::Popovertargetaction);
    let hides = action.is_some_and(|a| a.eq_ignore_ascii_case("hide"));
    (!hides && props::has_prop(plan, site, PropId::Popovertarget)).then_some(PropId::Popovertarget)
}

// A bound target may change on a later turn too.
fn opens_menu(plan: &Plan, site: usize, menus: &BTreeSet<u32>) -> bool {
    opens(plan, site).is_some_and(|target| {
        props::direct(plan, site, target)
            .and_then(|name| props::idref::target_site(plan, Some(site), name).ok())
            .is_none_or(|id| menus.contains(&(id as u32)))
    })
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
        let focusable = button
            || node.node_type == NodeType::TextInput as u8
            || node.node_type == NodeType::Text as u8 && props::has_prop(plan, id, PropId::Href);
        if (role.is_none() && !focusable)
            || !crate::regions::included(&guarded, node.parent, node.arm)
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
        } else if focusable {
            members.push((id, roles, handles_keys, button));
        }
    }
    let mut roving = BTreeSet::new();
    let mut guarded_openers = BTreeSet::new();
    let mut held = BTreeSet::new();
    let mut lone = BTreeSet::new();
    let mut keyed_openers = BTreeSet::new();
    // A shared component can hold the items of any menu.
    let shared = !plan.component_uses.is_empty();
    // A single fixed menu item has no arrow destination.
    let mut seen_menus = BTreeSet::new();
    for (id, roles, handles_keys, button) in members {
        // The nearest group owns the arrow keys. Every menu around it holds the focus.
        let mut owned = !button;
        let has = |prop| props::has_prop(plan, id, prop);
        let indexed = has(PropId::TabIndex);
        let mut changing = indexed || has(PropId::Disabled) || has(PropId::AccessibilityDisabled);
        let site = exact_plan::NodesId(id as u32);
        let opener = opens(plan, id).is_some();
        // A toolbar can hear keyup through a nested group. Only the nearest group owns the stop.
        if !keyup_sites.is_empty()
            && opener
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
            held.insert(parent.0);
            if owned {
                continue;
            }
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
            owned = groups.len() == 1;
        }
        if shared && handles_keys && !owned {
            // The keydown action of a button that opens a menu can cancel the key itself.
            if opener && !keyup_sites.contains(&site.0) {
                keyed_openers.insert(site.0);
            } else {
                lone.insert(site.0);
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
    let mut automatic_menus: BTreeSet<_> = lists
        .iter()
        .filter_map(|(id, roles)| {
            (roles.contains("menu") && (shared || held.contains(id)) && automatic(id))
                .then_some(*id)
        })
        .collect();
    let menu = !automatic_menus.is_empty();
    automatic_menus.retain(|id| !authored.contains(id) && (shared || seen_menus.contains(id)));
    let keys = if !automatic_menus.is_empty() {
        guarded_openers.retain(|&site| opens_menu(plan, site as usize, &automatic_menus));
        if shared {
            // The plan keeps a shared button apart from the toolbar or menu around its use. Mark
            // the toolbar, which the script finds from the button. Mark the item, which the
            // script finds from its menu.
            guarded_openers.append(&mut keyup_sites);
            authored.append(&mut lone);
        }
        Some(Keys::Menus)
    } else if !roving.is_subset(&authored) {
        Some(Keys::Roving)
    } else if lists
        .iter()
        .any(|(id, roles)| roles.contains("tablist") && !authored.contains(id))
    {
        Some(if authored.is_empty() {
            Keys::Tabs
        } else {
            Keys::Guarded
        })
    } else {
        None
    };
    let script = (keys.is_some() || menu).then_some(Script { keys, menu });
    Selection {
        script,
        authored,
        guarded_openers,
        keyed_openers,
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
    let mut out = String::new();
    if script.menu {
        // The browser moves focus once the key's dispatch is over, when the event has no phase.
        // Alt+Tab switches windows, where the focus goes nowhere, but reaches buttons in Safari.
        // The lowest menu between the popover that lost focus and the one that gained it closes.
        out.push_str("(root=>{");
        out.extend(include_str!("menu-tab.js").lines().map(str::trim));
        out.push_str(&format!("}})({root});"));
    }
    let Some(selected) = script.keys else {
        return out;
    };
    let menus = selected == Keys::Menus;
    let roving = menus || selected == Keys::Roving;
    if roving {
        out.push_str(&format!("(()=>{{const root={root},rules={};", rules()));
        let recovery = select_template(include_str!("tab-recovery.js"), "menus", menus);
        out.extend(recovery.lines().map(str::trim));
    }
    let keys = select_template(include_str!("tab-keys.js"), "fragment", fragment);
    let keys = select_template(&keys, "menus", menus);
    let keys = select_template(&keys, "roving", roving);
    let keys = select_template(&keys, "guarded", selected != Keys::Tabs);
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
