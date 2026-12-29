//! Native scene readers consume the same published properties as the other hosts.
use super::publication::{insert, side};
use exact_core::{
    scene_delta::{columns::Value, Properties, ReaderProjection, StringProperty, Text, TextNode},
    scene_names::{HostRow, NodeNumbers, PublishedRows},
    style_ir::{ComputedStyle, StyleValue},
};
use exact_core_plan::{
    native_tables::NativeTables, paint::PaintInputs, presentation::Presentation, Site,
};
use exact_plan::{EventKind, Plan};
use exact_scene::{
    Chrome, ChromeItem, ContextMenu, FieldHints, Kind, RouteSource, Sides, Snapshot,
};
use exact_schema::{
    bars::{fact, header_bar, Bar, Tree},
    NodeType, PropId,
};
use std::collections::{BTreeMap, BTreeSet};

#[cfg(exact_field_decorations)]
pub(super) mod decorations;

#[cfg(exact_invokers)]
mod details;
mod navigation;
mod transfer;

pub(super) use crate::transfer::local_drop;
pub(super) use navigation::{with_bar, NavUpdate, Navigation};
pub(super) use transfer::{publish_drag_offer, publish_drop};

pub(super) const TITLE_EDITOR: bool = cfg!(any(not(exact_core_product), exact_title_editor));
pub(super) const TITLE_FIELD_FLAG: u32 = 1 << 25;

pub(super) fn modal_target(
    rows: &exact_scene::Rows<exact_scene::Invocation>,
    node: u32,
) -> Option<u32> {
    let (inv, _) = rows.get(&u64::from(node))?;
    (inv.command == exact_scene::dialog_command(exact_scene::DialogAction::ShowModal))
        .then_some(inv.target)
}

pub(super) use crate::bar::search_control;

fn is_return_default(props: &Properties) -> bool {
    props.carried().is_some_and(
        |c| matches!(c.get(PropId::ReturnPresses as u16), Some(Value::Str(s)) if *s == "default"),
    )
}

pub(super) fn content_scroll_bar(bar: &Chrome) -> Option<bool> {
    (bar.bar != Bar::Hidden as u32 && bar.scroll != 0).then_some(bar.mode == 2)
}

type NamedNodes = BTreeMap<String, BTreeSet<u32>>;

fn remove_named_node(names: &mut NamedNodes, name: Option<String>, node: u32) {
    let Some(name) = name else { return };
    if let Some(nodes) = names.get_mut(&name) {
        nodes.remove(&node);
        if nodes.is_empty() {
            names.remove(&name);
        }
    }
}

/// Native dialog rows depend on the whole subtree, including text changed by an edit.
pub(super) fn needs_dialogs(plan: &Plan) -> bool {
    exact_core_plan::needs_dialogs(plan)
        || cfg!(exact_invokers)
            && (exact_core_plan::access_actions(plan) || exact_core_plan::access_details(plan))
}

/// The dialog facts a node contributes: whether it is a dialog's root, its id where an
/// authored close command can name it, and its authored part columns.
#[derive(Clone)]
pub(super) struct DialogEntry {
    root: Option<DialogRoot>,
    id: Option<String>,
    part: Option<(Properties, bool)>,
    #[cfg(exact_popover_anchor)]
    names: Option<anchors::Names>,
}

/// The dialogs a projection holds, kept by node so a revision updates the rows it changes.
#[derive(Clone, Default)]
pub(super) struct Dialogs {
    #[cfg(test)]
    pub refuse_rebuild: bool,
    roots: BTreeMap<u32, DialogRoot>,
    ids: BTreeMap<u32, String>,
    targets: NamedNodes,
    parts: BTreeMap<u32, (Properties, bool)>,
    /// The elements that offer a list as their details, by the id of the list.
    #[cfg(exact_invokers)]
    offers: NamedNodes,
    #[cfg(exact_popover_anchor)]
    names: BTreeMap<u32, anchors::Names>,
}

#[cfg(exact_invokers)]
fn offered_lists(props: &Properties) -> Vec<String> {
    let columns = props.carried();
    let ids = columns
        .as_ref()
        .and_then(|c| c.get(PropId::AccessibilityDetails as u16));
    let Some(Value::Str(ids)) = ids else {
        return Vec::new();
    };
    ids.with_str(|ids| ids.split_ascii_whitespace().map(String::from).collect())
}

#[derive(Clone, PartialEq)]
struct DialogRoot {
    id: Option<Text>,
    label: Option<String>,
    kind: u32,
    accepts_modal: bool,
    closes: u32,
    detents: String,
    grabber: u32,
    #[cfg(exact_apple_backdrop)]
    backdrop: Option<exact_core_plan::backdrops::Backdrop>,
    #[cfg(exact_popover_side)]
    side: u32,
    popover: bool,
}

