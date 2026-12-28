//! The modal dialogs of one session. Most sessions never open one, so the lists are boxed.
use alloc::{borrow::ToOwned, boxed::Box, string::String, vec::Vec};

#[derive(Default)]
pub(super) struct Modals(Option<Box<Lists>>);

#[derive(Default)]
struct Lists {
    /// In the order of opening.
    open: Vec<String>,
    /// Each close that an action made, until the engine takes it.
    #[cfg(not(exact_core_product))]
    closed: Vec<ClosedDialog>,
}

/// An open dialog that an action closed with `close(id)`.
#[cfg(not(exact_core_product))]
#[derive(Debug, PartialEq)]
pub struct ClosedDialog {
    pub id: String,
    /// Whether the dialog was opened again since.
    pub reopened: bool,
}

impl Modals {
    pub fn new(open: Vec<String>) -> Self {
        let lists = |open| {
            Box::new(Lists {
                open,
                ..Default::default()
            })
        };
        Self((!open.is_empty()).then(|| lists(open)))
    }

    pub fn open(&self) -> &[String] {
        self.0.as_ref().map_or(&[], |lists| &lists.open)
    }

    pub fn show(&mut self, id: &str) {
        self.close(id);
        let lists = self.0.get_or_insert_default();
        lists.open.push(id.to_owned());
        #[cfg(not(exact_core_product))]
        for closed in lists.closed.iter_mut().filter(|closed| closed.id == id) {
            closed.reopened = true;
        }
    }

    /// Returns whether the dialog was open.
    pub fn close(&mut self, id: &str) -> bool {
        let Some(lists) = &mut self.0 else {
            return false;
        };
        let before = lists.open.len();
        lists.open.retain(|open| open != id);
        lists.open.len() != before
    }

    /// Close the dialog for an action. Keep the close if the engine has to send its event.
    pub fn close_from_action(&mut self, id: &str, _keep: bool) {
        let _closed = self.close(id);
        #[cfg(not(exact_core_product))]
        if let Some(lists) = self.0.as_mut().filter(|_| _closed && _keep) {
            lists.closed.push(ClosedDialog {
                id: id.to_owned(),
                reopened: false,
            });
        }
    }

    #[cfg(not(exact_core_product))]
    pub fn take_closed(&mut self) -> Vec<ClosedDialog> {
        let lists = self.0.as_mut();
        lists.map_or_else(Vec::new, |lists| core::mem::take(&mut lists.closed))
    }
}
