//! A box whose insets alone changed.
use super::{session::StoredStyle, *};
use alloc::rc::Rc;

impl LayoutSeam {
    /// Apply the insets in `mask` from the box's inline style.
    pub(super) fn shifted(
        &mut self,
        id: SlotId,
        mask: u8,
        journal: &mut TxnJournal,
        driver: &mut Option<Box<dyn LayoutDriver>>,
    ) -> Result<(), CoreFault> {
        let row = self.row(id)?;
        let mut style = row.style.get().clone();
        for (index, property) in [
            StylePropId::TOP,
            StylePropId::RIGHT,
            StylePropId::BOTTOM,
            StylePropId::LEFT,
        ]
        .into_iter()
        .enumerate()
        {
            if mask & (1 << index) != 0 {
                let Some(StyleOperand::Value(value)) = row.inline.get(property) else {
                    return Err(CoreFault::MalformedStyle);
                };
                style.apply(property, value, 0.)?;
            }
        }
        if style.insets == row.style.get().insets {
            return Ok(());
        }
        // These four lengths neither inherit nor feed another property.
        // Store the new style on the box and leave its subscribers alone.
        let style = Rc::new(style);
        let moved = match driver.as_mut() {
            Some(d) => d.move_box(id, &row.style.get(), &style)?,
            None => true,
        };
        let stored = match driver.as_mut().filter(|_| !moved) {
            Some(d) => {
                let retained = d.set_and_retain_style(id, &style)?;
                StoredStyle::new(Rc::unwrap_or_clone(style), retained)?
            }
            None => StoredStyle::Driver(style),
        };
        let ready = Shared(self.pool.put(stored)?);
        self.clear_mount_memo();
        self.edit(id, journal)?.style = ready;
        self.needs_flush = true;
        self.sync_paragraph_runs(id, None, journal, driver)
    }
}
