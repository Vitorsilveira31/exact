//! The uniform renderer's text (LLP 1172.023.007 D4): its own fonts, one shaper and one
//! rasterizer, so that every device breaks, places and shades text alike.
//!
//! Layout measures with [`BundledShaper`]. The glyph lines it publishes name a [`Face`] by its
//! index, and [`rasterize`] gives the coverage of one glyph of that face.
#![forbid(unsafe_code)]
mod outline;
mod shaper;

pub use outline::{ANYWHERE, GlyphKey, Line, Mask, Point, Rule, crossing, fill, rasterize};
pub use shaper::BundledShaper;

use exact_layout::FontId;
use skrifa::{
    FontRef, MetadataProvider,
    instance::{Location, Size},
};

/// What the upper half of a face's index says it is. The others are in [`ABSENT`].
const SANS: u32 = 0;
const MONO: u32 = 2;
const MONO_FAMILY: u8 = MONO as u8;
/// Inter, for a word with a character that Explain Sans or Extra does not have.
const BACKUP: u32 = 6;
/// Extra, for headings and the labels of buttons.
const TITLE: u32 = 7;
/// The italic of Explain Sans.
const ITALIC: u32 = 8;
/// The least weight of a word in another font beside Extra.
const BESIDE_TITLE: u32 = 600;

macro_rules! font {
    ($path:literal) => {
        include_bytes!(concat!("../../../fonts/", $path, ".ttf"))
    };
}

/// Each file with what it is and the heaviest weight that it stands for (CSS Fonts 4 §5.2).
static FILES: [(u32, u16, &[u8]); 9] = [
    (SANS, 400, font!("explain-sans/ExplainSans-Regular")),
    (SANS, 500, font!("explain-sans/ExplainSans-Medium")),
    (SANS, 600, font!("explain-sans/ExplainSans-SemiBold")),
    (SANS, 900, font!("explain-sans/ExplainSans-Bold")),
    // It has an axis for its weight (400 to 700).
    (
        ITALIC,
        900,
        font!("explain-sans/ExplainSans-VariableItalic"),
    ),
    (MONO, 500, font!("exchequer-mono/ExchequerMono-Regular")),
    (MONO, 900, font!("exchequer-mono/ExchequerMono-Bold")),
    // Extra has one weight, which is as heavy as a heading.
    (TITLE, 900, font!("extra/Extra-Regular")),
    // Inter 4.1 has axes for its weight (100 to 900) and optical size (14 to 32).
    (BACKUP, 900, include_bytes!("../fonts/InterVariable.ttf")),
];

fn font(file: usize) -> FontRef<'static> {
    FontRef::new(FILES[file].2).expect("the bundled fonts are well formed")
}

/// A weight of a bundled font, a request that no bundled font has a face for, or a font of the
/// platform. The index of the first two holds all of it, so it means the same in every session and on
/// every machine.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct Face(u32);

const ABSENT: [&str; 6] = [
    "",
    "in a serif font",
    "",
    "in a rounded font",
    "in monospaced italics",
    "in the app's own font",
];

/// Marks the index of a platform's font, which counts in the catalogue of its shaper. Layout's
/// own requests have higher numbers.
const LENT: u32 = 1 << 31;

impl Face {
    /// A font of the platform by its index in the platform's catalogue.
    pub fn lent(index: u32) -> Self {
        Self(index | LENT)
    }

    /// The index in the platform's catalogue, for a font of the platform.
    pub fn platform(self) -> Option<u32> {
        let requests = FontId::custom_stack(0, false).0;
        (LENT..requests).contains(&self.0).then_some(self.0 & !LENT)
    }

    /// The face a style asks for by its family and weight.
    pub fn requested(font: FontId, weight: u16) -> Self {
        let absent = match (font.generic_spec(), font.custom_stack_spec()) {
            (_, Some(_)) => 5,
            (Some((0 | 4, true)), _) => ITALIC,
            (Some((MONO_FAMILY, true)), _) => 4,
            (Some((4, false)), _) => TITLE,
            (Some((family, _)), _) => u32::from(family.min(3)),
            // Already resolved, or the default family, whose index is zero.
            _ if font.0 != 0 => return Self(font.0),
            _ => SANS,
        };
        Self(u32::from(weight.clamp(100, 900)) | absent << 16)
    }

    pub fn of(index: u32) -> Self {
        match index {
            0 => Self(400),
            _ => Self(index),
        }
    }

    pub fn index(self) -> u32 {
        self.0
    }

    fn at(self, size: f32) -> FontId {
        FontId(self.0).at_size(size)
    }

    /// What was asked for that no bundled font has. Without a platform's shaper, layout measures such
    /// text in Explain Sans, and the renderer refuses to draw it.
    pub fn absent(self) -> Option<&'static str> {
        match self.0 >> 16 {
            _ if self.platform().is_some() => None,
            SANS | MONO | BACKUP | TITLE | ITALIC => None,
            kind => Some(
                ABSENT
                    .get(kind as usize)
                    .copied()
                    .unwrap_or("in an unknown font"),
            ),
        }
    }

    fn weight(self) -> u16 {
        self.0 as u16
    }

    /// The same weight of another bundled font.
    fn of_kind(self, kind: u32) -> Self {
        Self(u32::from(self.weight()) | kind << 16)
    }

    fn is_italic(self) -> bool {
        self.0 >> 16 == ITALIC
    }

    /// The bundled font for a word with a character that this one lacks.
    fn backup(self) -> Option<Self> {
        match self.0 >> 16 {
            SANS => Some(self.of_kind(BACKUP)),
            TITLE => Some(Self(BESIDE_TITLE.max(self.0 & 0xffff) | BACKUP << 16)),
            _ => None,
        }
    }

    /// The bundled file that draws this face, by its place in [`FILES`].
    fn file(self) -> usize {
        let kind = match self.absent() {
            None => self.0 >> 16,
            Some(_) => SANS,
        };
        let draws = |&(its, heaviest, _): &(u32, u16, _)| its == kind && self.weight() <= heaviest;
        FILES.iter().position(draws).expect("a weight up to 900")
    }

    /// The point of the font's design space for text of `size` CSS pixels. The optical size is
    /// the font size, as `font-optical-sizing: auto` has it (CSS Fonts 4 §8.1).
    fn location(self, font: &FontRef, size: f32) -> Location {
        let weight = f32::from(self.weight());
        font.axes().location([("wght", weight), ("opsz", size)])
    }
}

/// How far the middle of a line through text of `size` stands above its baseline, and how
/// thick the line is. CSS leaves both open (CSS Text Decoration 4 §2.4), and these are the
/// thickness and, to half a pixel, the place that Chrome gives them.
pub fn line_through(size: f32) -> [f32; 2] {
    let metrics = font(0).metrics(Size::new(size), &Location::default());
    [metrics.ascent / 3., size / 10.]
}