#[cfg(exact_popover_anchor)]
use crate::anchors;
#[path = "native_menus.rs"]
mod menus;
use menus::POPOVER_ERR;

// These hosts present the authored subtree and need an invocation even for a hide-only button.
const HOST_POPOVERS: bool = cfg!(any(exact_host_appkit, exact_android_canvas));
pub(super) const UIKIT_BAR_MENUS: bool =
    !HOST_POPOVERS && cfg!(any(not(exact_core_product), exact_bar_menus));

/// The mode of a popover: `manual` (0), `hint` (1) or `auto` (2).
fn popover_mode(popover: Option<&Value>) -> u32 {
    let mode = |s: &str| match s {
        s if s.is_empty() || s.eq_ignore_ascii_case("auto") => 2,
        s => u32::from(s.eq_ignore_ascii_case("hint")),
    };
    match popover {
        Some(Value::Str(words)) => words.with_str(mode),
        _ => 0,
    }
}

fn popover_default_closedby(popover: Option<&Value>) -> u32 {
    2 * u32::from(popover_mode(popover) != 0)
}

#[cfg(any(exact_popovers, all(exact_android_canvas, not(exact_core_product))))]
impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    super::CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub fn inherit_modal_panels(&mut self, shown: &Snapshot) {
        self.view.scene.inherit_modal_panels(shown);
        self.view.covered.clear();
    }

    /// The mode that `popover` has now, as [`popover_mode`] counts it.
    pub fn popover_mode(&self, node: u32) -> u32 {
        let props = self.session.as_ref().and_then(|session| {
            let reader = session.reader();
            let slot = self.view.numbers.resolve(&reader, node)?;
            reader.get(slot)?.properties.carried()
        });
        props.map_or(0, |props| popover_mode(props.get(PropId::Popover as u16)))
    }

    /// On the Android canvas, the scene carries the modal policy. Only a popover opening uses HTML mode defaults.
    pub fn popover_closedby(&self, row: &exact_scene::Dialog) -> u32 {
        // An edit that sends no revision leaves the projection's facts behind.
        let props = self.session.as_ref().and_then(|session| {
            let reader = session.reader();
            let slot = self.view.numbers.resolve(&reader, row.node)?;
            reader.get(slot)?.properties.carried()
        });
        let Some(props) = props else {
            return row.closedby;
        };
        if props.get(PropId::Closedby as u16).is_some() {
            return row.closedby;
        }
        popover_default_closedby(props.get(PropId::Popover as u16))
    }

    /// The area of a popover with a `position-area` or a `position-anchor`, as [`anchors::area`]
    /// writes it.
    #[cfg(all(exact_android_canvas, exact_popover_anchor))]
    pub fn popover_area(&self, popover: u32) -> Option<u32> {
        use exact_core_plan::{node_bindings, BindingKey as _};
        let session = self.session.as_ref()?;
        let (core, reader) = (session.core(), session.reader());
        let slot = self.view.numbers.resolve(&reader, popover)?;
        let columns = reader.get(slot)?.properties.carried()?;
        let (_, site) = self.view.sites.site(core, slot)?;
        let declaration = self.plan.node(exact_plan::NodesId(site.declaration));
        let area = node_bindings(&self.plan, &declaration)
            .find(|b| b.is_style(exact_schema::StyleId::PositionArea));
        let area = area.and_then(|b| b.direct_text(&self.plan));
        let area = area.filter(|&words| words != "none");
        if area.is_none() {
            columns.get(PropId::PositionAnchor as u16)?;
        }
        let root = core::iter::successors(Some(slot), |&s| core.layout_output(s)?.parent).last()?;
        let rtl = core
            .computed_style(root)
            .is_some_and(|s| s.direction == exact_core_plan::Direction::Rtl);
        Some(anchors::area(
            area.unwrap_or("block-end span-inline-end"),
            rtl,
        ))
    }
}

