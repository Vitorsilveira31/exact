//! Publish server-driven screens and measure their emitted modules (LLP 1210.000 D5).

pub mod publish;
pub mod stream;
pub mod webview;

pub use exact_web_sdui::{
    emit_module_js, CELL_GRAPH_MJS, DIAGRAM_MJS, HOST_CORE_MJS, MATH_MJS, SURFACE_HOST_MJS,
};

/// Lazy `<chart>` Leaf Renderer (`<= 2.5 KiB Br`; combined with Chunk 1 + 2 `<= 9.0 KiB Br`).
pub const CHART_MJS: &str = include_str!("sdui/chart.mjs");

/// Strict Brotli compressed byte ceilings (`LLP 1210.000` D5.2).
pub const CHUNK1_MAX_BROTLI: usize = 4_608;
pub const CHUNK2_MAX_BROTLI: usize = 1_843;
pub const COMBINED_MAX_BROTLI: usize = 6_656;
pub const CHART_MAX_BROTLI: usize = 2_560;
pub const COMBINED_WITH_CHART_MAX_BROTLI: usize = 9_216;
pub const MATH_MAX_BROTLI: usize = 1_229;
pub const DIAGRAM_MAX_BROTLI: usize = 1_229;

#[cfg(test)]
#[path = "../sdui/src/node.rs"]
mod node;

/// Measure the emitted module with the same Brotli settings as a publication.
pub fn brotli_size(source: &str) -> usize {
    crate::output_measure::brotli_bytes(emit_module_js(source).as_bytes())
        .expect("measure the emitted module")
}

#[cfg(test)]
#[path = "sdui/chart_tests.rs"]
mod chart_tests;

#[cfg(test)]
#[path = "sdui_tests.rs"]
mod tests;
