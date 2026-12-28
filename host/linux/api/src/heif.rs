//! HEIC and AVIF stills. A host decodes them with what is installed on the computer.
use super::images::{extension, own_dimensions};

/// The longer side of a packaged photo once it is decoded.
pub const PACKAGED_EDGE: u16 = 2048;

/// The `ftyp` box names the brand at byte eight and the compatible ones from byte
/// sixteen. A JPEG segment can hold the same bytes, so refuse its marker.
pub fn heif(bytes: &[u8]) -> bool {
    let coded = |brand: &[u8]| matches!(brand, b"heic" | b"heix" | b"avif");
    !bytes.starts_with(&[0xff, 0xd8])
        && match bytes.get(4..12) {
            Some(b"ftypmif1") => true,
            // The brand is generic, and only a compatible one can name the codec.
            Some(b"ftypmiaf") => boxed(bytes)
                .and_then(|(_, file, _)| file.get(16..))
                .is_some_and(|brands| brands.chunks(4).any(coded)),
            Some([b'f', b't', b'y', b'p', brand @ ..]) => coded(brand),
            _ => false,
        }
}

/// Split the first box (ISO/IEC 14496-12, 4.2) from what follows it.
fn boxed(bytes: &[u8]) -> Option<(&[u8], &[u8], &[u8])> {
    let size = match u32::from_be_bytes(*bytes.first_chunk()?) {
        0 => bytes.len(),
        1 => u64::from_be_bytes(*bytes.get(8..)?.first_chunk()?)
            .try_into()
            .ok()?,
        size => size as usize,
    };
    let (file, rest) = bytes.split_at_checked(size)?;
    Some((file.get(4..8)?, file, rest))
}

pub(super) fn named(source: &str) -> bool {
    matches!(&*extension(source), "heic" | "heif" | "avif")
}

/// Refuse a photo above 8 MiB before a codec gets it.
pub fn heif_fits(bytes: &[u8]) -> Result<(), String> {
    match bytes.len() > 8 << 20 {
        true => Err("the HEIC or AVIF file is larger than 8 MiB".into()),
        false => Ok(()),
    }
}

/// The largest size that the `meta` box declares, without decoding the file. Every
/// `ispe` box (ISO/IEC 23008-12, 6.5.3) must be within the limits: one describes the
/// photo and the others its tiles and thumbnails. A damaged file can still decode to
/// another size, so check the pixels too.
pub fn heif_size(bytes: &[u8]) -> Result<(u32, u32), String> {
    if !heif(bytes) {
        return Err("expected a HEIC or AVIF still".into());
    }
    let mut boxes = std::iter::successors(boxed(bytes), |(_, _, rest)| boxed(rest));
    let (_, meta, _) = boxes
        .find(|(kind, ..)| *kind == b"meta")
        .ok_or("the photo has no complete meta box")?;
    let mut largest = None;
    for size in meta
        .windows(20)
        .filter(|b| b.starts_with(b"\0\0\0\x14ispe\0"))
    {
        let side = |at: usize| u32::from_be_bytes(size[at..at + 4].try_into().unwrap());
        let (w, h) = (side(12), side(16));
        own_dimensions(w, h)?;
        largest = largest.max(Some((w * h, w, h)));
    }
    let (_, w, h) = largest.ok_or("the photo does not declare its size")?;
    Ok((w, h))
}

/// Bound the longer side, keeping the aspect ratio.
pub fn scaled(size: (u32, u32), limit: u16) -> (u32, u32) {
    let (limit, edge) = (u32::from(limit), size.0.max(size.1));
    if edge <= limit {
        return size;
    }
    let fit = |n: u32| ((n * limit + edge / 2) / edge).max(1);
    (fit(size.0), fit(size.1))
}