impl<const SELECT: u32> super::publication::Sites<SELECT> {
    pub(super) fn dialog_entry(
        &self,
        _core: &exact_core_plan::paint::Reader<'_>,
        host: &HostRow,
        site: Site,
    ) -> Result<DialogEntry, String> {
        let links = self.native.copied();
        let props = &host.row.properties;
        let alert = props
            .string(StringProperty::RoleTokens)
            .is_some_and(|s| s.with_str(exact_core_plan::native_tables::is_alertdialog_role));
        let columns = props.carried();
        let prop = |id: PropId| columns.as_ref()?.get(id as u16);
        let popover = prop(PropId::Popover);
        let has_popover = popover.is_some();
        let dialog = props
            .string(StringProperty::SemanticTag)
            .is_some_and(|s| s == "dialog");
        #[cfg(exact_invokers)]
        let invokers = self.invokers;
        #[cfg(not(exact_invokers))]
        let invokers = false;
        let mut entry = DialogEntry {
            root: None,
            id: None,
            part: None,
            #[cfg(exact_popover_anchor)]
            names: columns.as_deref().and_then(anchors::names),
        };
        if alert || dialog || has_popover {
            let label = props
                .owned(StringProperty::Label)
                .map_err(|e| format!("{e:?}"))?;
            let (mut closes, detents, grabber) = links
                .and_then(|l| l.dialog)
                .map_or_else(|| Ok((1, String::new(), 0)), |read| read(props))?;
            let kind = if alert {
                if closes == 2 {
                    2
                } else {
                    0
                }
            } else if has_popover {
                if prop(PropId::Closedby).is_none() {
                    if !cfg!(exact_android_canvas) {
                        closes = popover_default_closedby(popover);
                    } else if matches!(popover, Some(Value::Str(mode)) if *mode == "auto") {
                        closes = 2;
                    }
                }
                3
            } else {
                1
            };
            entry.root = Some(DialogRoot {
                id: props.string(StringProperty::Id),
                label,
                kind,
                accepts_modal: exact_core::DialogTarget::Modal.accepts(dialog, alert, has_popover),
                closes,
                detents,
                grabber,
                #[cfg(exact_apple_backdrop)]
                backdrop: match prop(PropId::Dataset) {
                    Some(Value::Str(data)) if kind == 1 => {
                        data.with_str(|s| exact_core_plan::backdrops::backdrop(&self.plan, s))
                    }
                    _ => None,
                },
                #[cfg(exact_popover_side)]
                side: if kind == 3 {
                    _core
                        .paint(site.declaration, &host.row, [0.; 2])
                        .map_or(0, |paint| paint.popover_side)
                } else {
                    0
                },
                popover: has_popover,
            });
        }
        if links.is_some_and(|l| l.dialog_part.is_some())
            || invokers
            || has_popover
            || prop(PropId::ContextPopover).is_some()
        {
            entry.id = props
                .owned(StringProperty::Id)
                .map_err(|e| format!("{e:?}"))?;
            if columns.is_some() {
                entry.part = Some((props.clone(), site.press));
            }
        }
        Ok(entry)
    }
}

impl Dialogs {
    /// The node's held facts replaced by its entry.
    pub fn apply(&mut self, node: u32, entry: DialogEntry) {
        self.remove(node);
        if let Some(root) = entry.root {
            self.roots.insert(node, root);
        }
        if let Some(id) = entry.id {
            self.targets.entry(id.clone()).or_default().insert(node);
            self.ids.insert(node, id);
        }
        if let Some(part) = entry.part {
            #[cfg(exact_invokers)]
            for id in offered_lists(&part.0) {
                self.offers.entry(id).or_default().insert(node);
            }
            self.parts.insert(node, part);
        }
        #[cfg(exact_popover_anchor)]
        if let Some(names) = entry.names {
            self.names.insert(node, names);
        }
    }

    #[cfg(all(exact_invokers, not(exact_core_no_std)))]
    pub(super) fn invoker(&self, node: u32) -> Option<()> {
        let c = self.parts.get(&node)?.0.carried()?;
        c.get(PropId::Commandfor as u16)
            .or_else(|| c.get(PropId::Popovertarget as u16))?;
        Some(())
    }

    // Invokers resolve the first match in tree order within a scope.
    #[cfg(exact_invokers)]
    pub fn repeated_ids(&self) -> bool {
        self.ids.len() != self.targets.len()
    }

    pub fn touches_dialog_binding(&self, node: u32, update: Option<&TextNode>) -> bool {
        // When several nodes share an id, a reorder can change the first match.
        let same_target = match update.and_then(|row| row.properties.string(StringProperty::Id)) {
            Some(id) => id.with_str(|name| {
                self.targets
                    .get(name)
                    .is_some_and(|nodes| nodes.len() == 1 && nodes.contains(&node))
            }),
            None => !self.ids.contains_key(&node),
        };
        !same_target
            || self.roots.contains_key(&node)
            || self
                .parts
                .get(&node)
                .is_some_and(|(p, _)| has_dialog_prop(p))
    }

    pub fn in_dialog(&self, scene: &Snapshot, node: u32) -> bool {
        core::iter::successors(Some(node), |&x| scene.parent(x))
            .any(|x| self.roots.contains_key(&x))
    }

    /// Whether an element offers a list around `node` as its details.
    #[cfg(exact_invokers)]
    fn in_details(&self, scene: &Snapshot, node: u32) -> bool {
        !self.offers.is_empty()
            && core::iter::successors(Some(node), |&x| scene.parent(x))
                .filter_map(|x| self.ids.get(&x))
                .any(|id| self.offers.contains_key(id))
    }

