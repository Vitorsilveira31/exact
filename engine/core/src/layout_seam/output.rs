//! What layout publishes for a box.

use super::*;

/// A committed scroll container's inner clip and furthest offsets in pixels.
pub struct ScrollPort {
    pub left: f32,
    pub top: f32,
    pub width: f32,
    pub height: f32,
    pub horizontal_maximum: f64,
    pub maximum: f64,
    /// Resolved physical padding in top, right, bottom, left order.
    pub padding: [f32; 4],
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct LayoutOutput {
    pub precise: Option<PointFrame>,
    #[cfg(exact_typography)]
    pub(crate) content_baseline: u32,
    /// Its `order` in paint, outside the layout wire format. A changed `order` can move
    /// nothing and still change which of two overlapping items is on top.
    #[cfg(exact_item_order)]
    pub(super) order: i32,
    /// `position: fixed`, outside the layout wire format. A box that takes or loses it can
    /// stay where it is and still be drawn by another box.
    #[cfg(exact_fixed_boxes)]
    pub fixed: bool,
    /// The box's mode, outside the layout wire format: its paint can read it.
    #[cfg(exact_theme_modes)]
    pub mode: u8,
    /// The box's text size category, outside the layout wire format. A native control draws
    /// with it, and a change of it can leave the frame as it is.
    #[cfg(exact_text_limit)]
    text_limit: u8,
    /// Bit 0 is direction and bit 1 is relative positioning. The remaining bits
    /// distinguish successive changes to a dial's paint outside the wire format.
    #[cfg(exact_packed_flow)]
    flow: u8,
    #[cfg(all(exact_dials, not(exact_packed_flow)))]
    dial: u8,
    pub text: crate::style_ir::TextPresentation,
    pub appearance: u8,
    #[cfg(not(exact_packed_flow))]
    relative: bool,
    pub parent: Option<SlotId>,
    pub rect: Rect,
    pub baseline: i32,
    pub color: u32,
    pub dark: u32,
    pub font_size: i32,
    #[cfg(not(exact_packed_flow))]
    direction: Direction,
    pub display: Display,
}
/// What a host is given beside a node's layout where the node has it, held apart from the
/// record so that a node with neither pays nothing (`1190/quiet-head`).
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Extended {
    /// Body size in binary32 bits for a root-relative paint, or zero without one.
    pub paint_body: u32,
    /// The border a host paints, resolved to the widths and colours a paint is built
    /// from, which can differ where the layout units do not.
    pub border: BorderPaint,
    // Scrollports, text interiors and route boxes are mutually exclusive.
    // Each keeps four edges in `padding`. A field uses the two vertical edges for its
    // reveal margins. Only a scrollport sets the scroll presence bit.
    pub(super) bounds: ScrollBounds,
    pub typography: crate::style_ir::TypographyRows,
    pub interactive: Option<bool>,
    /// Native decoration propagated through ancestors, kept beside the authored wire row.
    #[cfg(exact_typography)]
    pub decoration: u8,
    /// Snap type in bits 0–2, stop in bit 3 and alignment in bits 4–7.
    pub snap: u8,
    /// Keep scroll presence and indicator policy in their wire bits. This leaves
    /// room for a frozen root size without growing the stored extension.
    pub(super) edge_flags: u8,
}
// The reporting axis can change at identical bounds. Keep it for change
// detection beside snap state, outside the layout wire format.
pub(super) const HORIZONTAL_SCROLL: u8 = 1 << 7;
// Taking the bottom edge can leave a fitted route’s frame unchanged.
pub(super) const IGNORES_BOTTOM: u8 = 1 << 6;
// These bits belong to typography and pointer events on the layout wire.
// Keep the vertical boundary policy here only for native change detection.
pub(super) const OVERSCROLL_Y: u8 = 3 << 2;
// Scroll spacing moves no box. This bit flips each time that of a snap port or area changes, so
// that the snap row is published again. It belongs to the border on the layout wire.
const SNAP_SPACING: u8 = 1;
const EXTRA_EDGES: u8 = HORIZONTAL_SCROLL | IGNORES_BOTTOM | OVERSCROLL_Y | SNAP_SPACING;

impl Extended {
    #[cfg(exact_native)]
    pub fn ignores_bottom(&self) -> bool {
        self.edge_flags & IGNORES_BOTTOM != 0
    }

