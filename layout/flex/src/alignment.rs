use crate::geometry::{Container, U};
use crate::item::Item;
#[cfg(exact_core_no_std)]
#[allow(unused_imports)]
use crate::no_std_prelude::*;
use core::hint::cold_path;
use exact_layout::*;

#[derive(Default)]
pub(crate) struct BaselineGroups([Option<[U; 2]>; 2]);

impl Item {
    pub fn cross_baseline(&self, c: &Container, lines: Baselines, size: U) -> (U, bool) {
        let axis = 1 - c.main;
        let last = self.align == AlignItems::LastBaseline;
        let (offset, end) =
            lines.in_axis(c.writing, c.text_orientation, axis, self.mode, size, last);
        (
            if c.flex_reverse[axis] {
                size - offset
            } else {
                offset
            },
            end,
        )
    }
}

impl BaselineGroups {
    pub fn include(&mut self, c: &Container, item: &Item, lines: Baselines) {
        let [before, after] = c.sides(1 - c.main);
        let (baseline, end) = item.cross_baseline(c, lines, item.natural);
        let ascent = baseline + item.margin[before];
        let descent = item.natural - baseline + item.margin[after];
        let [above, below] = self.0[usize::from(end)].get_or_insert([ascent, descent]);
        *above = (*above).max(ascent);
        *below = (*below).max(descent);
    }

    pub fn extent(&self, outer: U) -> U {
        self.0
            .into_iter()
            .flatten()
            .fold(outer, |size, [a, b]| size.max(a + b))
    }

    pub fn baseline(&self, end: bool, size: U) -> Option<U> {
        let [above, below] = self.0[usize::from(end)]?;
        Some(if end { size - below } else { above })
    }
}

#[derive(Clone, Copy)]
pub(crate) enum Packing {
    Start,
    End,
    /// Centered; on a reversed axis the floored half is measured from the
    /// end, where a non-reversed line starts (the pinned browser's
    /// flex-alignment controls, positive and negative free space).
    Center(bool),
    Between(bool),
    Around(bool),
    Evenly(bool),
    /// `safe` positions. What overflows starts at the start edge, which is the far end of
    /// a reversed axis.
    SafeStart(bool),
    SafeEnd(bool),
    SafeCenter(bool),
}

impl Packing {
    #[inline]
    fn with_safety(self, safe: bool, reverse: bool) -> Self {
        if !safe {
            return self;
        }
        cold_path();
        match self {
            Self::Start => Self::SafeStart(reverse),
            Self::End => Self::SafeEnd(reverse),
            _ => Self::SafeCenter(reverse),
        }
    }
    /// The position without `safe`, and for a safe one whether its axis is reversed.
    fn split_safe(self) -> (Self, Option<bool>) {
        match self {
            _ if !SAFE_ALIGNMENT => (self, None),
            Self::SafeStart(reverse) => (Self::Start, Some(reverse)),
            Self::SafeEnd(reverse) => (Self::End, Some(reverse)),
            Self::SafeCenter(reverse) => (Self::Center(reverse), Some(reverse)),
            _ => (self, None),
        }
    }
    pub fn justify(j: JustifyContent, reverse: bool) -> Self {
        let (j, safe) = j.split_safe();
        let at = match j {
            JustifyContent::FlexEnd => Self::End,
            JustifyContent::Start if reverse => Self::End,
            JustifyContent::End if !reverse => Self::End,
            JustifyContent::Center => Self::Center(reverse),
            JustifyContent::SpaceBetween => Self::Between(reverse),
            JustifyContent::SpaceAround => Self::Around(reverse),
            JustifyContent::SpaceEvenly => Self::Evenly(reverse),
            _ => Self::Start,
        };
        at.with_safety(safe, reverse)
    }
    pub fn lines(a: AlignContent, reverse: bool) -> Self {
        let (a, safe) = a.split_unsafe().0.split_safe();
        let at = match a {
            AlignContent::FlexEnd => Self::End,
            AlignContent::Start if reverse => Self::End,
            AlignContent::End if !reverse => Self::End,
            AlignContent::Center => Self::Center(reverse),
            AlignContent::SpaceBetween => Self::Between(reverse),
            AlignContent::SpaceAround => Self::Around(reverse),
            AlignContent::SpaceEvenly => Self::Evenly(reverse),
            AlignContent::LastBaseline if !reverse => Self::End,
            _ => Self::Start,
        };
        at.with_safety(safe, reverse)
    }
    pub fn before(self, index: usize, count: usize, free: i64) -> i64 {
        let (at, safe) = self.split_safe();
        if let Some(reverse) = safe.filter(|_| free < 0) {
            return if reverse { free } else { 0 };
        }
        match at {
            Self::Start => 0,
            Self::End => free,
            Self::Center(false) => free / 2,
            Self::Center(true) => free - free / 2,
            Self::Between(reverse) if free > 0 && count > 1 => {
                spaced_offset(free, 0, count - 1, index, count, reverse)
            }
            Self::Around(reverse) if free > 0 => spaced_offset(
                free,
                free / (2 * count as i64),
                count,
                index,
                count,
                reverse,
            ),
            Self::Evenly(reverse) if free > 0 => spaced_offset(
                free,
                free / (count as i64 + 1),
                count + 1,
                index,
                count,
                reverse,
            ),
            Self::Around(true) | Self::Evenly(true) => free,
            _ => 0,
        }
    }
    /// The sole item in the static-position rectangle (CSS Flexbox 1 §4.1).
    /// The centre and the side the container's writing ends on are resolved
    /// by the containing block, in the space it leaves around the position.
    pub fn static_alignment(self, flex_reverse: bool, reverse: bool) -> StaticAlignment {
        use StaticAlignment::*;
        let at = self.split_safe().0;
        let end = matches!(at, Self::End);
        match at {
            Self::Center(_) | Self::Around(_) | Self::Evenly(_) => SpaceCenter,
            _ if end != flex_reverse => SpaceEnd,
            _ if end != reverse => Far,
            _ => Near,
        }
    }
}

