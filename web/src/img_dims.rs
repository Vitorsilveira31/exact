//! Build-time intrinsic `<img>` dimension decoding and geometry-preserving axis policy.
use crate::{control_emission::pick, list_window::block_row, plan::Plan};
use exact_kernel_style::{PropId, StyleId};
use exact_plan::{BindingKind, NodesId};

const MAX_DIM: u32 = 65_535;
const SVG_HEADER_SCAN_LIMIT: usize = 8_192;

pub(crate) struct ImgPolicy {
    pub(crate) dims: (u32, u32),
    pub(crate) auto_css: &'static str,
}

fn valid(w: u32, h: u32) -> Option<(u32, u32)> {
    ((1..=MAX_DIM).contains(&w) && (1..=MAX_DIM).contains(&h)).then_some((w, h))
}

/// Decode intrinsic positive integer pixel dimensions `(width, height)` from a local
/// PNG, JPEG, GIF, WebP, or explicit-px SVG header. Fails open to `None`.
pub(crate) fn decode(bytes: &[u8]) -> Option<(u32, u32)> {
    decode_png(bytes)
        .or_else(|| decode_jpeg(bytes))
        .or_else(|| decode_gif(bytes))
        .or_else(|| decode_webp(bytes))
        .or_else(|| decode_svg_explicit_px(bytes))
}

fn decode_png(bytes: &[u8]) -> Option<(u32, u32)> {
    let head = bytes.first_chunk::<24>()?;
    (head.starts_with(b"\x89PNG\r\n\x1a\n") && &head[12..16] == b"IHDR").then_some(())?;
    let w = u32::from_be_bytes(head[16..20].try_into().ok()?);
    let h = u32::from_be_bytes(head[20..24].try_into().ok()?);
    oriented((w, h), png_orientation(bytes))
}

/// The orientation in the first `eXIf` chunk before the image data. Browsers ignore an
/// `eXIf` after the first `IDAT`.
fn png_orientation(bytes: &[u8]) -> Option<u16> {
    let mut rest = bytes.get(33..)?;
    loop {
        let (len, tail) = rest.split_first_chunk::<4>()?;
        let len = u32::from_be_bytes(*len) as usize;
        let (kind, data) = tail.split_first_chunk::<4>()?;
        match kind {
            b"IDAT" => return None,
            b"eXIf" => return exif_orientation(data.get(..len)?),
            _ => rest = data.get(len.checked_add(4)?..)?,
        }
    }
}

fn decode_gif(bytes: &[u8]) -> Option<(u32, u32)> {
    let bytes = bytes.first_chunk::<10>()?;
    matches!(&bytes[..6], b"GIF87a" | b"GIF89a").then_some(())?;
    let w = u16::from_le_bytes([bytes[6], bytes[7]]) as u32;
    let h = u16::from_le_bytes([bytes[8], bytes[9]]) as u32;
    valid(w, h)
}

fn decode_webp(bytes: &[u8]) -> Option<(u32, u32)> {
    let payload = bytes.get(20..).filter(|p| p.len() >= 5)?;
    (bytes.starts_with(b"RIFF") && &bytes[8..12] == b"WEBP").then_some(())?;
    match &bytes[12..16] {
        b"VP8 " if payload[0] & 1 == 0 && payload.get(3..6)? == [0x9d, 0x01, 0x2a] => {
            let [wl, wh, hl, hh] = *payload.get(6..)?.first_chunk::<4>()?;
            let dim = |lo, hi| u32::from(u16::from_le_bytes([lo, hi]) & 0x3fff);
            valid(dim(wl, wh), dim(hl, hh))
        }
        b"VP8L" if payload[0] == 0x2f => {
            let bits = u32::from_le_bytes(payload[1..5].try_into().ok()?);
            valid((bits & 0x3fff) + 1, ((bits >> 14) & 0x3fff) + 1)
        }
        b"VP8X" => {
            let [a, b, c, d, e, f] = *payload[4..].first_chunk::<6>()?;
            valid(
                u32::from_le_bytes([a, b, c, 0]) + 1,
                u32::from_le_bytes([d, e, f, 0]) + 1,
            )
        }
        _ => None,
    }
}

