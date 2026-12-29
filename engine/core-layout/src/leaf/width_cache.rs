//! Width-invariant measurement lookup for plain text leaves.
use super::CoreLeaf;
use exact_core::{
    layout_seam::{LayoutKind, Measurement, OwnedTextRun, TextSource},
    style_ir::TypographyRows,
};
use exact_layout::{LayoutUnit, LeafFailure, LeafMetrics, MeasureLeaf};

impl CoreLeaf {
    pub(super) fn width_invariant_floor(
        &self,
        typo: Option<&TypographyRows>,
    ) -> Option<LayoutUnit> {
        let measurer = self.measurer.borrow();
        if !matches!(self.kind, LayoutKind::Text | LayoutKind::AbsentText)
            || self.font.field()
            || self.font.is_markdown()
            || self.reservation().is_some()
            || measurer.uses_custom_measurer()
        {
            return None;
        }
        // Android wraps pre at a finite offer. Only the grid and AppKit
        // guarantee unwrapped pre here, even below the intrinsic width.
        let invariant = if measurer.uses_default_grid() {
            typo.is_some_and(|t| matches!(t.whitespace, 2 | 4))
        } else {
            let ws = self.font.white_space();
            ws == 1 || (cfg!(exact_host_appkit) && ws == 2)
        };
        if invariant {
            return Some(LayoutUnit::ZERO);
        }
        if typo.is_some_and(|t| t.clamp == 1) && !self.text.is_ascii() {
            return None;
        }
        self.intrinsic
            .get()
            .map(|(n, _)| n.width)
            .or_else(|| self.one_line_width(typo))
            .map(LayoutUnit::from_raw)
    }

    /// The width of the text if its last answer at a width had one whole line. Every host rounds
    /// that width up, or within the unit that `line_offer` adds, so the line fits from there up.
    fn one_line_width(&self, typo: Option<&TypographyRows>) -> Option<i32> {
        let (_, m) = self.at_width.get().filter(|(w, m)| m.width <= *w)?;
        let leading = self.font.leading().filter(|l| *l >= 0.);
        // One font's lines are equally high, and none ends above its baseline, so two are at least
        // twice the first baseline. A host may round the height and the baseline by 1 px each.
        let one = m.height + 2 * 64 <= 2 * m.baseline
            // A baseline can lie below a line lower than its font. Two such lines are two leadings
            // high, less a rounding that four pixels outweigh.
            && leading.is_none_or(|l| l >= 4. && (m.height as f32) < 1.5 * 64. * l);
        let plain = |t: &TypographyRows| {
            let mut t = *t;
            (t.decoration, t.overflow_wrap, t.hyphens, t.text_transform) = (0, 0, 0, 0);
            t == TypographyRows::default()
        };
        // No line is lower than a line height that is set, whatever its fonts. Without one, the text
        // keeps to letters that the platform's fonts have. Families from 8 up are an app's own.
        let expected = |c| match c {
            '\0'..='\u{1f}' | '\u{7f}'..='\u{a0}' | '\u{ad}' => false,
            '\u{2013}' | '\u{2014}' | '\u{2018}'..='\u{201d}' | '\u{2026}' => true,
            _ => c <= '\u{17f}' || leading.is_some() && (c == ' ' || !c.is_whitespace()),
        };
        (one && (leading.is_some() || self.font.face.family < 8)
            && self.font.white_space() + self.font.text_overflow() == 0
            && typo.is_none_or(plain)
            && self.text.trim() == &*self.text
            && self.text.chars().all(expected))
        .then_some(m.width)
    }

    /// Whether no host breaks the text, so that its narrowest line is its only line: ASCII letters
    /// and digits, in a style that breaks no word. CSS allows no break between them (UAX #14, LB23,
    /// LB25 and LB28). Hosts differ in how letter spacing, a clamp and an ellipsis change that line.
    /// The grid that stands in for a host breaks a word anywhere.
    pub(super) fn is_one_word(&self, host: &TextSource, typo: Option<&TypographyRows>) -> bool {
        let keeps_words = |t: &TypographyRows| {
            const MANUAL: u8 = 2;
            let mut t = *t;
            if t.hyphens <= MANUAL {
                t.hyphens = 0;
            }
            (t.decoration, t.text_transform, t.whitespace) = (0, 0, 0);
            t.language = Default::default();
            t == TypographyRows::default()
        };
        host.point_geometry()
            && !self.font.is_markdown()
            && self.font.text_overflow() == 0
            && !self.text.is_empty()
            && self.text.bytes().all(|b| b.is_ascii_alphanumeric())
            && typo.is_none_or(keeps_words)
    }

    pub(super) fn cached_at_width(
        &self,
        w: LayoutUnit,
        typo: Option<&TypographyRows>,
        runs_empty: bool,
    ) -> Option<Measurement> {
        let cached = self.at_width.get();
        if let Some((_, m)) = cached.filter(|(width, _)| *width == w.raw()) {
            return Some(m);
        }
        if cached.is_none() && self.intrinsic.get().is_none() {
            return None;
        }
        let floor = runs_empty
            .then(|| self.width_invariant_floor(typo))
            .flatten()?;
        if let Some((_, m)) = cached.filter(|(width, _)| w >= floor && *width >= floor.raw()) {
            self.multiple_widths.set(true);
            return Some(m);
        }
        let (natural, _) = self.intrinsic.get()?;
        (w.raw() >= natural.width).then_some(natural)
    }
}

pub(super) struct TypographicLeaf {
    pub(super) base: CoreLeaf,
    pub(super) typography: Option<TypographyRows>,
    pub(super) runs: Option<alloc::rc::Rc<[OwnedTextRun]>>,
}

impl MeasureLeaf for TypographicLeaf {
    fn text_offer(
        &self,
        width: Option<LayoutUnit>,
    ) -> Result<Option<[LayoutUnit; 3]>, LeafFailure> {
        self.base
            .text_offer_with(width, self.typography.as_ref(), self.runs.as_deref())
    }
    fn text_can_overflow(&self) -> bool {
        self.base.text_can_overflow()
    }
    fn first_line(&self) -> i32 {
        self.base.first_line()
    }
    fn natural_block_is_final(&self) -> bool {
        self.base.natural_block_is_final()
    }
    fn baseline_stays_in_box(&self) -> bool {
        self.base.baseline_stays_in_box()
    }
    fn width_invariant_from(&self) -> Option<LayoutUnit> {
        self.runs
            .is_none()
            .then(|| self.base.width_invariant_floor(self.typography.as_ref()))
            .flatten()
    }
    fn unwrapped_text(&self) -> Result<Option<[LayoutUnit; 3]>, LeafFailure> {
        (self.base).unwrapped_text_with(self.typography.as_ref(), self.runs.as_deref())
    }
    fn reused_at(&self, w: LayoutUnit) {
        self.base.reused_at(w);
    }
    fn measure(&self, known: [Option<LayoutUnit>; 2]) -> Result<LeafMetrics, LeafFailure> {
        self.base
            .measure_with(known, self.typography.as_ref(), self.runs.as_deref())
    }
    #[cfg(any(not(exact_core_product), exact_geometry_observers))]
    fn cuts_text(&self, room: [LayoutUnit; 2], ellipsis: bool) -> Result<bool, LeafFailure> {
        super::cut::cuts(self, room, ellipsis)
    }
}