    /// Extra fields kept beside the wire row for change detection and native projection.
    pub(crate) fn has_extra(&self) -> bool {
        #[cfg(exact_typography)]
        if self.decoration != 0 {
            return true;
        }
        self.snap != 0
            || cfg!(all(exact_native, exact_text_fit)) && self.bounds.width != 0
            || self.edge_flags & EXTRA_EDGES != 0
            || self.bounds.padding != [0; 4]
            || self.field_margin_units() != [0; 2]
    }
    /// The nonempty sections, in wire order: border, scroll bounds, typography,
    /// pointer events and root paint. Indicator width occupies bits 4–5 with no payload.
    pub(crate) fn bits(&self) -> u8 {
        u8::from(self.border.painted())
            | (self.edge_flags & !EXTRA_EDGES)
            | u8::from(self.typography != Default::default()) << 2
            | u8::from(self.interactive.is_some()) << 3
            | u8::from(self.paint_body != 0) << 6
    }
    /// The bytes that follow a record's layout for these bits.
    pub(crate) fn wire_size(bits: u8) -> usize {
        usize::from(bits != 0)
            + usize::from(bits & 1) * 49
            + usize::from(bits >> 1 & 1) * 28
            + usize::from(bits >> 2 & 1) * 11
            + usize::from(bits >> 3 & 1)
            + usize::from(bits >> 6 & 1) * 4
    }
}
#[cfg(not(exact_typography))]
const _: () =
    assert!(core::mem::size_of::<LayoutOutput>() <= if cfg!(exact_item_order) { 96 } else { 88 });

impl LayoutOutput {
    /// The largest text size category in force on the box, or zero.
    pub fn text_limit(&self) -> u16 {
        #[cfg(exact_text_limit)]
        return self.text_limit.into();
        #[cfg(not(exact_text_limit))]
        0
    }
    #[inline]
    pub fn direction(&self) -> Direction {
        #[cfg(not(exact_packed_flow))]
        return self.direction;
        #[cfg(exact_packed_flow)]
        if self.flow & 1 == 0 {
            Direction::Ltr
        } else {
            Direction::Rtl
        }
    }
    #[inline]
    pub fn relative(&self) -> bool {
        #[cfg(not(exact_packed_flow))]
        return self.relative;
        #[cfg(exact_packed_flow)]
        return self.flow & 2 != 0;
    }
    /// Whether a dial has changed the box's paint, which no other field shows.
    pub(crate) fn dialled(&self) -> bool {
        #[cfg(all(exact_dials, not(exact_packed_flow)))]
        return self.dial != 0;
        #[cfg(all(exact_dials, exact_packed_flow))]
        return self.flow >> 2 != 0;
        #[cfg(not(exact_dials))]
        false
    }
    // Bits 4 and 5 distinguish ordinary sticky boxes, a field at zero top,
    // and a box that also meets the drawn header constraints (LLP 1263.004).
    pub(super) const STICKY: u8 = 1 << 4;
    pub(super) const STICKY_FIELD_TOP: u8 = 1 << 5;
    pub(super) const STICKY_BOX_TOP: u8 = Self::STICKY | Self::STICKY_FIELD_TOP;
    pub(super) const PINNED_BOTTOM: u8 = 1 << 6;
    /// Keep demand changes visible even when the image frame stays the same.
    pub const IMAGE_SIZE: u8 = 1 << 7;
    /// Any other node has its clip here, which a state can change without moving a box.
    const CLIPS: u8 = Self::IMAGE_SIZE;

    /// A height change moves the top edge of an absolute box with only a bottom inset.
    #[cfg(exact_native)]
    pub fn pinned_bottom(&self) -> bool {
        self.appearance & Self::PINNED_BOTTOM != 0
    }

