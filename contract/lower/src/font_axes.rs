//! A face's axis ranges from its file's `fvar` table: `wght` and `wdth` for an
//! `@font-face` descriptor the declaration leaves `auto` (CSS Fonts 4 §4.5,
//! §4.6), and `opsz` for `font-optical-sizing`. @ref LLP 1019 D2.
//!
//! OpenType's table directory and `fvar` layout:
//! <https://learn.microsoft.com/en-us/typography/opentype/spec/otff>,
//! <https://learn.microsoft.com/en-us/typography/opentype/spec/fvar>.

/// A variable face's axis ranges in CSS units: weights, widths in percent, and text sizes in pixels.
#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub(crate) struct Axes {
    pub wght: Option<[f32; 2]>,
    pub wdth: Option<[f32; 2]>,
    pub opsz: Option<[f32; 2]>,
}

/// These ranges of an sfnt's `fvar`, or none for a static face; a file this
/// cannot read has none either.
pub(crate) fn read(bytes: &[u8]) -> Axes {
    fn u16_at(b: &[u8], at: usize) -> Option<u16> {
        Some(u16::from_be_bytes(b.get(at..at + 2)?.try_into().ok()?))
    }
    fn u32_at(b: &[u8], at: usize) -> Option<u32> {
        Some(u32::from_be_bytes(b.get(at..at + 4)?.try_into().ok()?))
    }
    // 16.16 fixed point.
    fn fixed_at(b: &[u8], at: usize) -> Option<f32> {
        Some(i32::from_be_bytes(b.get(at..at + 4)?.try_into().ok()?) as f32 / 65536.0)
    }
    let fvar = || -> Option<&[u8]> {
        let tables = u16_at(bytes, 4)? as usize;
        (0..tables).find_map(|i| {
            let record = 12 + i * 16;
            (bytes.get(record..record + 4)? == b"fvar").then(|| {
                let offset = u32_at(bytes, record + 8)? as usize;
                let length = u32_at(bytes, record + 12)? as usize;
                bytes.get(offset..offset.checked_add(length)?)
            })?
        })
    };
    let mut axes = Axes::default();
    let Some(fvar) = fvar() else { return axes };
    let (Some(first), Some(count), Some(size)) =
        (u16_at(fvar, 4), u16_at(fvar, 8), u16_at(fvar, 10))
    else {
        return axes;
    };
    for i in 0..count as usize {
        let at = first as usize + i * size as usize;
        let (Some(tag), Some(min), Some(max)) = (
            fvar.get(at..at + 4),
            fixed_at(fvar, at + 4),
            fixed_at(fvar, at + 12),
        ) else {
            break;
        };
        if !(min.is_finite() && max.is_finite() && min <= max) {
            continue;
        }
        match tag {
            b"wght" => axes.wght = Some([min, max]),
            b"wdth" => axes.wdth = Some([min, max]),
            b"opsz" => axes.opsz = Some([min, max]),
            _ => {}
        }
    }
    axes
}

#[cfg(test)]
#[path = "font_axes_tests.rs"]
mod tests;