    pub fn remove(&mut self, node: u32) {
        self.roots.remove(&node);
        let _part = self.parts.remove(&node);
        #[cfg(exact_invokers)]
        for id in _part.iter().flat_map(|(props, _)| offered_lists(props)) {
            remove_named_node(&mut self.offers, Some(id), node);
        }
        #[cfg(exact_popover_anchor)]
        self.names.remove(&node);
        remove_named_node(&mut self.targets, self.ids.remove(&node), node);
    }

    fn context_menu(&self, node: u32, props: &Properties) -> Option<ContextMenu> {
        let columns = props.carried()?;
        let Value::Str(id) = columns.get(PropId::ContextPopover as u16)? else {
            return None;
        };
        let target = id.with_str(|id| self.targets.get(id)?.first().copied())?;
        Some(ContextMenu::new(node, target, 0))
    }

    // An alert's direct checkbox publishes its state on the control alone.
    fn suppression_checkbox(&self, scene: &Snapshot, node: u32) -> bool {
        scene
            .item(node)
            .is_some_and(|i| i.node.kind == Kind::Checkbox as u32)
            && scene
                .parent(node)
                .and_then(|p| self.roots.get(&p))
                .is_some_and(|r| r.kind == 0)
    }

    /// The direction of the root decides the inline side of every popover.
    fn turns(&self, _scene: &Snapshot, _node: u32) -> bool {
        #[cfg(exact_popover_side)]
        return _scene.parent(_node).is_none() && self.roots.values().any(|r| r.side > 4);
        #[cfg(not(exact_popover_side))]
        false
    }

    /// A dialog's title and actions can depend on any other descendant.
    /// A changed id can retarget a command or menu outside the delta.
    pub fn independent(&self, scene: &Snapshot, node: u32, next: Option<&DialogEntry>) -> bool {
        if self.turns(scene, node) {
            return false;
        }
        // A term can enter or leave a list whose own facts stay the same.
        #[cfg(exact_invokers)]
        if self.in_details(scene, node) {
            return false;
        }
        // A named box can enter or leave far from the popover it places.
        #[cfg(exact_popover_anchor)]
        if self.names.get(&node) != next.and_then(|e| e.names.as_ref()) {
            return false;
        }
        if UIKIT_BAR_MENUS
            && next
                .and_then(|e| e.part.as_ref())
                .and_then(|(p, _)| menus::context_id(p))
                .is_some_and(|id| {
                    self.parts
                        .get(&node)
                        .and_then(|(p, _)| menus::context_id(p))
                        != Some(id)
                })
        {
            return false;
        }
        if self.ids.get(&node) != next.and_then(|e| e.id.as_ref())
            || next.is_some_and(|e| e.root.is_some())
            || self.in_dialog(scene, node)
                && (next.is_none() || !self.suppression_checkbox(scene, node))
        {
            return false;
        }
        !next
            .and_then(|e| e.part.as_ref())
            .and_then(|(props, _)| props.carried())
            .is_some_and(|cols| {
                [
                    PropId::Commandfor,
                    PropId::Command,
                    PropId::Popovertarget,
                    #[cfg(exact_invokers)]
                    PropId::AccessibilityActions,
                    #[cfg(exact_invokers)]
                    PropId::AccessibilityDetails,
                    #[cfg(exact_interest)]
                    PropId::Interestfor,
                ]
                .iter()
                .any(|p| cols.get(*p as u16).is_some())
            })
    }

    /// A layout update may keep a dialog's derived rows when the node still
    /// contributes the same facts. Nested presentations take the full walk.
    pub fn keeps_dialog(&self, scene: &Snapshot, node: u32, next: &DialogEntry) -> bool {
        cfg!(exact_host_appkit)
            && !self.turns(scene, node)
            && self.roots.get(&node) == next.root.as_ref()
            && self.ids.get(&node) == next.id.as_ref()
            && self.parts.get(&node) == next.part.as_ref()
            && core::iter::successors(Some(node), |&x| scene.parent(x))
                .filter(|x| self.roots.contains_key(x))
                .nth(1)
                .is_none()
    }

    pub fn menu_for(
        &self,
        scene: &Snapshot,
        node: u32,
        entry: &DialogEntry,
    ) -> Option<ContextMenu> {
        if UIKIT_BAR_MENUS {
            let props = &entry.part.as_ref()?.0;
            menus::context_id(props)?;
            let mut menu = scene.row::<ContextMenu>(node)?.0;
            menu.menu_order = menus::menu_order(props);
            return Some(menu);
        }
        self.context_menu(node, &entry.part.as_ref()?.0)
    }

