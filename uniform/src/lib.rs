//! The uniform renderer (LLP 1172.023.007): the scene's display list as GPU frames that
//! give the same picture on every device.
//!
//! [`lower`] turns a display list into a [`Page`] in device pixels, on the CPU, so every
//! device is given the same numbers. [`Renderer`] keeps a page and turns it into `gpu/device`
//! frames.
#![forbid(unsafe_code)]
mod again;
mod atlas;
mod bytes;
mod copy;
mod cover;
mod gradient;
mod letter;
mod lower;
mod outline;
mod parts;
mod picture;
mod quick;
mod render;
mod rest;
mod shadow;
mod tiles;
mod vector;
mod whole;
mod workers;

pub use again::{Again, Stand, Stood, again};
pub use bytes::Bytes;
pub use copy::{COPY_WGSL, Copier, Pull};
pub use cover::uncover;
pub use exact_uniform_text::{Face, GlyphKey};
pub use gradient::{Gradient, Ramp};
pub use letter::{Letter, LetterKey};
pub use lower::{
    Apart, Corners, Fade, Glyph, Group, Image, Item, Lack, Outlined, Page, Quad, Scheme, Shape,
    lower,
};
pub use outline::Outline;
pub use picture::{Picture, Pictures, RasterKey};
pub use quick::{QuickMap, QuickSet};
pub use render::{PAGE_WGSL, Renderer, vertex_layout};
pub use rest::lower_rest;
pub use shadow::{Blurred, Shadow};
pub use tiles::{Layer, LayerKey, Memory, Place, Plan, Port, Shows, Tile, Tiles};
pub use vector::Vectors;
pub use whole::{Spans, Whole};
pub use workers::{Encoded, Workers};

#[cfg(test)]
mod tests;
