//! The far rows of a page that opens (LLP 1172.002 E8). A host takes again after each
//! frame, and that take brings the next of them.
use super::*;

#[cfg(test)]
#[path = "later_tests.rs"]
mod tests;

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// A revision without the rows that can wait. A command of the same turn can name any row,
    /// so then none waits.
    pub(super) fn without_later_rows(&mut self, mut revision: Revision) -> Revision {
        let opens = self.view.scene.opens_page();
        #[cfg(not(exact_core_no_std))]
        let opens = opens && !self.has_in_flight_commands();
        let window = self.window.viewport.height as f32 / 64.;
        self.view.scene.hold(&mut revision, window, opens);
        revision
    }

    pub(super) fn later_rows(&mut self) -> Result<Option<Revision>, String> {
        let rows = self.view.scene.later()?;
        if rows.is_some() {
            self.freeze_revision(rows.as_ref())?;
        }
        Ok(rows)
    }
}
