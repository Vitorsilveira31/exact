//! Exhaustive selection of generated `Scene.h` / `Scene.swift` header pairs across
//! feature catalogues (`LLP 1236.000` D3).

use std::{
    fs,
    path::{Path, PathBuf},
};

impl super::core_product::Selected {
    pub(super) fn scene_headers(
        &self,
        admission: bool,
        vectors: bool,
        native: bool,
        typography: bool,
        images: bool,
    ) -> (&'static str, &'static str) {
        use exact_scene::OptionalHeaders::{Native, Standalone};
        let tier2 = self.is_tier2();
        let hatches = self.config.uikit.hatches;
        let audio = self.config.playback.audio;
        let keys = self.config.uikit.shortcut_rows;
        let hints = self.config.button_hints;
        if !native && !admission && (keys || hints) {
            Standalone(keys, hints, typography, vectors, images, tier2).headers()
        } else if audio || hatches || self.config.field_decorations {
            Native(
                audio,
                hatches,
                self.config.field_decorations,
                admission,
                vectors,
                images,
                tier2,
            )
            .headers()
        } else {
            scene_headers(admission, vectors, native, typography, images, tier2)
        }
    }
}

/// Writes the scene's header and Swift, and the Swift of each optional wire that the app reads.
pub(super) fn write(
    out: &Path,
    (header, scene): (&str, &str),
    (exgl, shadow, motion): (bool, bool, bool),
    sources: &mut Vec<PathBuf>,
) -> crate::Result<()> {
    fs::write(out.join("Scene.h"), header)?;
    for (selected, name, text) in [
        (exgl, "ExglWire.swift", exact_scene::EXGL_SWIFT),
        (shadow, "ShadowWire.swift", exact_scene::SHADOW_SWIFT),
        (motion, "MotionWire.swift", exact_scene::MOTION_SWIFT),
        (true, "Scene.swift", scene),
    ] {
        if selected {
            let file = out.join(name);
            fs::write(&file, text)?;
            sources.push(file);
        }
    }
    Ok(())
}

/// Whether the dialog rows of a product hold a `::backdrop`. The fields change the size of the row,
/// so the Rust archive and the Swift host of each product both take this answer. A `reloadable`
/// host has the fields before it knows its plan.
pub(super) fn holds_backdrops(plan: &exact_plan::Plan, reloadable: bool) -> bool {
    reloadable || exact_core_plan::backdrops::has_backdrops(plan)
}

/// Select the generated C and Swift scene header pair for the build's active catalogue.
pub fn scene_headers(
    admission: bool,
    vectors: bool,
    native: bool,
    typography: bool,
    images: bool,
    tier2: bool,
) -> (&'static str, &'static str) {
    let select = if images {
        exact_scene_images::scene_headers
    } else {
        exact_scene::scene_headers
    };
    select(admission, vectors, native, typography, tier2)
}

#[cfg(test)]
pub(super) fn panel(area: &str) -> exact_plan::Plan {
    contract::compile(&format!(
        r#"component App:
  view:
    column:
      button "Word" anchor-name="--word" popovertarget="definition"
      column id="definition" popover="auto" {area}:
        text "Definition"
"#
    ))
    .unwrap()
}

#[cfg(test)]
#[path = "scene_headers_tests.rs"]
mod tests;
