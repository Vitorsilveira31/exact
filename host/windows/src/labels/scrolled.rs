//! A field of several lines, painted from the row its editor was scrolled to
//! (LLP 1271.002 D1).
use exact_windows_editor::Top;
use windows::{core::Result, Win32::Graphics::DirectWrite::*};

/// The lines that are laid out for one frame.
pub struct Part {
    /// The top row's position in them.
    top: Top,
    /// Whether they reach the end of the text.
    last: bool,
}

/// Take the hard lines within `rows` of the top row on either side. Each fills at
/// least one row, so they cover the field wherever the end of the text stops it.
pub fn part(text: &str, top: Top, rows: f32) -> (&str, Part) {
    let rows = (rows.ceil() as usize).min(text.len()) + 1;
    let mut units = 0;
    let at = text
        .char_indices()
        .find(|&(_, c)| {
            let here = units >= top.at;
            units += c.len_utf16();
            here
        })
        .map_or(text.len(), |(i, _)| i);
    let breaks = text[..at].rmatch_indices('\n');
    let from = breaks.map(|(i, _)| i + 1).nth(rows).unwrap_or(0);
    let end = text[at..].match_indices('\n').nth(rows);
    let to = end.map_or(text.len(), |(i, _)| at + i);
    let part = Part {
        top: Top {
            at: text[from..at].encode_utf16().count(),
            ..top
        },
        last: to == text.len(),
    };
    (&text[from..to], part)
}

impl Part {
    /// The height of what is laid out above the field's edge.
    pub fn above(&self, layout: &IDWriteTextLayout, height: f32) -> Result<f32> {
        let (mut x, mut y, mut pitch) = (0., 0., 0.);
        let mut metrics = DWRITE_TEXT_METRICS::default();
        unsafe {
            let hit = &mut DWRITE_HIT_TEST_METRICS::default();
            layout.HitTestTextPosition(self.top.at as u32, false, &mut x, &mut y, hit)?;
            let method = &mut DWRITE_LINE_SPACING_METHOD::default();
            layout.GetLineSpacing(method, &mut pitch, &mut 0.)?;
            layout.GetMetrics(&mut metrics)?;
        }
        // Font ascenders can put the hit box fractionally above the line.
        let above = (y / pitch).round() * pitch + self.top.hidden;
        // A field that grew since shows the end of its text at its bottom edge, as its
        // editor would. The window's pixels can round the editor's height by one.
        let most = (metrics.height - height).max(0.);
        Ok(match self.last && above > most + 1. {
            true => most,
            false => above,
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn seeded_a_long_text_lays_out_only_the_lines_around_its_top_row() {
        let text: String = (0..100).map(|n| format!("é{n}\n")).collect();
        let at = |line: &str| text[..text.find(line).unwrap()].encode_utf16().count();
        let show = |at, rows| {
            let (text, part) = part(&text, Top { at, hidden: 2. }, rows);
            let lines: Vec<_> = text.split('\n').map(str::to_owned).collect();
            (lines, part.top.at, part.top.hidden, part.last)
        };
        let (lines, top, hidden, last) = show(at("é50"), 1.5);
        assert_eq!(lines, ["é47", "é48", "é49", "é50", "é51", "é52", "é53"]);
        assert_eq!((top, hidden, last), (12, 2., false));
        assert_eq!(show(0, f32::INFINITY).0.len(), 101);
        let (lines, top, _, last) = show(0, 1.);
        assert_eq!((lines.len(), top, last), (3, 0, false));
        // The last line is empty, and a position past the text is its end.
        let (lines, top, _, last) = show(usize::MAX, 1.);
        assert_eq!(lines, ["é98", "é99", ""]);
        assert_eq!((top, last), (8, true));
    }
}
