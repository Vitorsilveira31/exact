//! The PNG of a picture that the app copies.
use super::jpeg_picture;
use image::{
    codecs::{jpeg::JpegDecoder, webp::WebPDecoder},
    metadata::Orientation,
    DynamicImage, ImageBuffer, ImageDecoder, ImageFormat,
};
use std::{borrow::Cow, io::Cursor};

const MAX_PIXELS: u64 = 64_000_000;
const INVALID: &str = "INVALID_IMAGE";
const LARGE: &str = "PAYLOAD_TOO_LARGE";

/// Returns an upright PNG as it is, with its metadata. The caller strips that.
pub fn copied_png(bytes: &[u8]) -> Result<Cow<'_, [u8]>, &'static str> {
    match image::guess_format(bytes).map_err(|_| INVALID)? {
        ImageFormat::Png => match turned(bytes)? {
            Some(upright) => encode(upright),
            None => Ok(bytes.into()),
        },
        ImageFormat::Jpeg => {
            let picture = Cursor::new(jpeg_picture(bytes).ok_or(INVALID)?);
            encoded(JpegDecoder::new(picture).map_err(|_| INVALID)?)
        }
        ImageFormat::WebP => encoded(WebPDecoder::new(Cursor::new(bytes)).map_err(|_| INVALID)?),
        _ => Err(INVALID),
    }
}

fn check((width, height): (u32, u32)) -> Result<(), &'static str> {
    match u64::from(width) * u64::from(height) {
        0 => Err(INVALID),
        1..=MAX_PIXELS => Ok(()),
        _ => Err(LARGE),
    }
}

/// Decodes all of a PNG, and returns its picture if its EXIF orientation turns it.
fn turned(bytes: &[u8]) -> Result<Option<DynamicImage>, &'static str> {
    let mut decoder = png::Decoder::new(Cursor::new(bytes));
    decoder.set_transformations(png::Transformations::normalize_to_color8());
    let mut reader = decoder.read_info().map_err(|_| INVALID)?;
    let (width, height) = reader.info().size();
    check((width, height))?;
    let mut data = vec![0; reader.output_buffer_size().ok_or(INVALID)?];
    let frame = reader.next_frame(&mut data).map_err(|_| INVALID)?;
    reader.finish().map_err(|_| INVALID)?;
    let exif = reader.info().exif_metadata.as_deref();
    let turn = exif.and_then(Orientation::from_exif_chunk);
    let Some(turn) = turn.filter(|turn| *turn != Orientation::NoTransforms) else {
        return Ok(None);
    };
    use png::ColorType::*;
    let picture = match frame.color_type {
        Grayscale => ImageBuffer::from_raw(width, height, data).map(DynamicImage::ImageLuma8),
        GrayscaleAlpha => ImageBuffer::from_raw(width, height, data).map(DynamicImage::ImageLumaA8),
        Rgb => ImageBuffer::from_raw(width, height, data).map(DynamicImage::ImageRgb8),
        Rgba => ImageBuffer::from_raw(width, height, data).map(DynamicImage::ImageRgba8),
        Indexed => None,
    };
    let mut picture = picture.ok_or(INVALID)?;
    picture.apply_orientation(turn);
    Ok(Some(picture))
}

/// Turns the picture as its EXIF orientation says, because the PNG holds only pixels.
fn encoded(mut decoder: impl ImageDecoder) -> Result<Cow<'static, [u8]>, &'static str> {
    check(decoder.dimensions())?;
    let turn = decoder.orientation().map_err(|_| INVALID)?;
    let mut picture = DynamicImage::from_decoder(decoder).map_err(|_| INVALID)?;
    picture.apply_orientation(turn);
    encode(picture)
}

fn encode(picture: DynamicImage) -> Result<Cow<'static, [u8]>, &'static str> {
    let (width, height) = (picture.width(), picture.height());
    let (color, pixels) = if picture.color().has_alpha() {
        (png::ColorType::Rgba, picture.into_rgba8().into_raw())
    } else {
        (png::ColorType::Rgb, picture.into_rgb8().into_raw())
    };
    let mut out = Vec::new();
    let mut encoder = png::Encoder::new(&mut out, width, height);
    encoder.set_color(color);
    encoder.set_compression(png::Compression::Fast);
    let written = encoder
        .write_header()
        .and_then(|mut png| png.write_image_data(&pixels));
    written.map_err(|_| INVALID)?;
    Ok(out.into())
}

#[cfg(test)]
mod tests {
    use super::*;
    use image::{codecs::webp::WebPEncoder, ExtendedColorType::Rgba8};

    #[test]
    fn a_webp_keeps_its_transparency() {
        let pixels = [255, 0, 0, 255, 0, 255, 0, 128];
        let mut webp = Vec::new();
        WebPEncoder::new_lossless(&mut webp)
            .encode(&pixels, 2, 1, Rgba8)
            .unwrap();
        let png = copied_png(&webp).unwrap();
        let mut png = png::Decoder::new(Cursor::new(&*png)).read_info().unwrap();
        assert_eq!(png.info().size(), (2, 1));
        let mut copied = [0; 8];
        png.next_frame(&mut copied).unwrap();
        assert_eq!(copied, pixels);
    }

    #[test]
    fn a_png_is_turned_upright_and_a_damaged_one_refused() {
        let turned = include_bytes!(
            "../../../../../modules/packages/clipboard/tests/image/assets/turned.png"
        );
        let upright = copied_png(turned).unwrap();
        let mut png = png::Decoder::new(Cursor::new(&*upright))
            .read_info()
            .unwrap();
        assert_eq!(png.info().size(), (16, 32));
        let mut pixels = vec![0; png.output_buffer_size().unwrap()];
        png.next_frame(&mut pixels).unwrap();
        assert_eq!(pixels[..3], [255, 0, 0]);
        assert_eq!(pixels[pixels.len() - 3..], [0, 0, 255]);

        // The turned copy has no EXIF data, so it keeps its bytes.
        assert_eq!(copied_png(&upright).unwrap(), upright);
        let damaged =
            include_bytes!("../../../../../modules/packages/clipboard/tests/image/damaged.png");
        assert_eq!(copied_png(damaged), Err(INVALID));
    }

    #[test]
    fn a_picture_has_at_most_64_million_pixels() {
        for (size, checked) in [
            ((8000, 8000), Ok(())),
            ((8000, 8001), Err(LARGE)),
            ((u32::MAX, u32::MAX), Err(LARGE)),
            ((0, 1), Err(INVALID)),
        ] {
            assert_eq!(check(size), checked, "{size:?}");
        }
        assert_eq!(copied_png(b"GIF89a"), Err(INVALID));
    }
}
