//! A corner that reads `env(-exact-display-corner-radius)`.
use super::{Apply, PaintField, PaintOp, PaintValue};

/// `max(by * display + plus, least)`, with each number as the bits of an `f32`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DisplayRadius {
    pub by: u32,
    pub plus: u32,
    pub least: u32,
    /// The radius where the host reports no corner.
    pub without: u32,
    /// Whether `without` is a percentage of the box.
    pub percent: bool,
}

impl PaintOp {
    pub fn display(corner: u8, radius: DisplayRadius) -> Self {
        // The operands take all the room of an operation, so the reader knows its corner.
        const READERS: [[Apply; 2]; 4] = [
            [read::<0, false>, read::<0, true>],
            [read::<1, false>, read::<1, true>],
            [read::<2, false>, read::<2, true>],
            [read::<3, false>, read::<3, true>],
        ];
        Self::new(
            PaintField::Corner(corner),
            PaintValue::Display(radius),
            READERS[usize::from(corner)][usize::from(radius.percent)],
        )
    }
}

fn read<const CORNER: usize, const PERCENT: bool>(
    out: &mut super::PaintInputs,
    ahead: [u32; 2],
    behind: [u32; 2],
    basis: super::Basis,
) {
    let [by, plus] = ahead.map(f32::from_bits);
    let [least, without] = behind.map(f32::from_bits);
    let reported = basis.core.layout_env().and_then(|env| env.display_corner);
    out.corners[CORNER] = match reported {
        Some(display) => [(by * display + plus).max(least).min(f32::MAX); 2],
        None if PERCENT => super::percent_of(basis.size, without),
        None => [without; 2],
    };
    out.corners_written = true;
    out.concentric.watch();
}
