use crate::MAX_DESCRIPTION_BYTES;
use std::ops::Range;

/// Rows of text that the picture shows, for a screen reader that reads them one by one.
/// Places are in points, as those of [`Input`](crate::Input) are.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Rows {
    /// The rows from the top one on, with a line feed between two of them.
    pub text: String,
    /// How far the first row begins below the top of the canvas. Negative for one that is cut.
    pub top: f32,
    /// The height of a row.
    pub height: f32,
    /// The bytes of `text` that are selected. An empty range is the place of the cursor.
    pub selected: Option<Range<usize>>,
}
impl Rows {
    /// Keeps what every host has room for.
    pub(crate) fn cut(mut self) -> Self {
        let room = self.text.floor_char_boundary(MAX_DESCRIPTION_BYTES);
        self.text.truncate(room);
        self.selected = self.selected.and_then(|range| {
            let kept = range.start..range.end.min(room);
            // An empty rest of a selection would pass for the cursor.
            let fits = self.text.get(kept.clone()).is_some();
            (fits && kept.is_empty() == range.is_empty()).then_some(kept)
        });
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_selection_past_the_limit_keeps_its_visible_part() {
        let cut = |selected| {
            let text = "a".repeat(MAX_DESCRIPTION_BYTES + 9);
            let selected = Some(selected);
            let rows = Rows {
                text,
                selected,
                ..Rows::default()
            };
            rows.cut().selected
        };
        let end = MAX_DESCRIPTION_BYTES;
        assert_eq!(cut(3..end + 5), Some(3..end));
        assert_eq!(cut(end..end), Some(end..end), "the cursor");
        assert_eq!(cut(end..end + 5), None, "no cursor in place of a selection");
        assert_eq!(cut(end + 1..end + 5), None);
    }
}
