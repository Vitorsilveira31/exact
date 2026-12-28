//! What a box inherits when it limits the reader's text size (LLP 1172.015).
use super::*;

impl LayoutSeam {
    /// The style that a box inherits from where its limit lowers the body of its parent: its
    /// ancestors' computed again from the root at the lower body. An inherited length then has
    /// the size it would have for a reader at the limit, and an authored pixel size stays.
    pub(super) fn limited_parent(
        &self,
        parent: Option<SlotId>,
        style: &ComputedStyle,
        driver: Option<&dyn LayoutDriver>,
    ) -> Result<Option<ComputedStyle>, CoreFault> {
        let Some(outer) = parent.and_then(|id| self.style(id).map(|s| s.text_limit())) else {
            return Ok(None);
        };
        let body = self.body.limited(style.text_limit());
        if body == self.body.limited(outer) {
            return Ok(None);
        }
        let mut chain = Vec::new();
        let mut at = parent;
        while let Some(id) = at {
            chain.try_reserve(1)?;
            chain.push(id);
            at = self.row(id)?.parent;
        }
        let mut above: Option<ComputedStyle> = None;
        while let Some(id) = chain.pop() {
            let row = self.row(id)?;
            let pane = || self.font_pane(driver, id, row.parent);
            #[cfg_attr(not(exact_theme_modes), allow(unused_mut))]
            let mut next = row.site.compute(
                &row.state,
                &row.inline,
                above.as_ref(),
                self.column(),
                row.kind,
                body,
                &self.token_work,
                self.insets.as_deref().map(|e| (e, &pane as _)),
                self.border_grid,
            )?;
            #[cfg(exact_theme_modes)]
            self.modes.resolve(&mut next, above.as_ref())?;
            above = Some(next);
        }
        Ok(above)
    }
}
