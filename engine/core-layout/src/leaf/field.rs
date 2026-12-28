//! The height of a field and a text area that AppKit draws with its border.
use super::*;

impl CoreLeaf {
    pub(super) fn set_field_padding(&mut self, style: &ComputedStyle) {
        #[cfg(not(exact_core_no_std))]
        if matches!(self.kind, LayoutKind::Field | LayoutKind::Select) {
            let size = style.button_configuration()[1];
            if size != 0 && (self.kind == LayoutKind::Select || !style.text.font()) {
                if let Some([x, y, font]) = self.measurer.borrow().control_metrics(self.kind, size)
                {
                    if !style.text.font() {
                        self.font = self.font.resized(font, style.text.start);
                    }
                    self.extras.get_or_insert_with(Default::default).control_fit = Some([x, y]);
                }
            }
        }
        let padding = field_padding(self.kind, style);
        if padding != [0; 2] {
            self.extras
                .get_or_insert_with(Default::default)
                .field_padding = padding;
        }
    }

    /// The host's sample `m` with the `rows` and the padding of the author. The host counts the
    /// system's border into each answer. `ask` measures one or two lines.
    pub(super) fn field_in_border<'a>(
        &self,
        mut m: Measurement,
        font: MeasureFont<'a>,
        ask: impl Fn(bool, MeasureFont<'a>) -> Result<Measurement, LeafFailure>,
    ) -> Result<Measurement, LeafFailure> {
        let multiline = self.kind == LayoutKind::TextArea;
        let [above, below] = self.extras.as_deref().map_or([0; 2], |e| e.field_padding);
        if let Some([_, height]) = self.extras.as_ref().and_then(|e| e.control_fit) {
            if !font.size.is_bare_field() {
                m.baseline += (height - m.height) / 2;
                m.height = height;
            }
        }
        let mut inside = [0; 2];
        if [above, below] != [0; 2] && !font.size.is_bare_field() {
            let size = font.size.without_border();
            let line = ask(multiline, MeasureFont { size, ..font })?;
            let top = m.baseline - line.baseline;
            let bottom = m.height - line.height - top;
            // Layout adds the padding to this height. A field's padding and border share their
            // room. A text area's padding replaces the system's inset, if it can hold the
            // border's line of 1 px.
            inside = [(top, above), (bottom, below)].map(|(border, padding)| {
                if multiline && padding >= 64 {
                    border
                } else {
                    border.min(padding)
                }
            });
        }
        if let Some(rows) = self.rows() {
            let line = f64::from(m.height - ask(false, font)?.height);
            m.height = (f64::from(m.height) + line * (f64::from(rows) - 2.0) + 0.5) as i32;
        }
        m.height -= inside[0] + inside[1];
        m.baseline -= inside[0];
        checked(m)
    }
}