/// The nearest raw prefix of equal shares, with ties toward the next unit.
/// The boundary counts refer to logical order, including on a reversed axis.
pub(crate) fn share_prefix(free: i64, index: usize, count: usize, reverse: bool) -> i64 {
    let prefix = |i: usize| {
        let count = count as i128;
        ((2 * i128::from(free) * i as i128 + count) / (2 * count)) as i64
    };
    if reverse {
        free - prefix(count - index)
    } else {
        prefix(index)
    }
}

fn spaced_offset(
    free: i64,
    start: i64,
    buckets: usize,
    index: usize,
    count: usize,
    reverse: bool,
) -> i64 {
    let logical_index = if reverse { count - 1 - index } else { index };
    let offset = start + share_prefix(free, logical_index, buckets, false);
    if reverse {
        free - offset
    } else {
        offset
    }
}
pub(crate) fn cross_packing(a: AlignItems, reverse: bool) -> Packing {
    let (a, safe) = a.split_safe();
    let at = match a {
        AlignItems::FlexEnd => Packing::End,
        AlignItems::Start if reverse => Packing::End,
        AlignItems::End if !reverse => Packing::End,
        AlignItems::Center => Packing::Center(reverse),
        AlignItems::LastBaseline if !reverse => Packing::End,
        AlignItems::LastBaseline => Packing::Start,
        _ => Packing::Start,
    };
    at.with_safety(safe, reverse)
}
/// Where a positioned box stands in the cross axis of its flex container `parent` while both its
/// insets there are automatic. As in Chromium, only its own `align-self` can make that safe.
pub(crate) fn static_cross(
    style: &BoxStyle,
    parent: &BoxStyle,
    flex_reverse: bool,
    reverse: bool,
) -> StaticAlignment {
    let align = match style.alignment_in(parent) {
        AlignItems::Baseline => AlignItems::Start,
        AlignItems::LastBaseline => AlignItems::End,
        other => other,
    };
    let at = cross_packing(align, flex_reverse).static_alignment(flex_reverse, reverse);
    match at {
        StaticAlignment::SpaceCenter if style.align_self.split_safe().1 => {
            StaticAlignment::SafeSpaceCenter
        }
        StaticAlignment::SpaceEnd if style.align_self.split_safe().1 => {
            StaticAlignment::SafeSpaceEnd
        }
        at => at,
    }
}
pub(crate) fn cross_offset(a: AlignItems, reverse: bool, free: i64) -> i64 {
    cross_packing(a, reverse).before(0, 1, free)
}
