use crate::{Blurred, Item, Outline, Ramp};
use exact_uniform_text::{GlyphKey, Mask, rasterize};
use std::{collections::HashMap, sync::Arc};

/// What is drawn once as a mask that its colour is shown through, or as four rows of colours.
#[derive(Clone, Debug, PartialEq, Eq, Hash)]
pub(crate) enum MaskKey {
    Glyph(GlyphKey),
    Outline(Arc<Outline>),
    Ramp(Arc<Ramp>),
    Blurred(Blurred),
}

impl MaskKey {
    pub fn of(item: &Item) -> Option<Self> {
        match item {
            Item::Glyph(glyph) => Some(Self::Glyph(glyph.key)),
            Item::Outlined(outlined) => Some(Self::Outline(outlined.outline.clone())),
            Item::Gradient(gradient) => Some(Self::Ramp(gradient.ramp.clone())),
            Item::Shadow(shadow) => Some(Self::Blurred(shadow.mask)),
            Item::Quad(_) | Item::Image(_) => None,
        }
    }

    fn rasterize(&self) -> Option<Mask> {
        match self {
            Self::Glyph(key) => rasterize(key),
            Self::Outline(outline) => outline.rasterize(),
            Self::Ramp(ramp) => Some(ramp.mask()),
            Self::Blurred(blurred) => Some(blurred.mask()),
        }
    }
}

/// Where the atlas holds a mask, and where the mask lies from its item's origin.
#[derive(Clone, Copy, Debug, PartialEq)]
pub(crate) struct Place {
    pub at: [u32; 2],
    pub from: [i32; 2],
    pub size: [u32; 2],
}

struct Shelf {
    top: u32,
    height: u32,
    used: u32,
}

/// Masks drawn once and kept (LLP 1172.023.007 D5), on shelves of a square texture.
pub(crate) struct Atlas {
    pub side: u32,
    shelves: Vec<Shelf>,
    /// Every mask drawn, and no place for one that covers nothing, as a space's.
    pub places: HashMap<MaskKey, Option<Place>>,
}

impl Atlas {
    pub fn new(side: u32) -> Self {
        Self {
            side,
            shelves: vec![],
            places: HashMap::new(),
        }
    }

    /// Draws the masks of `items` that are not here yet, or gives `None` when they do not fit.
    /// The atlas is then to be replaced.
    pub fn add(&mut self, items: &[Item]) -> Option<Vec<(Place, Mask)>> {
        let mut new = vec![];
        for item in items {
            let Some(key) = MaskKey::of(item) else {
                continue;
            };
            if self.places.contains_key(&key) {
                continue;
            }
            let mask = key.rasterize();
            let place = match &mask {
                Some(mask) => Some(self.shelve(mask)?),
                None => None,
            };
            self.places.insert(key, place);
            new.extend(place.zip(mask));
        }
        Some(new)
    }

    fn shelve(&mut self, mask: &Mask) -> Option<Place> {
        // Steps of height, so that a shelf takes masks of nearly one height.
        let height = mask
            .height
            .next_multiple_of(4.max(mask.height.next_power_of_two() / 8));
        let (side, width) = (self.side, mask.width);
        let fits = |shelf: &Shelf| shelf.height == height && shelf.used + width <= side;
        let at = self.shelves.iter().position(fits).or_else(|| {
            let top = self.shelves.last().map_or(0, |last| last.top + last.height);
            if top + height > side || width > side {
                return None;
            }
            self.shelves.push(Shelf {
                top,
                height,
                used: 0,
            });
            Some(self.shelves.len() - 1)
        })?;
        let shelf = &mut self.shelves[at];
        let place = Place {
            at: [shelf.used, shelf.top],
            from: [mask.left, mask.top],
            size: [width, mask.height],
        };
        shelf.used += width;
        Some(place)
    }
}
