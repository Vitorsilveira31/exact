//! Text measurement and wrapping in character cells (LLP 1211 D2).
//!
//! One wrap function drives both [`CellPlatform`] (layout) and the cell painter so
//! measured heights, painted lines, caret positions, and inline link hits agree
//! identically. Definite offered widths are floored to whole columns (`8.0` px)
//! before wrapping so flex/percentage rounding cannot disagree with cell painting.

use crate::{COLUMN, ROW};
use exact_engine_api::Metrics;
use exact_scene::text::{AxisOffer, Measurement, OverflowWrap, StyledPlatform};
use smol_str::SmolStr;
use unicode_segmentation::UnicodeSegmentation;
use unicode_width::UnicodeWidthStr;

/// One grapheme cluster on a laid-out line, with its byte offset in the source string.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Glyph {
    /// The grapheme cluster text.
    pub text: SmolStr,
    /// Terminal display columns occupied (1 or 2).
    pub cols: usize,
    /// Byte offset of this cluster in the source text.
    pub byte_start: usize,
    /// Byte end offset (exclusive) in the source text.
    pub byte_end: usize,
}

/// One laid-out line of grapheme clusters.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct Line {
    pub glyphs: Vec<Glyph>,
}

impl Line {
    /// Total display columns occupied by this line.
    pub fn cols(&self) -> usize {
        self.glyphs.iter().map(|g| g.cols).sum()
    }
}

/// Whole terminal columns held by a layout pixel width, forgiving float noise.
pub fn columns(px: f32) -> usize {
    ((px / COLUMN) + 0.01).floor().max(0.0) as usize
}

/// Display width of a single grapheme cluster in terminal columns.
pub fn cluster_cols(g: &str) -> usize {
    if g.len() == 1 {
        return match g.as_bytes()[0] {
            0x20..=0x7E => 1,
            b'\t' => 4,
            _ => 0,
        };
    }
    if g.chars().any(char::is_control) {
        return 0;
    }
    let w = UnicodeWidthStr::width(g);
    if w > 0 {
        w.min(2)
    } else if g.chars().any(|c| (0x1F300..0xE0000).contains(&(c as u32))) {
        2
    } else {
        0
    }
}

/// Wrap `text` into terminal lines under `max_cols` (`None` = unwrapped).
/// When `preserve_ws` is true (`pre` / `pre-wrap`), leading/trailing spaces are kept;
/// otherwise runs of spaces collapse at wrap boundaries.
pub fn wrap_text(text: &str, max_cols: Option<usize>, preserve_ws: bool) -> Vec<Line> {
    rows(text, max_cols, preserve_ws)
        .map(|(start, row, _)| Line {
            glyphs: glyphs(start, row).collect(),
        })
        .collect()
}

pub(crate) fn glyphs(start: usize, row: &str) -> impl Iterator<Item = Glyph> + '_ {
    row.grapheme_indices(true).filter_map(move |(i, g)| {
        let cols = cluster_cols(g);
        (cols != 0).then(|| Glyph {
            text: if g == "\t" { "    ".into() } else { g.into() },
            cols,
            byte_start: start + i,
            byte_end: start + i + g.len(),
        })
    })
}

