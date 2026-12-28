//! Resolve a flat shortcut menu in the opener's visit or the window (LLP 1197 D1).
use super::*;
use exact_core_engine::terminal_menus::{Binding, Occurrence};

#[derive(Clone, PartialEq)]
pub(super) struct Owner {
    opener: Occurrence,
    root: Occurrence,
    name: String,
}

#[derive(PartialEq)]
pub struct Shortcut {
    /// The control that was asked. A keyboard request opens the menu at it.
    pub anchor: u32,
    owner: Owner,
    revision: u64,
    nodes: Vec<u32>,
    /// Labels and availability in presentation order.
    pub actions: Vec<(String, bool)>,
}

impl<
        C: Calls,
        H: Http,
        const DATA: bool,
        const EDITS: bool,
        const ROUTES: bool,
        const SELECT: u32,
    > Host<C, H, DATA, EDITS, ROUTES, SELECT>
{
    pub(super) fn shortcut_owner(&self, node: u32) -> Option<Owner> {
        if !self.enabled(node) || self.inert(node) {
            return None;
        }
        let menu = self.context_binding(node, [0; 4])?;
        Some(Owner {
            opener: menu.opener,
            root: menu.root,
            name: self.companion.nodes.get(&node)?.context_popover.clone()?,
        })
    }

    fn context_binding(&self, node: u32, anchor: [i32; 4]) -> Option<Binding> {
        let scene = &self.snapshot;
        let covered = |id| self.navigation.covered(scene, id);
        self.companion.context_binding(scene, node, anchor, covered)
    }

    /// Ask for the context menu of `hit` in a window that draws the menu itself.
    /// The menu opens at `anchor` unless the action calls `preventDefault()`. Returns
    /// whether the window can offer its own menu instead: `hit` names none, and the action
    /// leaves it within reach.
    pub fn ask_context(&mut self, hit: u32, anchor: [i32; 4]) -> Result<bool, String> {
        if self.inert(hit) {
            return Ok(false);
        }
        let (action, owner) = self.companion.context_owners(&self.snapshot, hit);
        let asked = owner.and_then(|n| self.context_binding(n, anchor));
        if let Some(node) = action {
            self.prevented = false;
            self.engine.terminal_context_menu(node)?;
            self.settle()?;
            if self.prevented {
                return Ok(false);
            }
        }
        // The action can rename the opener or take the menu away.
        let shown = owner.and_then(|n| self.context_binding(n, anchor));
        if let Some(menu) = shown.filter(|menu| asked.as_ref().is_some_and(|a| a.same_menu(menu))) {
            self.dismiss_menu(0);
            self.menus.activate(menu);
            self.project_panes();
        }
        Ok(owner.is_none()
            && self.snapshot.item(hit).is_some()
            && !self.inert(hit)
            && !self.companion.behind_dialog(&self.snapshot, hit))
    }

    pub(super) fn read_shortcut(&self, owner: Owner, anchor: u32) -> Option<Shortcut> {
        if self.shortcut_owner(owner.opener.node)? != owner {
            return None;
        }
        let scene = &self.snapshot;
        let nodes = &scene.item(owner.root.node)?.children;
        if !(1..=32).contains(&nodes.len()) {
            return None;
        }
        let mut actions = Vec::new();
        for &node in nodes {
            let meta = self.companion.nodes.get(&node)?;
            let target = meta.popover.as_ref()?;
            let label = scene.name(node)?;
            if scene.item(node)?.node.kind != Kind::Button as u32
                || !meta.has_press
                || !target.hide
                || target.target.as_ref() != Some(&owner.name)
                || meta.dialog_command.is_some()
                || label.trim().is_empty()
                || label.len() > 256
                || label.chars().any(char::is_control)
            {
                return None;
            }
            actions.push((
                label,
                self.enabled(node) && !self.companion.authored_inert(scene, node),
            ));
        }
        Some(Shortcut {
            anchor,
            owner,
            revision: scene.header.revision,
            nodes: nodes.clone(),
            actions,
        })
    }

    pub fn shortcut(&self) -> Option<Arc<Shortcut>> {
        self.shortcut
            .as_ref()
            .filter(|m| m.revision == self.snapshot.header.revision)
            .cloned()
    }

    /// The presenter returns the exact menu it displayed. A refresh, a second
    /// request or a response from a different window invalidates the choice.
    pub fn invoke_shortcut(&mut self, menu: &Arc<Shortcut>, index: usize) -> Result<(), String> {
        if !self.shortcut.as_ref().is_some_and(|m| Arc::ptr_eq(m, menu)) {
            return Ok(());
        }
        self.shortcut = None;
        if !menu.actions.get(index).is_some_and(|(_, enabled)| *enabled)
            || self.read_shortcut(menu.owner.clone(), menu.anchor).as_ref() != Some(menu)
        {
            return Ok(());
        }
        self.engine.post(Event::Press {
            node: menu.nodes[index],
        });
        self.settle_from(true)
    }
}
