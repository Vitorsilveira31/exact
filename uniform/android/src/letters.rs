//! What the glyphs of Android's fonts draw, read from the files that its shaper names, and those of
//! the app's own fonts, whose bytes the host gives.
use exact_vector::record::Seg;
use memmap2::Mmap;
use skrifa::{
    FontRef, GlyphId, MetadataProvider, Tag,
    bitmap::{BitmapData, BitmapGlyph, Origin},
    instance::{Location, Size},
    outline::{DrawSettings, OutlinePen},
};
use std::{fs::File, sync::Arc};

/// A face of the engine's catalogue.
#[derive(Clone)]
pub struct Font {
    file: Arc<dyn AsRef<[u8]>>,
    index: u32,
    place: Location,
}

/// What a glyph draws, in CSS pixels right and down from the pen.
#[cfg_attr(test, allow(dead_code))]
pub enum Drawn {
    Form(Vec<Seg>),
    /// A PNG of this size, and its left, top, right and bottom edges.
    Picture(Vec<u8>, [u32; 2], [f32; 4]),
    /// Layers of shapes in colours of their own, which the host draws.
    Layers,
}

impl Font {
    /// The font that a key of `Tier2Shaper.glyphKey` names: a path, `#` and the number of the font in
    /// the file, and for a variable font `?` and `'wght' 700.0,'wdth' 100.0`.
    pub fn open(key: &str) -> Result<Self, String> {
        let (file, axes) = key.split_once('?').unwrap_or((key, ""));
        let (path, index) = file.rsplit_once('#').unwrap_or((file, "0"));
        let index = index.parse().map_err(|_| format!("a font named {key}"))?;
        let opened = File::open(path).map_err(|why| format!("a font named {key}: {why}"))?;
        // SAFETY: Android's fonts are files of its read-only system image.
        let file = unsafe { Mmap::map(&opened) }.map_err(|why| format!("{path}: {why}"))?;
        Self::of(Arc::new(file), index, axes).map_err(|why| format!("{path}: {why}"))
    }

    /// Whether the font that a key names has no file, because it is in the app.
    pub fn is_app(key: &str) -> bool {
        !key.starts_with('/')
    }

    /// The font of this number in a file, at the axes that the end of a key has.
    pub fn of(file: Arc<dyn AsRef<[u8]>>, index: u32, axes: &str) -> Result<Self, String> {
        let font = FontRef::from_index((*file).as_ref(), index).map_err(|why| why.to_string())?;
        let axes = axes.split(',').filter_map(|axis| {
            let (tag, value) = axis.split_once(' ')?;
            let tag = Tag::new_checked(tag.trim_matches('\'').as_bytes()).ok()?;
            Some((tag, value.parse::<f32>().ok()?))
        });
        let place = font.axes().location(axes);
        Ok(Self { file, index, place })
    }

    fn face(&self) -> FontRef<'_> {
        FontRef::from_index((*self.file).as_ref(), self.index).expect("a font that was opened")
    }

    /// What a glyph draws at a size in CSS pixels. Nothing for one without ink.
    pub fn draw(&self, glyph: u16, size: f32) -> Drawn {
        let font = self.face();
        let glyph = GlyphId::from(glyph);
        let picture = font
            .bitmap_strikes()
            .glyph_for_size(Size::unscaled(), glyph);
        if let Some(drawn) = picture.and_then(|picture| coloured(&picture, size)) {
            return drawn;
        }
        if font.color_glyphs().get(glyph).is_some() {
            return Drawn::Layers;
        }
        let mut pen = Pen(vec![]);
        if let Some(outline) = font.outline_glyphs().get(glyph) {
            let settings = DrawSettings::unhinted(Size::new(size), &self.place);
            // A glyph that cannot be read is empty.
            let _ = outline.draw(settings, &mut pen);
        }
        Drawn::Form(pen.0)
    }
}

fn coloured(picture: &BitmapGlyph<'_>, size: f32) -> Option<Drawn> {
    let BitmapData::Png(png) = picture.data else {
        return None;
    };
    let header = png::Decoder::new(std::io::Cursor::new(png))
        .read_info()
        .ok()?;
    let (width, height) = header.info().size();
    let by = [size / picture.ppem_x, size / picture.ppem_y];
    let left = picture.inner_bearing_x * by[0];
    let top = match picture.placement_origin {
        Origin::TopLeft => -picture.inner_bearing_y * by[1],
        Origin::BottomLeft => -(picture.inner_bearing_y + height as f32) * by[1],
    };
    let edges = [
        left,
        top,
        left + width as f32 * by[0],
        top + height as f32 * by[1],
    ];
    Some(Drawn::Picture(png.to_vec(), [width, height], edges))
}

