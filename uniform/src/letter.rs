//! Glyphs of the platform's fonts, for what the bundled font does not have (LLP 1172.023.007 D4).
use crate::{GlyphKey, Image, Item, Outline, Outlined, RasterKey, Shape, picture::Fit};
use exact_vector::record::Seg;
use std::sync::Arc;

/// A glyph of a platform's font, as a line of text names it.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct LetterKey {
    /// The index of a [`Face`](crate::Face).
    pub face: u32,
    /// The bits of the font size in CSS pixels.
    pub size: u32,
    pub glyph: u16,
}

/// What a glyph draws. Positions are in CSS pixels, right and down from the pen on the baseline.
#[derive(Clone, Debug)]
pub enum Letter {
    /// What the outline winds around, in the text's colour.
    Form(Arc<[Seg]>),
    /// A picture, by the number that [`Pictures::insert`](crate::Pictures::insert) gave it, in
    /// its own colours, and its left, top, right and bottom edges.
    Picture(u32, [f32; 4]),
}

impl Letter {
    /// The letter where a glyph of `key` stands, in device pixels.
    pub(crate) fn item(
        &self,
        key: GlyphKey,
        origin: [i32; 2],
        group: u32,
        colour: [u8; 4],
    ) -> Option<Item> {
        match self {
            Self::Form(form) if form.is_empty() => None,
            Self::Form(form) => Some(Item::Outlined(Outlined {
                outline: Arc::new(Outline::letter(form.clone(), &key)),
                origin,
                group,
                colour,
            })),
            Self::Picture(picture, edges) => {
                let scale = f32::from_bits(key.scale);
                let [left, top, right, bottom] = edges.map(|edge| edge * scale);
                // From a whole pixel, so that equal letters share a raster.
                let start = [0, 1].map(|i| origin[i] as f32 + ([left, top][i] + 0.5).floor());
                let end = [start[0] + right - left, start[1] + bottom - top];
                let shape = Shape {
                    edges: [start[0], start[1], end[0], end[1]],
                    ..Shape::default()
                };
                (!shape.is_empty()).then(|| {
                    let key = RasterKey::new(*picture, [1, 1], Fit::Fill, &shape, scale);
                    Item::Image(Image { key, shape, group })
                })
            }
        }
    }
}

#[cfg(test)]
#[path = "letter_tests.rs"]
mod tests;