// Measure spans without building glyphs. Only a painted row needs owned text.
pub(crate) fn rows(
    text: &str,
    max_cols: Option<usize>,
    preserve_ws: bool,
) -> impl Iterator<Item = (usize, &str, usize)> {
    let limit = max_cols.unwrap_or(usize::MAX).max(1);
    let trim = max_cols.is_some() && !preserve_ws;
    let mut offset = 0;
    text.split('\n').flat_map(move |raw| {
        let base = offset;
        offset += raw.len() + 1;
        // LF has already been split out, so each ASCII byte is a cluster.
        let ascii = raw.is_ascii();
        let may_end = line_ends(raw, max_cols.is_some(), preserve_ws);
        let mut next_row = Some(0);
        std::iter::from_fn(move || {
            let mut start = next_row.take()?;
            let first = start == 0;
            let mut cols = 0;
            let mut ink = (start, 0usize);
            // The end and columns of the spaces that begin the text.
            let mut lead = (0, 0);
            let mut line_end = None;
            let mut clusters = (!ascii).then(|| raw[start..].graphemes(true));
            let mut end = start;
            while end < raw.len() {
                let pos = end;
                let g = if ascii {
                    &raw[pos..pos + 1]
                } else {
                    clusters.as_mut().unwrap().next().unwrap()
                };
                end += g.len();
                let width = cluster_cols(g);
                if width == 0 {
                    // A zero-width space takes no column and allows a break.
                    if ink.1 > 0 && may_end(g, end) {
                        line_end = Some((end, ink));
                    }
                    continue;
                }
                if trim && !first && cols == 0 && g == " " {
                    start = end;
                    continue;
                }
                let leads = trim && first && cols == lead.1 && collapses(g);
                let space = leads || trim && g == " ";
                if leads {
                    lead = (end, cols + width);
                } else if lead.1 > 0
                    && !space
                    && cols + width > limit
                    && line_end.is_none_or(|(_, (_, inked))| inked == 0)
                {
                    // The first piece does not fit after those spaces. They leave no blank
                    // row: the piece starts the text.
                    start = lead.0;
                    cols -= lead.1;
                    ink = (ink.0.max(start), ink.1.saturating_sub(lead.1));
                    line_end = None;
                    lead.1 = 0;
                }
                // A collapsible space past the edge hangs: the line ends after it.
                if cols > 0 && cols + width > limit && !space {
                    let (next, (end, width)) = line_end.unwrap_or((pos, ink));
                    let row = (base + start, &raw[start..end], width);
                    next_row = Some(next);
                    return Some(row);
                }
                cols += width;
                if !space {
                    ink = (end, cols);
                }
                if may_end(g, end) && (!space || cols > 1) {
                    line_end = Some((end, ink));
                }
            }
            (first || cols != 0).then(|| (base + start, &raw[start..ink.0], ink.1))
        })
    })
}

/// Whether a cluster is a space, alone or with marks of plane 14, which paint nothing.
fn collapses(g: &str) -> bool {
    let unpainted = |c| ('\u{E0000}'..='\u{E0FFF}').contains(&c);
    g.strip_prefix(' ')
        .is_some_and(|marks| marks.chars().all(unpainted))
}

/// Whether a line of `raw` may end after a cluster, given the cluster and its end offset
/// (LLP 1211 D2): where UAX #14 allows. Kept spaces take columns, so a line may
/// also end between two of them. Text that does not wrap skips the search for UAX #14
/// opportunities, which it has no use for.
fn line_ends(raw: &str, wraps: bool, preserve_ws: bool) -> impl Fn(&str, usize) -> bool + '_ {
    let breaks = (wraps && !ends_at_spaces(raw)).then(|| exact_text::linebreak::boundaries(raw));
    move |g, at| match &breaks {
        None => g == " ",
        Some(breaks) => {
            breaks.binary_search(&at).is_ok()
                || preserve_ws && g == " " && raw[at..].starts_with(' ')
        }
    }
}

/// Whether UAX #14 allows a line of `raw` to end after its spaces and nowhere else, as in
/// most plain English. The search is slower than this test.
fn ends_at_spaces(raw: &str) -> bool {
    let bytes = raw.as_bytes();
    let is_space = |at: usize| bytes.get(at).is_none_or(|&b| b == b' ');
    bytes.iter().enumerate().all(|(at, b)| match b {
        b'0'..=b'9' | b'A'..=b'Z' | b'a'..=b'z' | b' ' | b'"' | b'\'' | b'_' => true,
        // No line ends before one of these. After a word they change nothing.
        b'.' | b',' | b':' | b';' | b'!' | b'?' | b')' => {
            at > 0 && !is_space(at - 1) && is_space(at + 1)
        }
        _ => false,
    })
}