    /// The dialog, part, context-menu, and command invocation rows, replacing those the tables held.
    pub fn publish(
        &self,
        tables: &mut exact_scene::Tables,
        links: Option<NativeTables>,
        numbers: &NodeNumbers,
        rows: &PublishedRows,
        reader: &ReaderProjection,
        _core: &exact_core::CoreSession,
    ) -> Result<(), String> {
        use exact_core_plan::native_tables::{is_popover_command, uikit_admits_popover_close};
        #[cfg(exact_invokers)]
        use exact_scene::{AccessActions, AccessDetails};
        use exact_scene::{Dialog, DialogPart, Invocation};
        #[cfg(test)]
        assert!(!self.refuse_rebuild, "rebuilt unrelated dialogs");
        tables.sides.dialogs.clear();
        tables.sides.dialogparts.clear();
        tables.sides.invocations.clear();
        tables.sides.context_menus.clear();
        tables.sides.access_actions.clear();
        tables.sides.access_details.clear();
        // The projection has already placed every row, including rows shifted by splices.
        let item_at = |node| {
            numbers
                .id(node)
                .and_then(|id| rows.index(id))
                .and_then(|at| tables.items.get(at))
                .filter(|item| item.node.node == node)
                .ok_or_else(|| format!("dialog node {node} has no matching published row"))
        };
        let menus = if HOST_POPOVERS {
            menus::Menus::default()
        } else {
            self.menus(reader, &tables.sides, item_at)?
        };
        #[cfg(exact_invokers)]
        use exact_core_plan::native_tables::invocation_scope;
        #[cfg(exact_invokers)]
        let scope = |node| {
            let slot = numbers.id(node);
            slot.map_or_else(Vec::new, |slot| invocation_scope(_core, slot))
        };
        #[cfg(exact_invokers)]
        let find = {
            let scopes = std::cell::RefCell::new(BTreeMap::new());
            move |node, id: &str| {
                let slot = numbers.id(node)?;
                let (name, nodes) = self.targets.get_key_value(id)?;
                if nodes.len() == 1 {
                    let target = *nodes.first()?;
                    return numbers.id(target).map(|_| target);
                }
                // Only a repeated id needs the first match in each list scope.
                let mut scopes = scopes.borrow_mut();
                let named = scopes.entry(name).or_insert_with(|| {
                    let mut matches = BTreeMap::new();
                    for &node in nodes {
                        let Some(slot) = numbers.id(node) else {
                            continue;
                        };
                        let candidate = (rows.index(slot), node);
                        for key in [Vec::new(), invocation_scope(_core, slot)] {
                            let first = matches.entry(key).or_insert(candidate);
                            *first = candidate.min(*first);
                        }
                    }
                    matches
                });
                let path = invocation_scope(_core, slot);
                let (_, target) = (0..=path.len()).rev().find_map(|i| named.get(&path[..i]))?;
                Some(*target)
            }
        };
        #[cfg(exact_invokers)]
        let resolve = |node, name: &Text, popover: bool| {
            let target = name.with_str(|id| find(node, id))?;
            let root = self.roots.get(&target)?;
            let valid = (popover && root.popover) || (!popover && root.accepts_modal);
            valid.then_some(target)
        };
        let popover_target_cmd = |props: &Properties, _node: u32| -> Option<(u32, &'static str)> {
            let columns = props.carried()?;
            if columns.get(PropId::Commandfor as u16).is_some() {
                return None;
            }
            let Value::Str(target_name) = columns.get(PropId::Popovertarget as u16)? else {
                return None;
            };
            #[cfg(exact_invokers)]
            let target = resolve(_node, target_name, true)?;
            #[cfg(not(exact_invokers))]
            let target = target_name.with_str(|id| self.targets.get(id)?.first().copied())?;
            let action = match columns.get(PropId::Popovertargetaction as u16) {
                Some(Value::Str(a)) => a.with_str(|s| match s.to_ascii_lowercase().as_str() {
                    "show" => "show-popover",
                    "hide" => "hide-popover",
                    _ => "toggle-popover",
                }),
                _ => "toggle-popover",
            };
            let alert = self
                .roots
                .get(&target)
                .is_some_and(|r| r.popover && r.kind != 3);
            if uikit_admits_popover_close(false, action == "hide-popover", alert) {
                return Some((target, "close"));
            }
            (HOST_POPOVERS || menus.panels.contains(&target)).then_some((target, action))
        };
        for (&node, (props, _)) in &self.parts {
            #[cfg(exact_invokers)]
            if let Some(columns) = props.carried() {
                // A row whose own element is not mounted offers no other row's.
                let named = |prop: PropId, read: &dyn Fn(u32) -> Option<String>| {
                    let Some(Value::Str(ids)) = columns.get(prop as u16) else {
                        return String::new();
                    };
                    let row = scope(node);
                    ids.with_str(|ids| {
                        ids.split_ascii_whitespace()
                            .filter_map(|id| find(node, id))
                            .filter(|&target| row.starts_with(&scope(target)))
                            .filter_map(read)
                            .collect::<Vec<_>>()
                            .join(" ")
                    })
                };
                let targets = named(PropId::AccessibilityActions, &|target| {
                    Some(target.to_string())
                });
                if !targets.is_empty() {
                    insert(&mut tables.sides, AccessActions::new(node), targets);
                }
                let items = named(PropId::AccessibilityDetails, &|target| {
                    let items = details::groups(reader, numbers.id(target)?);
                    (!items.is_empty()).then_some(items)
                });
                if !items.is_empty() {
                    insert(&mut tables.sides, AccessDetails::new(node), items);
                }
            }
            let context = if UIKIT_BAR_MENUS {
                menus.resolve(reader, node, props)?
            } else {
                self.context_menu(node, props)
            };
            if let Some(menu) = context {
                side(&mut tables.sides, menu);
            }
            if UIKIT_BAR_MENUS {
                if let Some(&menu) = menus.openers.get(&node) {
                    side(
                        &mut tables.sides,
                        Invocation::new(
                            node,
                            menu,
                            exact_scene::native_command("toggle-popover")?,
                            menus::menu_order(props),
                        ),
                    );
                    continue;
                }
                if menus.actions.contains_key(&node) {
                    continue;
                }
            }
            let Some(columns) = props.carried() else {
                continue;
            };
            let command = match columns.get(PropId::Command as u16) {
                Some(Value::Str(cmd)) => Some(cmd),
                _ => None,
            };
            if !cfg!(exact_invokers)
                && !HOST_POPOVERS
                && command.is_some_and(|cmd| cmd.with_str(is_popover_command))
            {
                return Err(POPOVER_ERR.into());
            }
            if columns.get(PropId::Popovertarget as u16).is_some() {
                if let Some((target, cmd_name)) = popover_target_cmd(props, node) {
                    side(
                        &mut tables.sides,
                        Invocation::new(node, target, exact_scene::native_command(cmd_name)?, 0),
                    );
                } else if !cfg!(exact_invokers) && !HOST_POPOVERS {
                    return Err(POPOVER_ERR.into());
                }
            } else if let Some(Value::Str(id)) = columns.get(PropId::Commandfor as u16) {
                #[cfg(exact_invokers)]
                let target =
                    command.and_then(|c| resolve(node, id, c.with_str(is_popover_command)));
                #[cfg(not(exact_invokers))]
                let target = Some(id.with_str(|id| {
                    self.targets
                        .get(id)
                        .and_then(|nodes| nodes.first().copied())
                        .ok_or_else(|| {
                            format!(
                                "commandfor `{id}` has no target; give the dialog or popover that id"
                            )
                        })
                })?);
                if let Some(target) = target {
                    let command = match command {
                        Some(text) => text.with_str(exact_scene::native_command)?,
                        None => exact_scene::native_command("")?,
                    };
                    side(&mut tables.sides, Invocation::new(node, target, command, 0));
                }
            }
            #[cfg(exact_interest)]
            if let Some(Value::Str(id)) = columns.get(PropId::Interestfor as u16) {
                if let Some(interest) = resolve(node, id, true) {
                    let (inv, _) = tables
                        .sides
                        .invocations
                        .entry(u64::from(node))
                        .or_insert_with(|| (Invocation::new(node, 0, 0, 0), String::new()));
                    inv.interest = interest;
                }
            }
        }
        for (&node, root) in &self.roots {
            let mut lines = Vec::new();
            let menu = cfg!(exact_host_appkit)
                && self.parts.get(&node).is_some_and(|(props, _)| {
                    props
                        .string(StringProperty::RoleTokens)
                        .is_some_and(|role| role == "menu")
                });
            let mut stack: Vec<_> = item_at(node)?.children.iter().copied().rev().collect();
            while let Some(child) = stack.pop() {
                if self.roots.contains_key(&child) {
                    continue;
                }
                let item = item_at(child)?;
                let authored = self.parts.get(&child);
                let (part, destructive) = authored
                    .zip(links.and_then(|l| l.dialog_part))
                    .map_or(Ok((None, false)), |((props, _), read)| read(props))?;
                let hides = root.popover
                    && matches!(
                        authored.and_then(|(props, _)| popover_target_cmd(props, child)),
                        Some((target, "close" | "hide-popover")) if target == node
                    );
                if item.node.kind == Kind::Button as u32
                    || menus.openers.contains_key(&child)
                    || menus.actions.contains_key(&child)
                    || menus.dialogs.contains(&child)
                    // A button with an image or two texts can lower to a pressable. It is
                    // still a row of its AppKit menu.
                    || cfg!(exact_host_appkit)
                        && item.node.kind == Kind::Pressable as u32
                        && (hides || menu)
                    // A styled button is drawn as a box and is still the alert's action.
                    || matches!(root.kind, 0 | 2)
                        && authored.is_some_and(|(props, pressed)| {
                            *pressed || root.popover && popover_target_cmd(props, child).is_some()
                                || close_id(props).is_some()
                        })
                {
                    let closes = if root.popover {
                        hides
                    } else {
                        authored
                            .and_then(|(props, _)| close_id(props))
                            .is_some_and(|id| root.id.as_ref() == Some(&id))
                    };
                    let style = if part == Some(4) {
                        1
                    } else if destructive {
                        2
                    } else {
                        u32::from(closes && !authored.is_some_and(|(_, pressed)| *pressed))
                    };
                    let preferred = authored.is_some_and(|(props, _)| {
                        root.kind == 0 && is_return_default(props)
                            || UIKIT_BAR_MENUS
                                && menus.actions.contains_key(&child)
                                && menus::preview(props)
                    });
                    side(
                        &mut tables.sides,
                        DialogPart::new(
                            child,
                            node,
                            menus.actions.get(&child).copied().unwrap_or(4),
                            style,
                            preferred.into(),
                        ),
                    );
                    continue;
                }
                let mut fallback = None;
                if item.node.kind == Kind::Text as u32 {
                    if let Some((_, text)) = tables
                        .sides
                        .texts
                        .get(&u64::from(child))
                        .filter(|(_, s)| !s.is_empty())
                    {
                        fallback = Some(if root.label.is_none() && lines.is_empty() {
                            1
                        } else {
                            2
                        });
                        lines.push(text.clone());
                    }
                }
                if let Some(part) = part.or(fallback) {
                    side(&mut tables.sides, DialogPart::new(child, node, part, 0, 0));
                }
                stack.extend(item.children.iter().copied().rev());
            }
            let has_detents = matches!(root.kind, 1 | 3) && !root.detents.is_empty();
            let text = if has_detents {
                root.detents.clone()
            } else {
                exact_schema::confirmation::alert_text(root.label.as_deref(), &lines)
                    .0
                    .unwrap_or_default()
            };
            let dialog = Dialog::new(
                node,
                root.kind,
                u32::from(root.accepts_modal || root.popover),
                root.closes,
                u32::from(has_detents),
                root.grabber,
            );
            #[cfg(exact_popover_side)]
            let dialog = Dialog {
                side: if root.side > 4 {
                    let rtl = tables
                        .items
                        .first()
                        .and_then(|item| numbers.id(item.node.node))
                        .and_then(|id| _core.computed_style(id))
                        .is_some_and(|s| s.direction == exact_core_plan::Direction::Rtl);
                    exact_core_plan::paint::physical_side(root.side, rtl)
                } else {
                    root.side
                },
                ..dialog
            };
            #[cfg(exact_apple_backdrop)]
            let dialog = if let Some(backdrop) = root.backdrop {
                let [backdrop_light, backdrop_dark] = backdrop.color.unwrap_or_default();
                Dialog {
                    backdrop_flags: u32::from(backdrop.color.is_some())
                        | (u32::from(backdrop.blur > 0.) << 1),
                    backdrop_light,
                    backdrop_dark,
                    ..dialog
                }
            } else {
                dialog
            };
            insert(&mut tables.sides, dialog, text);
        }
        #[cfg(exact_popover_anchor)]
        {
            let named = self.names.iter().filter_map(|(&node, names)| {
                let slot = numbers.id(node)?;
                let around = exact_core_plan::native_tables::invocation_scope(_core, slot);
                Some((rows.index(slot)?, (node, names, around)))
            });
            let named: Vec<_> = named.collect::<BTreeMap<_, _>>().into_values().collect();
            let parent = |&node: &u32| menus::parent(reader, node);
            let above = |node| {
                core::iter::successors(parent(&node), parent).find(|n| self.roots.contains_key(n))
            };
            for (popover, anchor) in anchors::resolve(&named, above) {
                let row = DialogPart::new(popover, anchor, 5, 0, 0);
                side(&mut tables.sides, row);
            }
        }
        Ok(())
    }
}

