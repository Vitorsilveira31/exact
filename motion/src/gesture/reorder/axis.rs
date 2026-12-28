//! The solver uses [cross, main], with main increasing in list order.
//! Scroll travel, leading clip and slot distances are already logical.
//! Only root coordinates and screen translations need conversion.

/// Direction in which successive items appear on screen.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum ReorderAxis {
    /// Top to bottom, also used by mounted grids.
    #[default]
    Vertical,
    /// Left to right.
    Horizontal,
    /// Right to left.
    HorizontalRtl,
}

impl ReorderAxis {
    pub(super) fn point(self, x: f64, y: f64) -> [f64; 2] {
        match self {
            Self::Vertical => [x, y],
            Self::Horizontal => [y, x],
            Self::HorizontalRtl => [y, -x],
        }
    }

    pub(super) fn bounds(self, origin: &mut [f64; 2], size: &mut [f64; 2]) {
        *origin = self.point(origin[0], origin[1]);
        if self != Self::Vertical {
            size.swap(0, 1);
        }
        if self == Self::HorizontalRtl {
            origin[1] -= size[1];
        }
    }

    pub(super) fn screen(self, cross: f64, main: f64) -> [f64; 2] {
        match self {
            Self::Vertical => [cross, main],
            Self::Horizontal => [main, cross],
            Self::HorizontalRtl => [-main, cross],
        }
    }

    // The host places left edges. RTL offsets measure between right edges.
    pub(super) fn companion(self, offset: f64, held: f64, width: f64) -> f64 {
        match self {
            Self::HorizontalRtl => held - width - offset,
            _ => offset,
        }
    }

    pub(super) fn rect(self, [x, y, w, h]: [f64; 4]) -> [f64; 4] {
        match self {
            Self::Vertical => [x, y, w, h],
            Self::Horizontal => [y, x, h, w],
            Self::HorizontalRtl => [-y - h, x, h, w],
        }
    }
}