/// The columns of the widest piece of `text` between two places where a line may end
/// (CSS Text 3 §5.1).
fn longest_piece(text: &str, preserve_ws: bool) -> usize {
    let mut widest = 0;
    for raw in text.split('\n') {
        let may_end = line_ends(raw, true, preserve_ws);
        let mut cols = 0;
        let mut leads = !preserve_ws;
        for (start, g) in raw.grapheme_indices(true) {
            let width = cluster_cols(g);
            leads &= width == 0 || collapses(g);
            if leads {
                continue;
            }
            cols += width;
            // A collapsible space counts only when a cluster with a column follows it.
            if width != 0 && (preserve_ws || g != " ") {
                widest = widest.max(cols);
            }
            if may_end(g, start + g.len()) {
                cols = 0;
            }
        }
    }
    widest
}

/// [`StyledPlatform`] implementation for `CoreEngine` on a fixed `8×16` cell grid.
pub struct CellPlatform;

impl StyledPlatform for CellPlatform {
    fn measure(&self, request: &Measurement<'_>) -> Metrics {
        let text: std::borrow::Cow<'_, str> = match request.runs {
            [] => "".into(),
            [only] => only.text.as_ref().into(),
            many => many
                .iter()
                .map(|r| r.text.as_ref())
                .collect::<String>()
                .into(),
        };
        let preserve_ws = matches!(
            request.paragraph.white_space,
            exact_scene::text::WhiteSpace::Pre | exact_scene::text::WhiteSpace::PreWrap
        );
        let no_wrap = matches!(
            request.paragraph.white_space,
            exact_scene::text::WhiteSpace::Nowrap | exact_scene::text::WhiteSpace::Pre
        );
        let max_cols = if no_wrap {
            None
        } else {
            match request.width {
                AxisOffer::Definite(w) => Some(columns(w).max(1)),
                AxisOffer::MinContent
                    if request.paragraph.overflow_wrap == OverflowWrap::Anywhere =>
                {
                    Some(1)
                }
                AxisOffer::MinContent => Some(longest_piece(&text, preserve_ws)),
                AxisOffer::MaxContent => None,
            }
        };

        let mut max_w_cols = 0;
        let mut count = 0usize;
        for (_, _, cols) in rows(&text, max_cols, preserve_ws) {
            max_w_cols = max_w_cols.max(cols);
            count += 1;
        }
        Metrics::new(max_w_cols as f32 * COLUMN, count as f32 * ROW, ROW)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn texts(text: &str, cols: usize) -> Vec<&str> {
        rows(text, Some(cols), false)
            .map(|(_, row, _)| row)
            .collect()
    }

    #[test]
    fn wrapped_rows_keep_source_offsets_after_collapsed_spaces_and_crlf() {
        let text = "ab   界\r\n\tX\n";
        let spans = rows(text, Some(3), false).collect::<Vec<_>>();
        assert_eq!(&spans[..2], &[(0, "ab", 2), (5, "界", 2)]);
        assert_eq!(&spans[2..], &[(10, "\t", 4), (11, "X", 1), (13, "", 0)]);
    }