#[cfg(test)]
#[path = "native_dialog_tests.rs"]
mod dialog_tests;

pub(super) fn has_dialog_prop(props: &Properties) -> bool {
    let Some(c) = props.carried() else {
        return false;
    };
    [
        PropId::Popover,
        PropId::Popovertarget,
        PropId::Commandfor,
        PropId::Command,
        PropId::ContextPopover,
        #[cfg(exact_invokers)]
        PropId::AccessibilityActions,
        #[cfg(exact_invokers)]
        PropId::AccessibilityDetails,
        #[cfg(exact_interest)]
        PropId::Interestfor,
    ]
    .into_iter()
    .any(|p| c.get(p as u16).is_some())
}

fn close_id(props: &Properties) -> Option<Text> {
    let columns = props.carried()?;
    match (
        columns.get(PropId::Command as u16)?,
        columns.get(PropId::Commandfor as u16)?,
    ) {
        (Value::Str(command), Value::Str(id)) if *command == "close" => Some(id.clone()),
        _ => None,
    }
}

mod present;
pub(super) use present::{field, present, press_feedback};

fn record_gesture(
    sides: &mut Sides,
    node: u32,
    row: &TextNode,
    style: Option<&ComputedStyle>,
    paint: Option<&PaintInputs<'_>>,
    presentation: Presentation,
) {
    let spec = if presentation.depth != 0 {
        if presentation.photo {
            "photo-transform()".to_owned()
        } else {
            String::new()
        }
    } else {
        let Some(columns) = row.properties.carried() else {
            return;
        };
        let Some(Value::Str(raw)) = columns.get(PropId::Dataset as u16) else {
            return;
        };
        let Some(spec) = raw
            .try_string()
            .ok()
            .and_then(|text| exact_core_plan::presentation::gesture_spec(&text))
        else {
            return;
        };
        spec
    };
    let mut mask = 0u32;
    if cfg!(exact_mac_swipes) {
        let (swipe, pan, hold) = exact_core_plan::presentation::appkit_clauses(&spec);
        if !swipe && !pan && !hold {
            return;
        }
    }
    let (tx, ty) = match paint.and_then(|p| p.translate) {
        Some([x, y]) => {
            mask |= 1 << 0;
            (x, y)
        }
        None => (0.0, 0.0),
    };
    // The compiler refuses a second factor beside a gesture.
    let scale = match paint.and_then(|p| p.scale) {
        Some([s, _]) => {
            mask |= 1 << 1;
            s
        }
        None => 1.0,
    };
    let rotate = paint
        .and_then(|p| p.rotation)
        .map(exact_core_plan::paint::Rotation::transform)
        .and_then(exact_core_plan::presentation::planar_degrees)
        .map_or(0., |angle| {
            mask |= 1 << 2;
            angle
        });
    let opacity = match paint.and_then(|p| p.opacity) {
        Some(o) => {
            mask |= 1 << 3;
            o
        }
        None => 1.0,
    };
    let height = match style.map(|s| s.height) {
        Some(StyleValue::Length(raw)) => {
            mask |= 1 << 4;
            raw as f32 / 64.0
        }
        Some(StyleValue::Points(bits)) => {
            mask |= 1 << 4;
            f32::from_bits(bits)
        }
        _ => 0.0,
    };
    insert(
        sides,
        exact_scene::Gesture::new(
            node,
            mask,
            tx,
            ty,
            scale,
            rotate,
            opacity,
            height,
            presentation.depth,
        ),
        spec,
    );
}

