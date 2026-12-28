//! What a dialog does with the focus and with a press outside it (LLP 1271.005 D2).
use super::*;

#[derive(Default)]
pub(super) struct Dialogs {
    open: Vec<Opening>,
    serial: u64,
    /// The dialog that the current press began outside.
    outside: Option<String>,
    /// The dialogs that actions closed since the last frame, by `id`.
    pub(super) closed: Vec<String>,
    /// The box that holds the topmost alert's buttons.
    pub(super) actions: Option<u32>,
}

struct Opening {
    id: String,
    before: Option<u32>,
    serial: u64,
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
    /// An opened dialog takes the focus. A closed one returns it.
    pub(super) fn follow_dialogs(&mut self) {
        let top = self.companion.open_modals.last();
        if top.is_none() && self.dialogs.is_none() {
            return;
        }
        let mut dialogs = self.dialogs.take().unwrap_or_default();
        let row = top.and_then(|id| self.snapshot.item(dialog(&self.companion, id)?));
        dialogs.actions = row.and_then(|item| {
            let last = self.snapshot.item(*item.children.last()?)?.node;
            let [_, part] = self.engine.dialog_facts(last.node, last.generation);
            (part.as_deref() == Some("actions")).then_some(last.node)
        });
        let now = &self.companion.open_modals;
        // Surviving openings stay in order. If a covered one closes, the next
        // survivor inherits its return focus without losing its own identity.
        let mut kept = 0;
        let mut restore = None;
        dialogs.open.retain_mut(|opening| {
            if now.get(kept) != Some(&opening.id) {
                restore.get_or_insert(opening.before);
                return false;
            }
            if let Some(before) = restore.take() {
                opening.before = before;
            }
            kept += 1;
            true
        });
        let opened = &now[kept..];
        let mut focus = restore.unwrap_or(self.focus);
        // Returning the focus does not scroll the page (HTML, "close the dialog").
        let entered = !opened.is_empty();
        // A new opening needs a frame even if the focus and stack names stayed the same.
        self.stale |= entered;
        for id in opened {
            dialogs.serial += 1;
            dialogs.open.push(Opening {
                id: id.clone(),
                before: focus,
                serial: dialogs.serial,
            });
            focus = dialog(&self.companion, id).and_then(|dialog| self.first_stop(dialog));
        }
        self.dialogs = Some(dialogs);
        if focus != self.focus {
            self.set_focus(focus.filter(|&id| self.snapshot.item(id).is_some()));
            if let Some(node) = self.focus.filter(|_| entered) {
                self.reveal(node);
            }
        }
    }

    /// An action can open or close a dialog and then move the focus to `node`. The
    /// dialog must first keep the focus that it returns, or return it. Returns whether
    /// `node` can take the focus: not when it is disabled, in a closed dialog, or behind
    /// an open one.
    pub(super) fn enter_dialog(&mut self, node: u32) -> bool {
        if !self.enabled(node) {
            return false;
        }
        self.show_dialogs();
        let open = &self.companion.open_modals;
        let closed = std::iter::successors(Some(node), |&id| self.snapshot.parent(id))
            .filter_map(|id| self.companion.node(id))
            .filter(|meta| meta.semantic_tag.as_deref() == Some("dialog"))
            .any(|meta| meta.id.as_ref().is_none_or(|id| !open.contains(id)));
        if closed {
            return false;
        }
        if let Some(id) = open.last() {
            let dialog = dialog(&self.companion, id);
            if dialog.is_none_or(|dialog| node != dialog && !self.inside(node, dialog)) {
                // A dialog that has just opened returns the focus to `node`.
                return self
                    .dialogs
                    .as_ref()
                    .is_none_or(|d| d.open.iter().all(|kept| kept.id != *id));
            }
        }
        self.follow_dialogs();
        true
    }

    pub(super) fn note_closed(&mut self, id: &str) {
        if self.companion.open_modals.iter().any(|open| open == id) {
            self.dialogs
                .get_or_insert_default()
                .closed
                .push(id.to_owned());
        }
    }