fn decode_jpeg(bytes: &[u8]) -> Option<(u32, u32)> {
    bytes.starts_with(&[0xff, 0xd8]).then_some(())?;
    let mut i = 2;
    let mut frame = None;
    let mut exif = None;
    // APP1 can follow the frame header. Stop at the first scan, before compressed data.
    while bytes.get(i) == Some(&0xff) {
        while i < bytes.len() && bytes[i] == 0xff {
            i += 1;
        }
        let Some(&marker) = bytes.get(i) else { break };
        i += 1;
        if matches!(marker, 0x00 | 0x01 | 0xd0..=0xd8) {
            continue;
        }
        if matches!(marker, 0xd9 | 0xda) || i + 2 > bytes.len() {
            break;
        }
        let len = u16::from_be_bytes([bytes[i], bytes[i + 1]]) as usize;
        if len < 2 || i + len > bytes.len() {
            break;
        }
        if matches!(marker, 0xc0..=0xc3 | 0xc5..=0xc7 | 0xc9..=0xcb | 0xcd..=0xcf) {
            if len < 7 || frame.is_some() {
                break;
            }
            let h = u16::from_be_bytes([bytes[i + 3], bytes[i + 4]]) as u32;
            let w = u16::from_be_bytes([bytes[i + 5], bytes[i + 6]]) as u32;
            frame = Some((w, h));
        } else if marker == 0xe1 && exif.is_none() {
            exif = bytes[i + 2..i + len]
                .strip_prefix(b"Exif\0\0")
                .filter(|tiff| !tiff.is_empty());
        }
        if frame.is_some() && exif.is_some() {
            break;
        }
        i += len;
    }
    oriented(frame?, exif.and_then(exif_orientation))
}

fn oriented((w, h): (u32, u32), orientation: Option<u16>) -> Option<(u32, u32)> {
    match orientation {
        Some(5..=8) => valid(h, w),
        _ => valid(w, h),
    }
}

/// With `image-orientation: from-image` (CSS Images 3), orientations 5 to 8
/// exchange the axes. The main image's Exif tag 0x0112 holds one inline SHORT.
fn exif_orientation(tiff: &[u8]) -> Option<u16> {
    let (short, long): (fn([u8; 2]) -> u16, fn([u8; 4]) -> u32) = match tiff.get(..4)? {
        b"II*\0" => (u16::from_le_bytes, u32::from_le_bytes),
        b"MM\0*" => (u16::from_be_bytes, u32::from_be_bytes),
        _ => return None,
    };
    let offset = long(tiff.get(4..8)?.try_into().ok()?);
    let (count, entries) = tiff.get(offset as usize..)?.split_first_chunk::<2>()?;
    let entry = entries
        .chunks_exact(12)
        .take(short(*count) as usize)
        .find(|entry| short([entry[0], entry[1]]) == 0x0112)?;
    (short([entry[2], entry[3]]) == 3 && long(entry[4..8].try_into().ok()?) == 1).then_some(())?;
    Some(short([entry[8], entry[9]]))
}

/// Strictly decode `<svg ...>` only when both explicit positive numeric unitless or `px`
/// `width` AND `height` attributes exist. Ignores `viewBox`, `%`, `em`, and missing sizes.
/// XML names are case-sensitive, so `WIDTH` is not `width`.
fn decode_svg_explicit_px(bytes: &[u8]) -> Option<(u32, u32)> {
    let head_len = bytes.len().min(SVG_HEADER_SCAN_LIMIT);
    let head = std::str::from_utf8(&bytes[..head_len])
        .or_else(|e| std::str::from_utf8(&bytes[..e.valid_up_to()]))
        .ok()?;
    let text = head.strip_prefix('\u{feff}').unwrap_or(head);
    let tag = find_svg_open_tag(text)?;
    let (mut width, mut height) = (None, None);
    let mut rest = tag;
    while !rest.is_empty() {
        rest = rest.trim_start_matches(|c: char| c.is_ascii_whitespace() || c == '/');
        if rest.is_empty() {
            break;
        }
        let name_end = rest
            .find(|c: char| c.is_ascii_whitespace() || c == '=' || c == '/' || c == '>')
            .unwrap_or(rest.len());
        let name = &rest[..name_end];
        rest = rest[name_end..].trim_start();
        let Some(after_eq) = rest.strip_prefix('=') else {
            continue;
        };
        rest = after_eq.trim_start();
        let val;
        (val, rest) = match rest.chars().next() {
            Some(q @ ('"' | '\'')) => rest[1..].split_once(q)?,
            _ => {
                let end = rest
                    .find(|c: char| c.is_ascii_whitespace() || c == '/')
                    .unwrap_or(rest.len());
                rest.split_at(end)
            }
        };
        if name == "width" {
            width = Some(parse_svg_px(val)?);
        } else if name == "height" {
            height = Some(parse_svg_px(val)?);
        }
    }
    valid(width?, height?)
}

