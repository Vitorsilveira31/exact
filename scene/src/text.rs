//! Resolved measurement facts, shared by the scene and the engine interface.
#[cfg(not(exact_core_no_std))]
pub use exact_schema::{
    AxisOffer, Markup, MarkupAtoms, OverflowWrap, Paragraph, TextMeasureRequest as Measurement,
    TextRun, TextStyle as ResolvedStyle, WhiteSpace,
};

#[cfg(exact_core_no_std)]
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum AxisOffer {
    Definite(f32),
    MinContent,
    MaxContent,
}

#[cfg(exact_core_no_std)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct ResolvedStyle {
    pub font_size: f32,
}

#[cfg(exact_core_no_std)]
#[derive(Clone, Copy, Debug)]
pub struct TextRun<'a> {
    pub text: &'a str,
    pub style: ResolvedStyle,
}

#[cfg(exact_core_no_std)]
impl<'a> TextRun<'a> {
    pub fn new(text: &'a str, style: ResolvedStyle) -> Self {
        Self { text, style }
    }
}

#[cfg(exact_core_no_std)]
#[derive(Clone, Copy, Debug)]
pub struct Measurement<'a> {
    pub runs: &'a [TextRun<'a>],
    pub width: AxisOffer,
}

/// The width a line may take in a box of `units` sixty-fourths of a pixel: a line within one
/// unit of its box fits (LLP 1186). Layout measures at this width and painters break lines there.
pub const fn line_offer(units: i32) -> i32 {
    units.saturating_add(1)
}

/// A platform that measures ordered, resolved runs and paragraph.
pub trait StyledPlatform {
    fn measure(&self, request: &Measurement<'_>) -> crate::Metrics;

    /// AppKit samples the space around a title, fitted height and control font before layout.
    #[cfg(all(exact_host_appkit, not(exact_core_no_std)))]
    fn control_metrics(&self, _kind: exact_schema::text::ControlSample, _size: u32) -> [f32; 3] {
        [0.; 3]
    }

    /// Single-line editors may use a different control from a text area.
    fn measure_single_line_field(&self, request: &Measurement<'_>) -> crate::Metrics {
        self.measure_field(request)
    }

    /// The native editor may reserve more height than its text.
    fn measure_field(&self, request: &Measurement<'_>) -> crate::Metrics {
        self.measure(request)
    }

    /// An editor on AppKit without the border of the system.
    fn measure_bare_field(&self, request: &Measurement<'_>) -> crate::Metrics {
        self.measure_field(request)
    }

    /// Whether the platform measures the room that the text of a run can start with, between two
    /// U+FDD0. The core writes it for every host on Linux.
    #[cfg(target_os = "linux")]
    fn measures_room(&self) -> bool {
        false
    }

    /// Whether the platform draws a Markdown text in the sizes and weights of its parts, and so
    /// measures it in them.
    #[cfg(target_os = "linux")]
    fn styles_markdown(&self) -> bool {
        false
    }

    /// The height of the platform's slider, or 0 for the height that layout gives one.
    #[cfg(not(exact_core_product))]
    fn slider_height(&self) -> f32 {
        0.
    }
}

#[cfg(all(exact_host_appkit, not(exact_core_no_std)))]
pub use exact_schema::text::ControlSample;
