//! The `::backdrop` of a dialog, for a host that opens each dialog in its own window.
use super::*;
use exact_core::scene_delta::columns::Value;
use exact_core_plan::{backdrops, vocab::PropId};

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// The `::backdrop` of the dialog `node`, with its tokens resolved.
    pub fn dialog_backdrop(&self, node: u32) -> Option<backdrops::Backdrop> {
        let reader = self.session.as_ref()?.reader();
        let slot = self.view.numbers.resolve(&reader, node)?;
        let props = reader.get(slot)?.properties.carried()?;
        let Value::Str(dataset) = props.get(PropId::Dataset as u16)? else {
            return None;
        };
        dataset.with_str(|dataset| backdrops::backdrop(&self.plan, dataset))
    }
}