    pub(crate) fn wire_size(self) -> usize {
        38 + usize::from(self.precise.is_some()) * 20
            + usize::from(self.has_presentation()) * 5
            + usize::from(self.text.start != Default::default()) * 7
            + usize::from(cfg!(exact_typography)) * 4
            + self.text.face.wire_size(self.text.ink_flags())
    }
    /// The first line's baseline in points as bits, which a host's text style is given.
    #[cfg(exact_typography)]
    pub fn first_line(self) -> u32 {
        self.content_baseline
    }
    /// Its `order` as a flex or grid item. An absolutely positioned child is none, and
    /// paints as if its `order` were 0 (CSS Flexible Box Layout 1, §4.1).
    pub fn order(self) -> i32 {
        #[cfg(exact_item_order)]
        return self.order;
        #[cfg(not(exact_item_order))]
        0
    }
    /// The clip a host draws a scroll container's children in and its furthest
    /// offsets, from this record and the scroll bounds beside it.
    pub fn scroll_port(self, extended: Option<Extended>) -> ScrollPort {
        let s = extended.and_then(|e| e.scroll()).unwrap_or(ScrollBounds {
            width: self.rect.width,
            height: self.rect.height,
            overflow_width: self.rect.width,
            overflow_height: self.rect.height,
            overflow_bottom: self.rect.height,
            ..ScrollBounds::default()
        });
        let (horizontal_maximum, maximum) = s.travel();
        ScrollPort {
            left: points(s.left),
            top: points(s.top),
            width: points(s.width),
            height: points(s.height),
            horizontal_maximum,
            maximum,
            padding: s.padding.map(points),
        }
    }
    pub(crate) fn has_presentation(self) -> bool {
        self.text != Default::default() || self.relative() || self.appearance != 0
    }
    #[inline]
    pub fn sticky_top_edge(self) -> bool {
        self.appearance & Self::STICKY_BOX_TOP == Self::STICKY_BOX_TOP
    }
    #[cfg(exact_native)]
    pub fn sticky_field_top(self) -> bool {
        self.appearance & Self::STICKY_FIELD_TOP != 0
    }
    #[inline]
    pub fn sticky(self) -> bool {
        self.appearance & Self::STICKY_BOX_TOP != 0
    }
}

impl LayoutRow {
    #[cfg(test)]
    pub(super) fn output(&self) -> LayoutOutput {
        self.output_with_style(&self.style.get())
    }
    fn sticky_flags(&self, style: &ComputedStyle) -> u8 {
        use StyleValue::{Auto, Calc, Length, Percent, Points};
        if style.position != 3 {
            0
        } else if matches!(style.insets, [Length(0), Auto, Auto, Auto])
            && matches!(style.margin, [Length(0), _, Length(0), _])
        {
            LayoutOutput::STICKY_BOX_TOP
        } else if cfg!(exact_native)
            && self.kind == LayoutKind::Field
            && match style.insets[0] {
                Length(0) | Percent(0) => true,
                Points(bits) => f32::from_bits(bits) == 0.,
                Calc(c) => c.length == 0 && c.basis_points == 0,
                _ => false,
            }
        {
            LayoutOutput::STICKY_FIELD_TOP
        } else {
            LayoutOutput::STICKY
        }
    }
    pub(super) fn output_with_style(&self, style: &ComputedStyle) -> LayoutOutput {
        use StyleValue::Auto;
        let pinned_bottom = cfg!(exact_native)
            && style.position == 2
            && style.insets[0] == Auto
            && style.insets[2] != Auto;
        let image = self.kind == LayoutKind::Image;
        let measure = ANDROID_IMAGE_SIZES && image;
        let (text, font_size) = (style.text, style.font_size);
        #[cfg(exact_text_fit)]
        let (text, font_size) = match self.shrunk {
            0 => (text, font_size),
            shrunk => (text.resized(), shrunk),
        };
        LayoutOutput {
            precise: None,
            #[cfg(exact_typography)]
            content_baseline: self.content_baseline,
            #[cfg(exact_item_order)]
            order: match style.position {
                2 | 4 => 0,
                _ => style.order(),
            },
            #[cfg(exact_fixed_boxes)]
            fixed: style.position == 4,
            #[cfg(exact_theme_modes)]
            mode: style.mode,
            #[cfg(exact_text_limit)]
            text_limit: style.text_limit() as u8,
            #[cfg(exact_packed_flow)]
            flow: {
                let flow = style.direction as u8 | (u8::from(style.relative) << 1);
                #[cfg(exact_dials)]
                let flow = flow | self.dial << 2;
                flow
            },
            #[cfg(all(exact_dials, not(exact_packed_flow)))]
            dial: self.dial,
            text,
            appearance: style.appearance
                | (u8::from(style.appearance != 0 && style.written(StylePropId::APPEARANCE)) << 3)
                | self.sticky_flags(style)
                | (u8::from(pinned_bottom) * LayoutOutput::PINNED_BOTTOM)
                | (u8::from(measure && style.needs_image_size()) * LayoutOutput::IMAGE_SIZE)
                | (u8::from(!image && style.clips()) * LayoutOutput::CLIPS),
            #[cfg(not(exact_packed_flow))]
            relative: style.relative,
            parent: self.parent,
            rect: self.rect,
            baseline: self.baseline,
            color: style.color,
            dark: style.dark,
            font_size,
            #[cfg(not(exact_packed_flow))]
            direction: style.direction,
            display: style.display,
        }
    }
    pub(super) fn extended(
        &self,
        borders: Option<BorderReader>,
        seam: &LayoutSeam,
    ) -> Option<Extended> {
        self.extended_with_style(&self.style.get(), borders, seam)
    }
    fn snap_spacing(&self) -> u8 {
        #[cfg(exact_native)]
        return u8::from(self.respaced) * SNAP_SPACING;
        #[cfg(not(exact_native))]
        0
    }
    pub(super) fn extended_with_style(
        &self,
        style: &ComputedStyle,
        borders: Option<BorderReader>,
        seam: &LayoutSeam,
    ) -> Option<Extended> {
        let (waivers, _, route) = if cfg!(exact_native) {
            style.safe_area_policy()
        } else {
            Default::default()
        };
        let e = Extended {
            paint_body: if self.reads_body {
                seam.body.limited(style.text_limit()).points().to_bits()
            } else {
                0
            },
            border: borders.map_or_else(Default::default, |read| read(style)),
            bounds: match self.interior.as_deref() {
                Some([LayoutInterior::Scroll(bounds)]) => *bounds,
                interior => {
                    let mut bounds = ScrollBounds::default();
                    if let Some([LayoutInterior::FieldInsets(edges)]) = interior {
                        bounds.padding = *edges;
                    } else {
                        bounds.padding = route.map(i32::from);
                    }
                    #[cfg(exact_run_room)]
                    if self.room != [0; 2] {
                        // An image in a paragraph has no box, so its size goes with the room.
                        let size = |side| match (self.kind, side) {
                            (LayoutKind::Image, StyleValue::Length(units)) => units,
                            _ => 0,
                        };
                        let (height, width) = (size(style.height), size(style.width));
                        bounds.padding = [height, self.room[1], width, self.room[0]];
                    }
                    #[cfg(all(exact_native, exact_android_canvas))]
                    if matches!(self.kind, LayoutKind::Field | LayoutKind::TextArea) {
                        [bounds.top, _, bounds.overflow_bottom, _] = style.scroll_margins();
                    }
                    // A native title has no scroll port. Keep its limit in the unused
                    // width so a change reaches the host even at identical bounds.
                    #[cfg(all(exact_native, exact_text_fit))]
                    if let Some(limit) = style.text_fit() {
                        let parent = || self.parent.and_then(|id| seam.rows.get(id));
                        if self.kind == LayoutKind::Button
                            || self.kind == LayoutKind::Text
                                && parent().is_some_and(|p| p.kind == LayoutKind::Button)
                        {
                            bounds.width = limit.to_bits() as i32;
                        }
                    }
                    bounds
                }
            },
            typography: crate::style_ir::TypographyRows {
                #[cfg(exact_decoration_ink)]
                line_inks: self.line_inks,
                ..style.typography()
            },
            interactive: style.interactive(),
            #[cfg(exact_typography)]
            decoration: style.effective_decoration(),
            snap: style.snap(),
            edge_flags: self.edge_flags(style)
                | u8::from(waivers & 4 != 0) * IGNORES_BOTTOM
                | self.snap_spacing(),
        };
        (e.bits() != 0 || e.has_extra()).then_some(e)
    }
}
