//! The layers of a gradient background as `gradients/ExactGradients.kt` reads them. The library of the
//! widgets includes this file too, so an app and its widgets paint one gradient alike.

use exact_scene::{GradientRamp, LinearGradient};

/// Bits beside the count of a layer's stops, at most 16.
const RADIAL: u8 = 0x80;
const MORE: u8 = 0x40;

/// One layer: whether it is radial, its start and end, and its light and dark ramps.
pub type Layer<'a> = (bool, [f32; 4], [&'a GradientRamp; 2]);

/// The layers of a background, the bottom one first.
pub fn layers(row: &LinearGradient) -> impl Iterator<Item = Layer<'_>> {
    let bottom = (
        [row.start_x, row.start_y, row.end_x, row.end_y],
        [&row.light, &row.dark],
    );
    #[cfg(exact_background_layers)]
    let radial = row.radial;
    #[cfg(exact_background_layers)]
    let above = row.above[..row.above_count as usize].iter().map(|l| {
        let line = [l.start_x, l.start_y, l.end_x, l.end_y];
        (line, [&l.light, &l.dark])
    });
    #[cfg(not(exact_background_layers))]
    let (radial, above) = (0u32, None);
    std::iter::once(bottom)
        .chain(above)
        .enumerate()
        .map(move |(i, (line, ramps))| (radial >> i & 1 != 0, line, ramps))
}

/// The layers for the light or the dark scheme.
pub fn encode(buf: &mut Vec<u8>, row: &LinearGradient, dark: bool) {
    let mut rest = layers(row).peekable();
    while let Some((radial, line, ramps)) = rest.next() {
        for v in line {
            buf.extend_from_slice(&v.to_le_bytes());
        }
        let ramp = ramps[usize::from(dark)];
        let mut head = ramp.count as u8;
        if radial {
            head |= RADIAL;
        }
        if rest.peek().is_some() {
            head |= MORE;
        }
        buf.push(head);
        for stop in &ramp.stops[..ramp.count as usize] {
            buf.extend_from_slice(&stop.at.to_le_bytes());
            buf.extend_from_slice(&stop.rgba.rotate_right(8).to_le_bytes());
        }
    }
}
