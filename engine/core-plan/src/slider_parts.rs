//! What the `::slider-track`, `::slider-fill` and `::slider-thumb` blocks of a range input ask for.
//! The compiler keeps their literals under reserved keys of the input's dataset.
use exact_core_eval::native_props::string_property;

/// The authored colours, as RGBA, and sizes, in CSS pixels. The host draws its own part for each `None`.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct SliderParts {
    pub track: Option<u32>,
    pub fill: Option<u32>,
    pub thumb: Option<u32>,
    pub track_height: Option<f32>,
    /// The diameter of a round thumb.
    pub thumb_width: Option<f32>,
}

/// The parts in a range input's dataset.
pub fn slider_parts(dataset: &str) -> SliderParts {
    let colour = |key| Some(crate::colour_text(&string_property(dataset, key)?)?[0]);
    let size = |key| {
        let text = string_property(dataset, key)?;
        let pixels = text.strip_suffix("px").unwrap_or(&text);
        Some(f32::from(pixels.parse::<u16>().ok()?))
    };
    SliderParts {
        track: colour("exact-slider-track-color"),
        fill: colour("exact-slider-fill"),
        thumb: colour("exact-slider-thumb-color"),
        track_height: size("exact-slider-track-height"),
        thumb_width: size("exact-slider-thumb-size"),
    }
}
