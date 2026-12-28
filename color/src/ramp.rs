//! The colours along a gradient, as a native painter takes them: 8-bit sRGB stops that it
//! mixes unpremultiplied.

use crate::{linear_to_srgb, mix, HueMethod, Interpolation, Wide};
use alloc::{boxed::Box, vec, vec::Vec};
use libm::{round, roundf};

impl crate::Rgba8 {
    /// `0xRRGGBBAA`.
    pub fn packed(self) -> u32 {
        u32::from_be_bytes([self.r, self.g, self.b, round(self.a * 255.0) as u8])
    }
}

/// `c`, extended linear sRGB with alpha `a`, encoded and clipped to `0xRRGGBBAA`.
pub fn packed(c: [f64; 3], a: f64) -> u32 {
    let [r, g, b] = c.map(|v| round(linear_to_srgb(v).clamp(0.0, 1.0) * 255.0) as u8);
    u32::from_be_bytes([r, g, b, round(a * 255.0) as u8])
}

/// The stops of one appearance mixed in `how`, sampled at positions 0–1. `map` takes each
/// position with its extended linear sRGB and alpha.
pub fn sampled<T>(
    stops: &[(f32, Wide)],
    how: Interpolation,
    mut map: impl FnMut(f32, [f64; 3], f64) -> T,
) -> Vec<T> {
    const STEPS: usize = 16;
    let missing = |w: &Wide| w.missing.contains(&true);
    let mut exact_len = 0usize;
    for (i, &(at, c)) in stops.iter().enumerate() {
        let has_prev = i > 0;
        let next = stops.get(i + 1);
        if has_prev && missing(&c) {
            exact_len += 1;
        }
        if next.is_some() || !has_prev || !missing(&c) {
            exact_len += 1;
        }
        if let Some(&(end, n)) = next {
            if end > at && (c != n || how.hue == HueMethod::Longer) {
                exact_len += STEPS - 1;
            }
        }
    }
    if stops.first().is_some_and(|s| s.0 > 0.0) {
        exact_len += 1;
    }
    if stops.last().is_some_and(|s| s.0 < 1.0) {
        exact_len += 1;
    }
    let mut out = Vec::with_capacity(exact_len);
    // Before the first stop and after the last, the line is that stop's
    // colour (CSS Images 4 §3.5.2): its colour in the segment it ends,
    // a missing component already the other end's.
    let mut last = (0.0f32, [0.0f64; 3], 0.0f64);
    let mut push_stop = |at: f32, v: [f64; 3], a: f64| {
        if out.is_empty() && at > 0.0 {
            out.push(map(0.0, v, a));
        }
        last = (at, v, a);
        out.push(map(at, v, a));
    };
    for (i, &(at, c)) in stops.iter().enumerate() {
        let previous = i.checked_sub(1).map(|p| stops[p].1);
        let next = stops.get(i + 1).map(|s| s.1);
        if let Some(p) = previous.filter(|_| missing(&c)) {
            let (v, a) = mix(&p, &c, 1.0, how);
            push_stop(at, v, a);
        }
        match next {
            Some(n) if missing(&c) => {
                let (v, a) = mix(&c, &n, 0.0, how);
                push_stop(at, v, a);
            }
            None if previous.is_some() && missing(&c) => {}
            _ => push_stop(at, c.linear_srgb(), c.alpha),
        }
        let Some(&(end, n)) = stops.get(i + 1) else {
            continue;
        };
        if end <= at || (c == n && how.hue != HueMethod::Longer) {
            continue;
        }
        for k in 1..STEPS {
            let t = k as f64 / STEPS as f64;
            let (v, a) = mix(&c, &n, t, how);
            push_stop(at + (end - at) * t as f32, v, a);
        }
    }
    if !out.is_empty() && last.0 < 1.0 {
        out.push(map(1.0, last.1, last.2));
    }
    out
}

