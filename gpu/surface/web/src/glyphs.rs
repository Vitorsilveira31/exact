use crate::host;
use exact_gpu_surface::{Bitmap, Font, Glyphs, Metrics, Pixels};

/// Draws text with the worker's 2D canvas.
pub(crate) struct Canvas;
impl Glyphs for Canvas {
    fn metrics(&mut self, font: &Font<'_>) -> Metrics {
        let mut out = [0.0; 3];
        let (family, weight) = (font.family, font.weight.into());
        // SAFETY: Both ranges live through the call.
        unsafe {
            host::metrics(
                family.as_ptr(),
                family.len(),
                weight,
                font.italic.into(),
                font.size,
                &mut out,
            );
        }
        let [advance, ascent, descent] = out;
        Metrics {
            advance,
            ascent,
            descent,
        }
    }
    fn rasterize(&mut self, cluster: &str, font: &Font<'_>) -> Option<Bitmap> {
        let mut out = [0; 5];
        let (family, weight) = (font.family, font.weight.into());
        // SAFETY: Every range lives through the call.
        let length = unsafe {
            host::rasterize(
                cluster.as_ptr(),
                cluster.len(),
                family.as_ptr(),
                family.len(),
                weight,
                font.italic.into(),
                font.size,
                &mut out,
            )
        };
        let mut pixels = vec![0; length];
        // SAFETY: The host writes the `length` bytes that it has just answered.
        unsafe { host::pixels(pixels.as_mut_ptr()) };
        let [width, height, left, top, colors] = out;
        Some(Bitmap {
            size: [width as u32, height as u32],
            left,
            top,
            pixels: match colors {
                0 => Pixels::Alpha(pixels),
                _ => Pixels::Color(pixels),
            },
        })
    }
}