#[cfg(exact_scene_admission)]
pub(super) fn record_colour_scope(sides: &mut Sides, node: u32, paint: Option<&PaintInputs<'_>>) {
    use exact_core_plan::paint::ScopeColor;
    use exact_scene::{ColourScope, ScopeAccent, ScopeCaret, ScopeScheme};
    let Some(scope) = paint.and_then(PaintInputs::colour_scope) else {
        return;
    };
    let scheme = match scope.dark {
        Some(false) => ScopeScheme::Light,
        Some(true) => ScopeScheme::Dark,
        None => ScopeScheme::Inherit,
    };
    let scheme = scheme as u32;
    // No other host masks these bits from the scheme.
    #[cfg(any(
        exact_font_smoothing,
        all(exact_host_appkit, any(exact_core_dynamic, not(exact_core_product)))
    ))]
    let scheme = scheme | scope.smoothing << 2;
    let resolve = |color| match color {
        ScopeColor::Role(id) => (ScopeCaret::Role as u32, id.into(), 0),
        ScopeColor::Auto => (ScopeAccent::Auto as u32, 0, 0),
        ScopeColor::Pair([l, d]) => (ScopeAccent::Rgba as u32, l, d),
        ScopeColor::Inherit => (ScopeAccent::Inherit as u32, 0, 0),
    };
    let (accent, light, dark) = resolve(scope.accent);
    let (caret, caret_light, caret_dark) = resolve(scope.caret);
    side(
        sides,
        ColourScope::new(
            node,
            scheme,
            accent,
            light,
            dark,
            caret,
            caret_light,
            caret_dark,
        ),
    );
}

#[cfg(all(test, not(any(exact_host_appkit, exact_android_canvas))))]
#[path = "native_menu_tests.rs"]
mod menu_tests;
