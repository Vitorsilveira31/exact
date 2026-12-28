//! Open menus and hints, and how a menu or a dialog closes.
use super::*;

impl<
        C: Calls,
        H: Http,
        const DATA: bool,
        const EDITS: bool,
        const ROUTES: bool,
        const SELECT: u32,
    > Host<C, H, DATA, EDITS, ROUTES, SELECT>
{
    pub(super) fn menu_binding(
        &self,
        node: u32,
    ) -> Option<exact_core_engine::terminal_menus::Binding> {
        self.companion
            .menu_binding(&self.snapshot, node, &self.menus.stack, |n| {
                self.navigation.covered(&self.snapshot, n)
            })
    }

    /// The hint of `opener`, while both can be shown.
    #[cfg(any(feature = "desktop", feature = "hints"))]
    pub fn hint(&self, opener: u32) -> Option<exact_core_engine::terminal_menus::Binding> {
        self.companion.hint_binding(&self.snapshot, opener, |n| {
            self.navigation.covered(&self.snapshot, n)
        })
    }

    /// Show the hint of `opener`, or none. The presenter owns the delay.
    #[cfg(feature = "desktop")]
    pub(crate) fn show_hint(&mut self, opener: Option<u32>) {
        let hint = opener.and_then(|node| self.hint(node)).map(Box::new);
        if self.menus.hint != hint {
            self.menus.hint = hint;
            self.project_panes();
            self.stale = true;
        }
    }

    pub(super) fn menu_back(&mut self, repeat: bool) -> bool {
        let depth = self.menus.stack.len();
        if depth > 0 && !repeat {
            self.dismiss_menu(depth - 1);
        }
        depth > 0
    }

    pub(crate) fn dismiss_menu(&mut self, depth: usize) {
        self.menus.dismiss(depth);
        self.project_panes();
        self.stale = true;
    }

    pub(super) fn close_dialog(&mut self, id: &str, request: bool) -> Result<(), String> {
        let Some(node) = dialog(&self.companion, id) else {
            return Ok(());
        };
        if !self.companion.open_modals.iter().any(|s| s == id) {
            return Ok(());
        }
        if request {
            #[cfg(feature = "dialogs")]
            let opening = self.dialog_opening(id);
            self.prevented = false;
            self.engine.terminal_dialog_event(node, true)?;
            self.settle()?;
            if self.prevented {
                return Ok(());
            }
            // The cancel handler can replace the opening before dismissal.
            #[cfg(feature = "dialogs")]
            if self.dialog_opening(id) != opening {
                return Ok(());
            }
        }
        if self.engine.close_terminal_modal_silently(id) {
            // The close handler can reopen the same dialog before the next frame.
            #[cfg(feature = "dialogs")]
            self.note_closed(id);
            self.engine.terminal_dialog_event(node, false)?;
            self.settle()?;
        }
        Ok(())
    }
}