fn find_svg_open_tag(mut text: &str) -> Option<&str> {
    loop {
        let tag = &text[text.find('<')?..];
        let end = if tag.starts_with("<!--") {
            "-->"
        } else if tag.starts_with("<?") {
            "?>"
        } else if tag.starts_with("<!") {
            ">"
        } else {
            (tag.get(1..4)? == "svg" && tag.as_bytes().get(4)?.is_ascii_whitespace())
                .then_some(())?;
            let body = &tag[5..];
            return Some(&body[..crate::sanitize::tag_end(body)?]);
        };
        text = tag.split_once(end)?.1;
    }
}

/// A CSS length as Chrome reads it: ASCII white space around it, none before `px`, and
/// a number that ends in a digit.
fn parse_svg_px(raw: &str) -> Option<u32> {
    let s = raw.trim_matches(|c: char| c.is_ascii_whitespace());
    let num = match s.as_bytes() {
        [value @ .., b'p' | b'P', b'x' | b'X'] => &s[..value.len()],
        _ => s,
    };
    (num.bytes().all(|b| b.is_ascii_digit() || b == b'.')
        && num.ends_with(|c: char| c.is_ascii_digit()))
    .then_some(())?;
    let v: f64 = num.parse().ok()?;
    let rounded = v.round();
    ((1.0..=MAX_DIM as f64).contains(&rounded) && (v - rounded).abs() <= 1e-6)
        .then_some(rounded as u32)
}

/// Resolve geometry-preserving intrinsic `<img>` dimensions and single-axis `auto` CSS
/// for a static local `assets/*` image node. Returns `None` when the image is non-`<img>`,
/// dynamic, lacks decoded dimensions, or has dynamic sizing styles.
pub(crate) fn resolve(plan: &Plan, site: usize, tag: &str) -> Option<ImgPolicy> {
    (tag == "img" && !plan.facts.asset_dims.is_empty()).then_some(())?;
    let node = plan.node(NodesId(site as u32));
    let src_binding = crate::plan::first_prop(plan, &node, PropId::ImageSource)?;
    let source = crate::lowering::text(plan, src_binding.expr).ok()??;
    let (name, _) = crate::assets::local_asset(&source)?;
    let dims = *plan.facts.asset_dims.get(name)?;

    use StyleId::*;
    let (mut has_w, mut has_h, mut width_bound_or_ratio, mut height_bound) =
        (false, false, false, false);
    for b in crate::plan::bindings(plan, &node).filter(|b| b.kind == BindingKind::Style) {
        match StyleId::from_bit(b.id as u32) {
            Some(Width) => has_w = true,
            Some(Height) => has_h = true,
            Some(MinWidth | MaxWidth | AspectRatio) => width_bound_or_ratio = true,
            Some(MinHeight | MaxHeight) => height_bound = true,
            _ => continue,
        }
        exact_plan::bytecode::is_literal(plan, plan.code(b.expr)).then_some(())?;
    }
    let need_h_auto = (has_w || width_bound_or_ratio) && !has_h;
    let need_w_auto = (has_h || height_bound) && !has_w;
    let auto_css = match (need_w_auto, need_h_auto) {
        (true, true) => "width:auto;height:auto;",
        (false, true) => "height:auto;",
        (true, false) => "width:auto;",
        (false, false) => "",
    };
    Some(ImgPolicy { dims, auto_css })
}

/// Defaults that make an inline element a row or give its image one automatic side.
pub(crate) fn auto_css(plan: &Plan, site: usize, tag: &str) -> String {
    let row = block_row(plan, site, tag);
    pick(row, "display:block;").to_owned() + resolve(plan, site, tag).map_or("", |p| p.auto_css)
}

#[cfg(test)]
#[path = "img_dims_header_tests.rs"]
mod header_tests;
#[cfg(test)]
#[path = "img_dims_jpeg_tests.rs"]
mod jpeg_tests;

#[cfg(test)]
#[path = "img_dims_tests.rs"]
mod tests;