    #[test]
    fn min_content_is_the_longest_word() {
        use exact_scene::text::{Paragraph, ResolvedStyle, TextRun, WhiteSpace};
        use OverflowWrap::{Anywhere, BreakWord, Normal};
        let style = ResolvedStyle::initial();
        let cells = |text: &str, overflow_wrap, white_space| {
            let metrics = CellPlatform.measure(&Measurement {
                runs: &[TextRun::new(text, style)],
                paragraph: Paragraph {
                    overflow_wrap,
                    white_space,
                    ..Paragraph::initial(style)
                },
                width: AxisOffer::MinContent,
                height: AxisOffer::MaxContent,
                exclusions: &[],
                atoms: Default::default(),
            });
            [metrics.width / COLUMN, metrics.height / ROW]
        };
        let text = "Several long words";
        assert_eq!(cells(text, Normal, WhiteSpace::Normal), [7., 3.]);
        assert_eq!(cells(text, BreakWord, WhiteSpace::Normal), [7., 3.]);
        assert_eq!(cells(text, Anywhere, WhiteSpace::Normal), [1., 16.]);
        assert_eq!(cells(text, Normal, WhiteSpace::PreWrap), [8., 3.]);
        assert_eq!(cells("日本語", Normal, WhiteSpace::Normal), [2., 3.]);
        assert_eq!(cells("日本語", Anywhere, WhiteSpace::Normal), [2., 3.]);
        assert_eq!(cells("日本。", Normal, WhiteSpace::Normal), [4., 2.]);
        assert_eq!(cells("é well-known", Normal, WhiteSpace::Normal), [5., 3.]);
        assert_eq!(cells("a well-known", Normal, WhiteSpace::Normal), [5., 3.]);
        // A space before a line break or a zero-width space ends its line.
        assert_eq!(cells("éa \r\na a", Normal, WhiteSpace::Normal), [2., 3.]);
        assert_eq!(
            cells("éa \u{200B}a a", Normal, WhiteSpace::Normal),
            [2., 3.]
        );
        assert_eq!(cells("éa   b", Normal, WhiteSpace::PreWrap), [3., 2.]);
        assert_eq!(cells("", Normal, WhiteSpace::Normal), [0., 1.]);
        for unwrapped in [WhiteSpace::Nowrap, WhiteSpace::Pre] {
            assert_eq!(
                cells("one line\nthe longer", Anywhere, unwrapped),
                [10., 2.]
            );
        }
    }

    #[test]
    fn wrap_respects_wide_graphemes_and_word_breaks() {
        let lines = wrap_text("hello world", Some(6), false);
        assert_eq!(lines.len(), 2);
        assert_eq!(lines[0].cols(), 5);
        assert_eq!(lines[1].cols(), 5);

        let wide = wrap_text("日本語", Some(4), false);
        assert_eq!(wide.len(), 2);
        assert_eq!(wide[0].cols(), 4);
        assert_eq!(wide[1].cols(), 2);
    }

    /// A line ends where UAX #14 allows: between ideographs or emoji after a space, after a
    /// hyphen, and never before closing punctuation.
    #[test]
    fn a_line_ends_where_uax14_allows() {
        assert_eq!(texts("aa 日本語日本", 8), ["aa 日本", "語日本"]);
        assert_eq!(texts("aa 😀😀😀😀", 7), ["aa 😀😀", "😀😀"]);
        assert_eq!(texts("xy 日本。", 7), ["xy 日", "本。"]);
        assert_eq!(texts("日本 abc def", 7), ["日本", "abc def"]);
        assert_eq!(texts("日本語日本", 4), ["日本", "語日", "本"]);
        assert_eq!(texts("本é-x c", 4), ["本é-", "x c"]);
        assert_eq!(texts("日xb 。x", 6), ["日", "xb 。x"]);
        for (ascii, accented) in [("abc-defgh", "ábc-defgh"), ("a b-c/d (e)", "á b-c/d (e)")] {
            for cols in 1..12 {
                let accented: Vec<_> = (texts(accented, cols).iter())
                    .map(|row| row.replace('á', "a"))
                    .collect();
                assert_eq!(texts(ascii, cols), accented, "{cols} columns");
            }
        }
        assert_eq!(texts("abc-defgh", 6), ["abc-", "defgh"]);
        assert_eq!(texts("a well-knownxx", 7), ["a well-", "knownxx"]);
        assert_eq!(texts("é well-knownxx", 7), ["é well-", "knownxx"]);
        assert_eq!(texts("ab cd\u{200B}ef", 6), ["ab cd", "ef"]);
        // Kept spaces that overflow leave the word before them on its row.
        let kept = rows("éa bb   c", Some(6), true).map(|(_, row, _)| row);
        assert_eq!(kept.collect::<Vec<_>>(), ["éa bb ", "  c"]);
    }

