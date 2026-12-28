//! The styled parts of a range input, for a host that draws its slider.
use super::*;
use exact_core_plan::{
    slider_parts::{slider_parts, SliderParts},
    vocab::PropId,
};

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub fn slider_parts(&self, node: u32) -> SliderParts {
        self.properties(node)
            .and_then(|properties| properties.carried())
            .and_then(|set| {
                carried::column_text(set.as_ref(), PropId::Dataset)
                    .map(|dataset| dataset.with_str(slider_parts))
            })
            .unwrap_or_default()
    }
}