/// Stops for an interpolator that mixes unpremultiplied colour (Core
/// Graphics, Core Animation, tiny-skia), made to look as CSS's premultiplied
/// mix does: a transparent stop takes each neighbour's hue on that side, so
/// `transparent → white` never passes through grey; a stretch between two
/// different partial alphas is sampled in premultiplied space.
pub fn premultiplied(stops: &[(f32, u32)]) -> Vec<(f32, u32)> {
    const STEPS: usize = 8;
    let rgb = |c: u32| c & !0xff;
    let alpha = |c: u32| c as u8;
    let mut exact_len = 0usize;
    for (i, &(_, c)) in stops.iter().enumerate() {
        let prev = i.checked_sub(1).map(|p| stops[p].1);
        let next = stops.get(i + 1).map(|n| n.1);
        exact_len += 1;
        if alpha(c) == 0 {
            let left = prev.or(next).map_or(c, |n| rgb(n));
            let right = next.map_or(left, |n| rgb(n));
            if right != left {
                exact_len += 1;
            }
        }
        if let Some(n) = next {
            if alpha(c) != 0 && alpha(n) != 0 && alpha(c) != alpha(n) && rgb(c) != rgb(n) {
                exact_len += STEPS - 1;
            }
        }
    }
    let mut out = Vec::with_capacity(exact_len);
    for (i, &(at, c)) in stops.iter().enumerate() {
        let prev = i.checked_sub(1).map(|p| stops[p].1);
        let next = stops.get(i + 1).map(|n| n.1);
        if alpha(c) == 0 {
            let left = prev.or(next).map_or(c, |n| rgb(n));
            let right = next.map_or(left, |n| rgb(n));
            out.push((at, left));
            if right != left {
                out.push((at, right));
            }
        } else {
            out.push((at, c));
        }
        let Some(&(end, n)) = stops.get(i + 1) else {
            continue;
        };
        if alpha(c) == 0 || alpha(n) == 0 || alpha(c) == alpha(n) || rgb(c) == rgb(n) {
            continue;
        }
        for k in 1..STEPS {
            let t = k as f32 / STEPS as f32;
            let a = alpha(c) as f32 + (alpha(n) as f32 - alpha(c) as f32) * t;
            let ([cr, cg, cb, ca], [nr, ng, nb, na]) = (c.to_be_bytes(), n.to_be_bytes());
            let channel = |x: u8, y: u8| {
                let premul = x as f32 * ca as f32 * (1.0 - t) + y as f32 * na as f32 * t;
                roundf(premul / a).clamp(0.0, 255.0) as u8
            };
            let mixed = [
                channel(cr, nr),
                channel(cg, ng),
                channel(cb, nb),
                roundf(a) as u8,
            ];
            out.push((at + (end - at) * t, u32::from_be_bytes(mixed)));
        }
    }
    out
}

/// The ramp that a host paints for the stops of one appearance: at most `most` binary32
/// positions, each with its `0xRRGGBBAA`. None where the stops need more.
pub fn baked(stops: &[(f32, Wide)], how: Interpolation, most: usize) -> Option<Box<[[u32; 2]]>> {
    let ramp = premultiplied(&sampled(stops, how, |at, c, a| (at, packed(c, a))));
    thinned(&ramp, stops.iter().map(|s| s.0), most)
}

/// `ramp` in at most `most` entries, with the end colours and both sides of each stop kept.
/// Samples between coincident stops have no width on the painted line.
pub fn thinned(
    ramp: &[(f32, u32)],
    stops: impl Iterator<Item = f32>,
    most: usize,
) -> Option<Box<[[u32; 2]]>> {
    let encode = |&(at, c): &(f32, u32)| [at.to_bits(), c];
    if ramp.len() < 2 {
        return None;
    }
    if ramp.len() <= most {
        return Some(ramp.iter().map(encode).collect());
    }
    let mut keep = vec![0, ramp.len() - 1];
    for at in stops {
        let first = ramp.partition_point(|s| s.0 < at);
        let end = ramp.partition_point(|s| s.0 <= at);
        if first == end {
            return None;
        }
        keep.extend([first, end - 1]);
    }
    keep.sort_unstable();
    keep.dedup();
    if keep.len() > most {
        return None;
    }
    // Split the stretches with the most remaining interpolation samples.
    while keep.len() < most {
        let Some((i, pair)) = keep
            .windows(2)
            .enumerate()
            .filter(|(_, w)| w[1] > w[0] + 1 && ramp[w[0]].0 < ramp[w[1]].0)
            .max_by_key(|(_, w)| w[1] - w[0])
        else {
            break;
        };
        keep.insert(i + 1, (pair[0] + pair[1]) / 2);
    }
    Some(keep.into_iter().map(|i| encode(&ramp[i])).collect())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn transparent_takes_its_neighbours_hue_on_each_side() {
        const WHITE: u32 = 0xffffffff;
        const RED: u32 = 0xff0000ff;
        let ramp = premultiplied(&[(0.0, 0), (1.0, WHITE)]);
        assert_eq!(ramp, [(0.0, 0xffffff00), (1.0, WHITE)]);
        // In the middle, one position, two hues: red's side, then white's.
        let ramp = premultiplied(&[(0.0, RED), (0.5, 0), (1.0, WHITE)]);
        let middle = [(0.5, 0xff000000), (0.5, 0xffffff00)];
        assert_eq!(ramp, [&[(0.0, RED)], &middle[..], &[(1.0, WHITE)]].concat());
        // Two partial alphas of different hues are sampled premultiplied: the
        // mix leans to the more opaque end, never to grey.
        let ramp = premultiplied(&[(0.0, 0xff000040), (1.0, 0x0000ffff)]);
        assert_eq!(ramp.len(), 9);
        // premultiplied: r = 255*64*.5 / 159.5 ≈ 51, b = 255*255*.5 / 159.5 ≈ 204
        assert_eq!(ramp[4], (0.5, 0x3300cca0));
    }
}
