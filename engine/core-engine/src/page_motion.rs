//! How a route enters and leaves (LLP 1013 D1), for a host that moves the pages itself.
use super::*;
use exact_core::scene_delta::columns::Value;
use exact_core_plan::paint::PaintInputs;
use exact_core_plan::{page_motion, vocab::PropId, Declaration};

/// The keyframes of a page: how long they last in milliseconds, and their wire. A page that
/// changes at once has neither.
pub type PageKeyframes = (f32, String);

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// How the page `node` comes in and how it goes away. A page that says only one of the two
    /// changes at once the other way, and one that says neither has the platform's own movement.
    pub fn page_motion(&self, node: u32) -> [Option<PageKeyframes>; 2] {
        let texts = self.page_dataset(node).unwrap_or_default();
        let says = texts.iter().any(Option::is_some);
        texts.map(|text| {
            let Some(text) = text else {
                return says.then(Default::default);
            };
            let text = exact_plan::Value::str(&text);
            match exact_core_plan::parse_keyframe_animation(&self.plan, true, &text)? {
                Declaration::KeyframeAnims(list) => {
                    let ends = |a: &exact_core_plan::paint::AnimEntry| a.animation().end_time();
                    let end = list.entries().iter().map(ends).fold(0., f64::max);
                    let paint = PaintInputs {
                        animations: [&[], list.entries()],
                        ..Default::default()
                    };
                    let (_, wire) = carried::keyframe_anim_row(node, Some(&paint)).ok()??;
                    Some(((end * 1000.) as f32, wire))
                }
                _ => Some(Default::default()),
            }
        })
    }

    fn page_dataset(&self, node: u32) -> Option<[Option<String>; 2]> {
        let reader = self.session.as_ref()?.reader();
        let slot = self.view.numbers.resolve(&reader, node)?;
        let props = reader.get(slot)?.properties.carried()?;
        let Value::Str(dataset) = props.get(PropId::Dataset as u16)? else {
            return None;
        };
        Some(dataset.with_str(page_motion::page_motion))
    }
}
