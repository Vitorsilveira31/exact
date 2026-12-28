//! The resolved run face. The compact scene encodes only non-initial components.
use alloc::vec::Vec;

#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TextFace {
    pub family: u16,
    pub slant: u8,
    /// Bit 0 is `tabular-nums` and the two bits above hold `font-variant-caps`. Bit 3 asks for
    /// the filled form of an image's symbol, and the two bits above it
    /// hold `-exact-allows-tightening`.
    pub numeric: u8,
}

/// The family of a heading or a button's label in an app that Exact draws (LLP 1172.023.007 D4).
/// It holds only where no other family does, and no stack of a plan has its number.
pub const TITLE_FAMILY: u16 = u16::MAX;

impl TextFace {
    fn mask(self, ink: u8) -> u8 {
        u8::from(self.family != 0)
            | u8::from(self.slant != 0) << 1
            | u8::from(self.numeric != 0) << 2
            | ink
    }
    pub(crate) fn wire_size(self, ink: u8) -> usize {
        usize::from(self.mask(ink) != 0)
            + 2 * usize::from(self.family != 0)
            + usize::from(self.slant != 0)
            + usize::from(self.numeric != 0)
            + 4 * usize::from(ink & 16 != 0)
    }
    pub(crate) fn encode(self, ink: u8, dark: u32, into: &mut Vec<u8>) {
        let mask = self.mask(ink);
        if mask == 0 {
            return;
        }
        into.push(mask);
        if self.family != 0 {
            into.extend_from_slice(&self.family.to_le_bytes());
        }
        if self.slant != 0 {
            into.push(self.slant);
        }
        if self.numeric != 0 {
            into.push(self.numeric);
        }
        if ink & 16 != 0 {
            into.extend_from_slice(&dark.to_le_bytes());
        }
    }
}