    #[test]
    fn text_that_does_not_wrap_skips_the_uax14_search() {
        assert!(line_ends("日本", true, false)("日", 3));
        assert!(!line_ends("日本", false, false)("日", 3));
    }

    #[test]
    fn plain_words_end_where_uax14_allows_without_the_search() {
        const WORDS: &[u8] = b"a1 _\"'.,:;!?)-(/$%";
        let count = WORDS.len();
        let mut plain = 0;
        for n in 0..count.pow(4) {
            let text: String = (0..4)
                .map(|at| WORDS[n / count.pow(at) % count] as char)
                .collect();
            if ends_at_spaces(&text) {
                plain += 1;
                let mut ends = exact_text::linebreak::boundaries(&text);
                ends.pop();
                let spaces = (1..4).filter(|&at| text[..at].ends_with(' '));
                let spaces: Vec<_> = spaces.filter(|&at| !text[at..].starts_with(' ')).collect();
                assert_eq!(ends, spaces, "{text:?}");
            }
        }
        assert!(plain > 1000, "{plain}");
        for (text, skips) in [
            ("Unbroken0123456789", true),
            ("Hello, world. It's \"fine\"!", true),
            ("well-known", false),
        ] {
            assert_eq!(ends_at_spaces(text), skips, "{text}");
        }
    }

    /// A word that fills the row ends it, and the space after it hangs past the edge, as
    /// in CSS Text 3 §4.1.2; the space does not push the word to the next row.
    #[test]
    fn a_space_after_a_full_row_hangs() {
        assert_eq!(texts("hello world again", 11), ["hello world", "again"]);
        assert_eq!(texts("ab cd ef", 5), ["ab cd", "ef"]);
        assert_eq!(texts("café au lait", 7), ["café au", "lait"]);
        assert_eq!(texts("ab   cd", 2), ["ab", "cd"]);
        assert_eq!(texts("ab ", 2), ["ab"]);
        assert_eq!(texts("aa 日本 x", 7), ["aa 日本", "x"]);
        let kept = rows("ab cd", Some(2), true).map(|(_, row, _)| row);
        assert_eq!(kept.collect::<Vec<_>>(), ["ab", " ", "cd"]);
    }

    /// The spaces that begin a text stay while the first piece fits after them, and never
    /// take a row of their own.
    #[test]
    fn leading_spaces_leave_no_blank_row() {
        let leads = [
            "  ",
            "  \u{E0100}",
            " \u{E0100} ",
            "\u{E0100}  ",
            " \u{200B}",
        ];
        for lead in leads {
            for words in ["word", "word more", "日本語"] {
                let text = format!("{lead}{words}");
                let shown = |text, cols| -> Vec<_> {
                    let lines = wrap_text(text, Some(cols), false);
                    let row = |line: Line| line.glyphs.into_iter().map(|g| g.text).collect();
                    lines.into_iter().map(row).collect::<Vec<Vec<_>>>()
                };
                for cols in 1..=if words == "日本語" { 2 } else { 4 } {
                    let bare = shown(words, cols);
                    assert_eq!(shown(&text, cols), bare, "{text:?} in {cols} columns");
                }
                assert_eq!(longest_piece(&text, false), longest_piece(words, false));
            }
        }
        assert_eq!(texts("  word", 6), ["  word"]);
        assert_eq!(texts("  wo rd", 5), ["  wo", "rd"]);
        // A space past the edge hangs, so the piece before it still fits.
        assert_eq!(texts("  wo ", 4), ["  wo"]);
        assert_eq!(texts("  wo rd", 4), ["  wo", "rd"]);
        assert_eq!(texts("  wo-rd", 4), ["wo-", "rd"]);
        assert_eq!(texts("  a    )b", 3), ["a", ")b"]);
        assert_eq!(texts("  ", 1), [""]);
        // Blank lines of the text stay, and so do kept spaces.
        assert_eq!(texts("\n  word\n\n  x", 4), ["", "word", "", "  x"]);
        let kept = rows("  word", Some(4), true).map(|(_, row, _)| row);
        assert_eq!(kept.collect::<Vec<_>>(), ["  ", "word"]);
    }

