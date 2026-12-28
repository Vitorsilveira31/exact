//! The content box of an element, which `resize` reports.
use super::*;
use exact_core::scene_delta::TextNode;

/// The left, top, width and height of the content box, from the corner of the padding box.
pub(crate) fn measure(core: &exact_core::CoreSession, row: &TextNode) -> [f32; 4] {
    let [_, _, width, height] = core.host_frame(row);
    let [top, right, bottom, left] = core
        .layout_driver()
        .map(|layout| layout.scroll_padding(row.id).0)
        .unwrap_or_default()
        .map(|v| v as f32 / 64.);
    let [bt, br, bb, bl] = core
        .computed_style(row.id)
        .map(|style| style.layout_border())
        .unwrap_or_default();
    [
        left,
        top,
        (width - left - right - bl - br).max(0.),
        (height - top - bottom - bt - bb).max(0.),
    ]
}

/// The width, the height and a `DOMRectReadOnly`.
pub(crate) fn arguments(content: [f32; 4]) -> [Value; 3] {
    let [x, y, w, h] = content.map(f64::from);
    let rect = [x, y, w, h, y, x + w, y + h, x].map(Value::Number);
    [
        Value::Number(w),
        Value::Number(h),
        Value::record(rect.into()),
    ]
}

#[cfg(feature = "intersections")]
impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Whether the app has a `resize` action. A host without one asks nothing else here.
    pub fn hears_resizes(&self) -> bool {
        let handlers = &self.plan.handlers;
        handlers.iter().any(|h| h.event == EventKind::Resize)
    }

    /// The node and generation of each element of `scene` with a `resize` action, in document
    /// order.
    pub fn resize_observers(&self, scene: &exact_scene::Snapshot) -> Vec<(u32, u32)> {
        let Some(session) = self.session.as_ref() else {
            return Vec::new();
        };
        let reader = session.reader();
        self.mounted_slots(&reader)
            .filter(|&slot| session.handler(slot, EventKind::Resize).is_some())
            .filter_map(|slot| {
                let node = reader.number(slot)?;
                Some((node, scene.item(node)?.node.generation))
            })
            .collect()
    }

    /// The left, top, width and height of the content box in the current layout.
    pub fn content_box(&self, node: u32) -> Option<[f32; 4]> {
        let (session, slot) = self.mounted_node(node)?;
        let row = session.reader().get(slot)?;
        Some(measure(session.core(), &row))
    }
}
