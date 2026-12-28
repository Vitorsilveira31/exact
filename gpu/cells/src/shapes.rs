//! U+2500 to U+259F, drawn to fill a cell exactly, so that neighbours join.

/// The weight of each line character's four arms, from U+2500: two bits each for up, right,
/// down and left, from the high bits. 0 is none, 1 light, 2 heavy and 3 double. A dashed line
/// has the arms of the whole one. The arcs and diagonals have none here.
#[rustfmt::skip]
const ARMS: [u8; 128] = [
    0x11, 0x22, 0x44, 0x88, 0x11, 0x22, 0x44, 0x88, 0x11, 0x22, 0x44, 0x88, 0x14, 0x24, 0x18, 0x28,
    0x05, 0x06, 0x09, 0x0a, 0x50, 0x60, 0x90, 0xa0, 0x41, 0x42, 0x81, 0x82, 0x54, 0x64, 0x94, 0x58,
    0x98, 0xa4, 0x68, 0xa8, 0x45, 0x46, 0x85, 0x49, 0x89, 0x86, 0x4a, 0x8a, 0x15, 0x16, 0x25, 0x26,
    0x19, 0x1a, 0x29, 0x2a, 0x51, 0x52, 0x61, 0x62, 0x91, 0x92, 0xa1, 0xa2, 0x55, 0x56, 0x65, 0x66,
    0x95, 0x59, 0x99, 0x96, 0xa5, 0x5a, 0x69, 0xa6, 0x6a, 0x9a, 0xa9, 0xaa, 0x11, 0x22, 0x44, 0x88,
    0x33, 0xcc, 0x34, 0x1c, 0x3c, 0x07, 0x0d, 0x0f, 0x70, 0xd0, 0xf0, 0x43, 0xc1, 0xc3, 0x74, 0xdc,
    0xfc, 0x47, 0xcd, 0xcf, 0x37, 0x1d, 0x3f, 0x73, 0xd1, 0xf3, 0x77, 0xdd, 0xff, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x01, 0x40, 0x10, 0x04, 0x02, 0x80, 0x20, 0x08, 0x21, 0x48, 0x12, 0x84,
];

struct Mask {
    size: [i32; 2],
    pixels: Vec<u8>,
}
impl Mask {
    /// Fills `along` by `across`, where `axis` 0 runs along x and 1 along y.
    fn fill(&mut self, axis: usize, along: [i32; 2], across: [i32; 2], value: u8) {
        let (x, y) = if axis == 0 {
            (along, across)
        } else {
            (across, along)
        };
        let [width, height] = self.size;
        for y in y[0].max(0)..y[1].min(height) {
            for x in x[0].max(0)..x[1].min(width) {
                self.pixels[(y * width + x) as usize] = value;
            }
        }
    }
    /// Sets each pixel's coverage from the distance between its centre and a line's middle.
    fn trace(&mut self, thick: i32, distance: impl Fn(f32, f32) -> f32) {
        for (i, pixel) in self.pixels.iter_mut().enumerate() {
            let (x, y) = (i as i32 % self.size[0], i as i32 / self.size[0]);
            let away = distance(x as f32 + 0.5, y as f32 + 0.5);
            *pixel = ((thick as f32 / 2.0 + 0.5 - away).clamp(0.0, 1.0) * 255.0).round() as u8;
        }
    }
}

/// The coverage of `character` in a cell of `size` pixels, or None for one that a font draws.
/// `thick` is the width of a light line.
pub(crate) fn draw(character: u32, size: [u32; 2], thick: u32) -> Option<Vec<u8>> {
    let size = size.map(|n| n as i32);
    let mut mask = Mask {
        size,
        pixels: vec![0; (size[0] * size[1]) as usize],
    };
    let thick = thick as i32;
    match character {
        0x256d..=0x2570 => arc(&mut mask, character, thick),
        0x2571..=0x2573 => diagonal(&mut mask, character, thick),
        0x2500..=0x257f => {
            let arms = ARMS[(character - 0x2500) as usize];
            lines(&mut mask, [6, 4, 2, 0].map(|at| arms >> at & 3), thick);
            let dashes = match character {
                0x2504..=0x2507 => 3,
                0x2508..=0x250b => 4,
                0x254c..=0x254f => 2,
                _ => 0,
            };
            let axis = usize::from(arms & 0xcc != 0);
            for dash in 1..=dashes {
                let end = size[axis] * dash / dashes;
                let gap = (size[axis] / dashes / 3).max(1);
                mask.fill(axis, [end - gap, end], [0, size[1 - axis]], 0);
            }
        }
        0x2580..=0x259f => block(&mut mask, character),
        _ => return None,
    }
    Some(mask.pixels)
}