    /// Tag characters and the variation selectors of plane 14 are default ignorable
    /// (UAX #11): alone they take no column, and an emoji the width table omits takes two.
    #[test]
    fn plane_fourteen_marks_take_no_column() {
        for g in [
            "\u{E0100}",
            "\u{E01EF}",
            "\u{E0020}",
            "\u{E007F}",
            "\u{E0001}",
        ] {
            assert_eq!(cluster_cols(g), 0, "{g:?}");
        }
        assert_eq!(rows("\u{E0100}ab", None, false).next().unwrap().2, 2);
        assert_eq!(cluster_cols("👨\u{200D}👩\u{200D}👧"), 2);
        assert_eq!(
            cluster_cols("🏴\u{E0067}\u{E0062}\u{E0065}\u{E006E}\u{E0067}\u{E007F}"),
            2
        );
    }

    #[test]
    fn pre_wrap_retains_breaking_space_glyph_span_and_columns() {
        let lines = wrap_text("ab cd", Some(4), true);
        assert_eq!(lines.len(), 2);
        assert_eq!(lines[0].cols(), 3);
        assert_eq!(lines[1].cols(), 2);
        assert_eq!(
            lines[0]
                .glyphs
                .iter()
                .map(|g| (g.text.as_str(), g.cols, g.byte_start, g.byte_end))
                .collect::<Vec<_>>(),
            vec![("a", 1, 0, 1), ("b", 1, 1, 2), (" ", 1, 2, 3)]
        );
        assert_eq!(
            lines[1]
                .glyphs
                .iter()
                .map(|g| (g.text.as_str(), g.cols, g.byte_start, g.byte_end))
                .collect::<Vec<_>>(),
            vec![("c", 1, 3, 4), ("d", 1, 4, 5)]
        );

        let joined: String = lines
            .iter()
            .flat_map(|line| line.glyphs.iter().map(|g| g.text.as_str()))
            .collect();
        assert_eq!(joined, "ab cd");

        // Leading space at index 0 with a narrow wrap still preserves the space and makes progress.
        let leading = wrap_text(" ab", Some(2), true);
        assert_eq!(leading.len(), 2);
        assert_eq!(
            leading[0]
                .glyphs
                .iter()
                .map(|g| (g.text.as_str(), g.byte_start, g.byte_end))
                .collect::<Vec<_>>(),
            vec![(" ", 0, 1)]
        );
        assert_eq!(
            leading[1]
                .glyphs
                .iter()
                .map(|g| (g.text.as_str(), g.byte_start, g.byte_end))
                .collect::<Vec<_>>(),
            vec![("a", 1, 2), ("b", 2, 3)]
        );

        // Normal wrapping still collapses the breaking space.
        let normal = wrap_text("ab cd", Some(4), false);
        assert_eq!(normal.len(), 2);
        assert_eq!(normal[0].cols(), 2);
        assert_eq!(normal[1].cols(), 2);
        let normal_joined: String = normal
            .iter()
            .flat_map(|line| line.glyphs.iter().map(|g| g.text.as_str()))
            .collect();
        assert_eq!(normal_joined, "abcd");
    }

    #[test]
    fn cluster_cols_rejects_clusters_containing_any_control_character() {
        assert_eq!(cluster_cols("\x1b"), 0);
        assert_eq!(cluster_cols("\x1b\u{0301}"), 0);
        assert_eq!(cluster_cols("\u{009b}\u{0308}"), 0);
        assert_eq!(cluster_cols("a"), 1);
    }
}
