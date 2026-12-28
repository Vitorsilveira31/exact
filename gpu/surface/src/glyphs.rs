/// The face that a [`Glyphs`] draws with.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Font<'a> {
    /// One CSS family name, such as `ui-monospace`. A family that is not there draws in
    /// `system-ui`.
    pub family: &'a str,
    /// From 100 to 900. A family draws a weight or a slant that it lacks in its nearest face.
    pub weight: u16,
    pub italic: bool,
    /// Pixels for each em.
    pub size: f32,
}

/// The measures of a font in pixels. Both distances are positive.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Metrics {
    /// The width of a `0`, which is that of every character in a monospaced font.
    pub advance: f32,
    /// From the baseline to the top of a line.
    pub ascent: f32,
    /// From the baseline to the bottom of a line.
    pub descent: f32,
}

/// One drawn cluster.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Bitmap {
    /// Width and height in pixels.
    pub size: [u32; 2],
    /// From the pen to the left edge.
    pub left: i32,
    /// From the baseline up to the top edge.
    pub top: i32,
    pub pixels: Pixels,
}

/// Rows from the top, with no padding between them.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Pixels {
    /// One byte of coverage for each pixel.
    Alpha(Vec<u8>),
    /// Four bytes for each pixel: red, green, blue and alpha, premultiplied.
    Color(Vec<u8>),
}

/// Draws text on the CPU, for a surface that keeps its own glyph atlas.
pub trait Glyphs {
    fn metrics(&mut self, font: &Font<'_>) -> Metrics;
    /// Draws one cluster: the characters that a reader sees as one. A space is a bitmap with no
    /// pixels. None when no font has the cluster.
    fn rasterize(&mut self, cluster: &str, font: &Font<'_>) -> Option<Bitmap>;
}
impl<G: Glyphs + ?Sized> Glyphs for Box<G> {
    fn metrics(&mut self, font: &Font<'_>) -> Metrics {
        (**self).metrics(font)
    }
    fn rasterize(&mut self, cluster: &str, font: &Font<'_>) -> Option<Bitmap> {
        (**self).rasterize(cluster, font)
    }
}

/// Draws every cluster as a filled box, so that a test does not depend on the fonts of its
/// machine.
#[doc(hidden)]
pub struct Boxes;
impl Glyphs for Boxes {
    fn metrics(&mut self, font: &Font<'_>) -> Metrics {
        Metrics {
            advance: font.size * 0.6,
            ascent: font.size,
            descent: font.size * 0.25,
        }
    }
    fn rasterize(&mut self, cluster: &str, font: &Font<'_>) -> Option<Bitmap> {
        let blank = cluster.trim().is_empty();
        let side = if blank { 0.0 } else { font.size.min(1024.0) };
        let size = [0.6, 1.0].map(|part| (side * part) as u32);
        Some(Bitmap {
            size,
            left: 0,
            top: size[1] as i32,
            pixels: Pixels::Alpha(vec![255; (size[0] * size[1]) as usize]),
        })
    }
}