/// Collects an outline, whose ordinates go up from the baseline.
struct Pen(Vec<Seg>);

impl OutlinePen for Pen {
    fn move_to(&mut self, x: f32, y: f32) {
        self.0.push(Seg::Move(x, -y));
    }

    fn line_to(&mut self, x: f32, y: f32) {
        self.0.push(Seg::Line(x, -y));
    }

    fn quad_to(&mut self, cx: f32, cy: f32, x: f32, y: f32) {
        let (from_x, from_y) = match self.0.last() {
            Some(Seg::Move(x, y) | Seg::Line(x, y) | Seg::Cubic(.., x, y)) => (*x, -*y),
            _ => (0., 0.),
        };
        let near = |end: f32, middle: f32| end + (middle - end) * 2. / 3.;
        self.curve_to(
            near(from_x, cx),
            near(from_y, cy),
            near(x, cx),
            near(y, cy),
            x,
            y,
        );
    }

    fn curve_to(&mut self, ax: f32, ay: f32, bx: f32, by: f32, x: f32, y: f32) {
        self.0.push(Seg::Cubic(ax, -ay, bx, -by, x, -y));
    }

    fn close(&mut self) {
        self.0.push(Seg::Close);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const INTER: &str = concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../text/fonts/InterVariable.ttf"
    );

    fn edges(key: &str, glyph: char, size: f32) -> [f32; 4] {
        ink(&Font::open(key).unwrap(), glyph, size)
    }

    fn ink(font: &Font, glyph: char, size: f32) -> [f32; 4] {
        let glyph = font.face().charmap().map(glyph).unwrap().to_u32() as u16;
        let Drawn::Form(form) = font.draw(glyph, size) else {
            panic!("an outline");
        };
        let points = form.iter().flat_map(|seg| match *seg {
            Seg::Move(x, y) | Seg::Line(x, y) => vec![[x, y]],
            Seg::Cubic(ax, ay, bx, by, x, y) => vec![[ax, ay], [bx, by], [x, y]],
            Seg::Close => vec![],
        });
        points.fold([f32::MAX, f32::MAX, f32::MIN, f32::MIN], |at, [x, y]| {
            [at[0].min(x), at[1].min(y), at[2].max(x), at[3].max(y)]
        })
    }

    #[test]
    fn a_font_is_opened_at_the_axes_its_name_has() {
        let regular = edges(&format!("{INTER}#0"), 'I', 100.);
        let bold = edges(&format!("{INTER}#0?'opsz' 14.0,'wght' 700.0"), 'I', 100.);
        // The letter stands on the baseline, and its stem is wider in bold.
        assert_eq!([regular[3], bold[3]], [0., 0.]);
        assert!((-74. ..=-72.).contains(&regular[1]), "{regular:?}");
        assert!(bold[2] - bold[0] > 1.3 * (regular[2] - regular[0]));
        let small = edges(INTER, 'I', 50.);
        assert!((small[1] * 2. - regular[1]).abs() < 0.01);
    }

    #[test]
    fn a_font_of_the_app_is_read_from_its_bytes() {
        assert!(Font::is_app("stack:Inter:w700") && !Font::is_app(INTER));
        let axes = "'opsz' 14.0,'wght' 700.0";
        let font = Font::of(Arc::new(std::fs::read(INTER).unwrap()), 0, axes).unwrap();
        let named = edges(&format!("{INTER}#0?{axes}"), 'I', 100.);
        assert_eq!(ink(&font, 'I', 100.), named);
        assert!(Font::of(Arc::new(vec![0; 9]), 0, "").is_err());
    }

    #[test]
    fn a_font_without_a_file_is_refused_by_name() {
        for key in ["asset:fonts/app.ttf#0", "/none.ttf#x", "/none.ttf#0"] {
            let why = Font::open(key).err().unwrap();
            assert!(why.contains(key), "{why}");
        }
    }
}
