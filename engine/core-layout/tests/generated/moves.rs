//! Edits of the insets of absolutely positioned boxes, which the driver can apply alone.
use super::*;
use StylePropId as P;
use StyleValue::{Auto, Keyword, Length};

const AXES: [([StylePropId; 2], StylePropId); 2] = [
    ([P::LEFT, P::RIGHT], P::WIDTH),
    ([P::TOP, P::BOTTOM], P::HEIGHT),
];
const ABSOLUTE: (StylePropId, StyleValue) = (P::POSITION, Keyword(2));

fn set(style: &mut Vec<(StylePropId, StyleValue)>, property: StylePropId, value: StyleValue) {
    style.retain(|&(p, _)| p != property);
    style.push((property, value));
}

/// Moves a positioned box, or positions one: from one side or, stretched or not, from both.
/// Some also reach into the safe area, which the driver observes. Most are containers in a
/// positioned box, since only those can move without a layout of their own.
pub fn edit(bits: &mut Bits, items: &[Item], coverage: &mut Coverage) -> Option<Op> {
    let of = |want: &dyn Fn(&Item) -> bool| -> Vec<usize> {
        let alive = (0..items.len()).filter(|&at| items[at].alive);
        alive.filter(|&at| want(&items[at])).collect()
    };
    let positioned = |item: &Item| item.style.iter().any(|&(p, _)| p == P::POSITION);
    let plain = |item: &Item| item.kind == LayoutKind::Container && item.parent.is_some();
    let any = bits.next(4) == 0;
    let placed = of(&|item| item.style.contains(&ABSOLUTE) && (any || plain(item)));
    if !placed.is_empty() && bits.next(5) != 0 {
        let at = placed[bits.next(placed.len())];
        coverage.edits[21] += 1;
        return Some(Op::Restyle(at, moved(bits, &items[at].style)));
    }
    let from = of(&|item| any || plain(item) && !item.style.contains(&ABSOLUTE));
    let mut at = *from.get(bits.next(from.len()))?;
    let around = items[at].parent.filter(|&up| !positioned(&items[up]));
    if let Some(up) = around.filter(|_| bits.next(4) != 0) {
        at = up;
        let mut style = items[at].style.clone();
        set(&mut style, P::POSITION, Keyword(1));
        return Some(Op::Restyle(at, style));
    }
    let mut style = items[at].style.clone();
    set(&mut style, ABSOLUTE.0, ABSOLUTE.1);
    for (sides, size) in AXES {
        let how = bits.next(5);
        for (i, side) in sides.into_iter().enumerate() {
            let value = if how == i { Auto } else { length(bits) };
            set(&mut style, side, value);
        }
        match how {
            0..=2 => set(&mut style, size, Length([20, 35][bits.next(2)] * 64)),
            _ => set(&mut style, size, Auto),
        }
    }
    if bits.next(5) == 0 {
        set(&mut style, P::SAFE_AREA, Keyword(15));
    }
    Some(Op::Restyle(at, style))
}

fn length(bits: &mut Bits) -> StyleValue {
    Length([0, 3, 7, 12, 40, -5][bits.next(6)] * 64)
}

/// The style with other insets: mostly pixels for pixels, else some of them from or to `auto`.
fn moved(bits: &mut Bits, style: &[(StylePropId, StyleValue)]) -> Vec<(StylePropId, StyleValue)> {
    let mut style = style.to_vec();
    let ends = bits.next(6) == 0;
    for side in AXES.into_iter().flat_map(|(sides, _)| sides) {
        let was = style.iter().rev().find(|(p, _)| *p == side);
        let pixels = was.is_some_and(|(_, v)| v.is_pixels());
        if ends && bits.next(2) == 0 {
            let value = if pixels { Auto } else { length(bits) };
            set(&mut style, side, value);
        } else if pixels && bits.next(3) != 0 {
            let value = length(bits);
            set(&mut style, side, value);
        }
    }
    style
}