/// Draws the arms up, right, down and left. A double line is a wide one with its middle cut
/// out, so the corners of two double lines come out open.
fn lines(mask: &mut Mask, arms: [u8; 4], thick: i32) {
    // How much wider than a light line each side of a weight is.
    let grow = |weight: u8| [0, 0, (thick + 1) / 2, thick][weight as usize];
    let light = mask
        .size
        .map(|n| [(n - thick) / 2, (n - thick) / 2 + thick]);
    let mut arm = |i: usize, grown: i32, value: u8| {
        let axis = 1 - i % 2;
        let (along, across) = (light[axis], light[1 - axis]);
        let sides = [arms[(i + 1) % 4], arms[(i + 3) % 4]];
        // A single line that only touches a double one stops at its near side.
        let past = if sides == [3, 3] && arms[(i + 2) % 4] == 0 && arms[i] != 3 {
            -thick
        } else if value == 0 {
            0
        } else {
            grow(sides[0].max(sides[1]))
        };
        let along = if i == 1 || i == 2 {
            [along[0] - past, mask.size[axis]]
        } else {
            [0, along[1] + past]
        };
        mask.fill(axis, along, [across[0] - grown, across[1] + grown], value);
    };
    let double = |i: &usize| arms[*i] == 3;
    (0..4).filter(double).for_each(|i| arm(i, thick, 255));
    (0..4).filter(double).for_each(|i| arm(i, 0, 0));
    for i in (0..4).filter(|&i| matches!(arms[i], 1 | 2)) {
        arm(i, grow(arms[i]), 255);
    }
}

/// A quarter circle between two straight ends that meet the light lines of the neighbours.
fn arc(mask: &mut Mask, character: u32, thick: i32) {
    let middle = mask
        .size
        .map(|n| ((n - thick) / 2) as f32 + thick as f32 / 2.0);
    let [right, down] = [
        [1.0, 1.0],   // ╭
        [-1.0, 1.0],  // ╮
        [-1.0, -1.0], // ╯
        [1.0, -1.0],  // ╰
    ][(character - 0x256d) as usize];
    // The straight ends start inside the cell, so its edge pixels are whole.
    let radius = (mask.size[0].min(mask.size[1]) / 2 - 1).max(0) as f32;
    mask.trace(thick, |x, y| {
        let (x, y) = ((x - middle[0]) * right, (y - middle[1]) * down);
        if x >= radius {
            y.abs()
        } else if y >= radius {
            x.abs()
        } else {
            ((x - radius).hypot(y - radius) - radius).abs()
        }
    });
}

fn diagonal(mask: &mut Mask, character: u32, thick: i32) {
    let [width, height] = mask.size.map(|n| n as f32);
    let length = width.hypot(height);
    mask.trace(thick, |x, y| {
        let rising = (x * height + y * width - width * height).abs() / length;
        let falling = (x * height - y * width).abs() / length;
        match character {
            0x2571 => rising,
            0x2572 => falling,
            _ => rising.min(falling),
        }
    });
}