    /// A dialog that an action closed and opened again is a new opening: it takes the focus
    /// anew.
    pub(super) fn note_opened(&mut self, id: &str) {
        let Some(dialogs) = &mut self.dialogs else {
            return;
        };
        if !dialogs.closed.iter().any(|closed| closed == id) {
            return;
        }
        if let Some(open) = dialogs.open.iter_mut().find(|open| open.id == id) {
            open.id.clear();
        }
    }

    /// Resolve a dialog by its authored id, ignoring any matching testId.
    pub fn dialog_node(&self, id: &str) -> Option<u32> {
        dialog(&self.companion, id)
    }

    /// A dialog can close and reopen without replacing its scene node.
    pub fn dialog_openings(&self) -> impl Iterator<Item = (&str, u64)> {
        self.dialogs
            .iter()
            .flat_map(|d| &d.open)
            .map(|o| (o.id.as_str(), o.serial))
    }

    pub(super) fn dialog_opening(&self, id: &str) -> Option<u64> {
        self.dialog_openings()
            .find_map(|(name, serial)| (name == id).then_some(serial))
    }

    pub fn request_dialog_close(&mut self, node: u32, opening: u64) -> Result<(), String> {
        let Some(top) = self.dialogs.as_ref().and_then(|d| d.open.last()) else {
            return Ok(());
        };
        if top.serial == opening
            && self.dialog_node(&top.id) == Some(node)
            && self.companion.open_modals.last() == Some(&top.id)
        {
            self.back()?;
        }
        Ok(())
    }

    /// The field marked `autofocus`, or the first control, in reading order.
    fn first_stop(&self, dialog: u32) -> Option<u32> {
        let takes = |&node: &u32| {
            #[cfg(feature = "pages")]
            if self.no_room(node) {
                return false;
            }
            let flags = self.snapshot.item(node).map_or(0, |item| item.node.flags);
            let meta = self.companion.node(node);
            flags & flag::DISABLED == 0
                && (flags & (flag::FOCUSABLE | flag::EDITABLE) != 0 || self.text_action(node))
                && self.inside(node, dialog)
                && self.displayed(node)
                && !self.companion.authored_inert(&self.snapshot, node)
                && !meta.is_some_and(|m| m.negative_tab_index())
        };
        let order = self.snapshot.all_reading_order();
        let stops: Vec<u32> = order.iter().copied().filter(takes).collect();
        let wanted = |&&node: &&u32| {
            let field = self.companion.node(node);
            field.is_some_and(|m| m.preferences.as_ref().is_some_and(|p| p.autofocus))
        };
        stops.iter().find(wanted).or(stops.first()).copied()
    }

    /// Whether `closedby` lets a person close the dialog by `way`, which is
    /// `any` for a press outside it and `closerequest` for Escape.
    pub(super) fn dismissible(&self, id: &str, way: &str) -> bool {
        let row = dialog(&self.companion, id).and_then(|node| self.snapshot.item(node));
        let rule = row.and_then(|item| {
            let node = item.node;
            let [rule, _] = self.engine.dialog_facts(node.node, node.generation);
            rule
        });
        match rule.as_deref() {
            Some("none") => false,
            Some("any") => true,
            _ => way == "closerequest",
        }
    }

    pub(super) fn press_outside(&mut self, x: f32, y: f32) {
        let outside = self.outside(x, y);
        if let Some(dialogs) = &mut self.dialogs {
            dialogs.outside = outside;
        }
    }

    /// Close the dialog that the whole press was outside of.
    pub(super) fn release_outside(&mut self, x: f32, y: f32) -> Result<(), String> {
        match self.dialogs.as_mut().and_then(|d| d.outside.take()) {
            Some(id) if self.outside(x, y).as_ref() == Some(&id) => self.close_dialog(&id, true),
            _ => Ok(()),
        }
    }

    fn outside(&self, x: f32, y: f32) -> Option<String> {
        let card = self.presented.as_ref()?.card?;
        let top = self.companion.open_modals.last()?;
        let inside = card.contains(x.floor() as i32, y.floor() as i32);
        (!inside && self.dismissible(top, "any")).then(|| top.clone())
    }
}