fn block(mask: &mut Mask, character: u32) {
    let [width, height] = mask.size;
    let eighths = |length: i32, n: u32| (length * n as i32 + 4) / 8;
    let mut fill = |x, y, value| mask.fill(0, x, y, value);
    match character {
        0x2580 => fill([0, width], [0, eighths(height, 4)], 255),
        0x2581..=0x2588 => {
            let top = eighths(height, 0x2588 - character);
            fill([0, width], [top, height], 255);
        }
        0x2589..=0x258f => {
            let right = eighths(width, 0x2590 - character);
            fill([0, right], [0, height], 255);
        }
        0x2590 => fill([eighths(width, 4), width], [0, height], 255),
        0x2591..=0x2593 => {
            let shade = [64, 128, 192][(character - 0x2591) as usize];
            fill([0, width], [0, height], shade);
        }
        0x2594 => fill([0, width], [0, eighths(height, 1)], 255),
        0x2595 => fill([eighths(width, 7), width], [0, height], 255),
        _ => {
            // One bit each for upper left, upper right, lower left and lower right.
            let quarters = [4, 8, 1, 13, 9, 7, 11, 2, 6, 14][(character - 0x2596) as usize];
            let (x, y) = (eighths(width, 4), eighths(height, 4));
            for (bit, across, down) in [
                (1, [0, x], [0, y]),
                (2, [x, width], [0, y]),
                (4, [0, x], [y, height]),
                (8, [x, width], [y, height]),
            ] {
                if quarters & bit != 0 {
                    fill(across, down, 255);
                }
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const SIZES: [[u32; 2]; 3] = [[8, 16], [16, 33], [23, 47]];

    fn drawn(character: u32, size: [u32; 2]) -> Vec<u8> {
        draw(character, size, (size[0] + 4) / 8).unwrap()
    }
    /// The coverage along one side of a cell: up, right, down or left.
    fn side(pixels: &[u8], [width, height]: [u32; 2], side: usize) -> Vec<u8> {
        let at = |x: u32, y: u32| pixels[(y * width + x) as usize];
        match side {
            0 => (0..width).map(|x| at(x, 0)).collect(),
            1 => (0..height).map(|y| at(width - 1, y)).collect(),
            2 => (0..width).map(|x| at(x, height - 1)).collect(),
            _ => (0..height).map(|y| at(0, y)).collect(),
        }
    }

    #[test]
    fn an_arm_reaches_its_edge_as_the_plain_line_of_its_weight_does() {
        for size in SIZES {
            for character in (0x2500..0x2580)
                .filter(|c| !matches!(c, 0x2504..=0x250b | 0x254c..=0x254f | 0x2571..=0x2573))
            {
                let arms = match character {
                    0x256d => 0x14,
                    0x256e => 0x05,
                    0x256f => 0x41,
                    0x2570 => 0x50,
                    _ => ARMS[(character - 0x2500) as usize],
                };
                let pixels = drawn(character, size);
                for i in 0..4 {
                    let weight = arms >> (6 - 2 * i) & 3;
                    let plain = [[0x2502, 0x2503, 0x2551], [0x2500, 0x2501, 0x2550]][i % 2];
                    let expected = match weight {
                        0 => vec![0; side(&pixels, size, i).len()],
                        _ => side(&drawn(plain[weight as usize - 1], size), size, i),
                    };
                    let what = char::from_u32(character).unwrap();
                    assert_eq!(
                        side(&pixels, size, i),
                        expected,
                        "{what} side {i} at {size:?}"
                    );
                }
            }
        }
    }

    #[test]
    fn a_dashed_line_is_the_whole_one_with_gaps_along_it() {
        for size in SIZES {
            for character in (0x2504..=0x250b).chain(0x254c..=0x254f) {
                let (dashed, whole) = (
                    drawn(character, size),
                    drawn(0x2500 + (character & 3), size),
                );
                let axis = (character as usize & 2) / 2;
                let part = |pixels: &[u8], along: u32| -> Vec<u8> {
                    let at = |across| [(along, across), (across, along)][axis];
                    let pixel = |(x, y)| pixels[(y * size[0] + x) as usize];
                    (0..size[1 - axis]).map(|n| pixel(at(n))).collect()
                };
                let what = char::from_u32(character).unwrap();
                let solid: Vec<bool> = (0..size[axis])
                    .map(|along| {
                        let (seen, whole) = (part(&dashed, along), part(&whole, along));
                        let gap = seen.iter().all(|p| *p == 0);
                        assert!(gap || seen == whole, "{what} at {along} of {size:?}");
                        !gap
                    })
                    .collect();
                let gaps = solid.windows(2).filter(|pair| pair[0] && !pair[1]).count();
                let dashes = match character {
                    0x2504..=0x2507 => 3,
                    0x2508..=0x250b => 4,
                    _ => 2,
                };
                assert_eq!(gaps, dashes, "{what} at {size:?}");
            }
        }
    }

    #[test]
    fn junctions_of_double_lines_stay_open() {
        let picture = |character| {
            let pixels = draw(character, [9, 9], 1).unwrap();
            let line = |row: &[u8]| -> String {
                let ink = |p: &u8| if *p == 0 { '.' } else { '#' };
                row.iter().map(ink).collect()
            };
            pixels.chunks(9).map(line).collect::<Vec<_>>()
        };
        let (open, line, both) = ("...#.#...", "#########", "####.####");
        assert_eq!(
            picture(0x256c),
            [open, open, open, both, ".........", both, open, open, open]
        );
        let (left, tee) = ("...#.####", "...#.#...");
        assert_eq!(
            picture(0x2560),
            [tee, tee, tee, left, "...#.....", left, tee, tee, tee]
        );
        assert_eq!(picture(0x255f)[4], "...#.####");
        assert_eq!(picture(0x256b)[4], line);
        assert_eq!(
            picture(0x2554)[2..7],
            [
                ".........",
                "...######",
                "...#.....",
                "...#.####",
                "...#.#..."
            ]
        );
    }

    #[test]
    fn halves_and_quadrants_cover_the_cell_once() {
        for size in SIZES {
            for parts in [
                vec![0x2580, 0x2584],
                vec![0x258c, 0x2590],
                vec![0x2589, 0x2595],
                vec![0x2587, 0x2594],
                vec![0x2596, 0x2597, 0x2598, 0x259d],
                vec![0x259a, 0x259e],
                vec![0x2599, 0x259d],
                vec![0x259b, 0x2597],
                vec![0x259c, 0x2596],
                vec![0x259f, 0x2598],
            ] {
                let mut sum = vec![0u32; (size[0] * size[1]) as usize];
                for part in &parts {
                    let pixels = drawn(*part, size);
                    sum.iter_mut()
                        .zip(pixels)
                        .for_each(|(s, p)| *s += u32::from(p));
                }
                assert!(sum.iter().all(|s| *s == 255), "{parts:x?} at {size:?}");
            }
        }
    }
}
