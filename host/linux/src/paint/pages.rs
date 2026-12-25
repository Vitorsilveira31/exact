//! Where a frame shows each `iframe`, for a window that puts a web view there (LLP 1271.009).
use super::Rect;

/// One `iframe` in layout units.
#[derive(Clone, Debug)]
pub struct PageBox {
    pub node: u32,
    /// The box inside its border, at the scroll offsets painted. It is empty behind a modal
    /// dialog, where nobody can use the page.
    pub rect: Rect,
    /// What its clipping ancestors let through.
    pub clip: Rect,
    /// What the frame draws over it.
    pub above: Vec<Rect>,
}

/// Take these pages away for a modal dialog that the frame draws next.
pub(super) fn retire(pages: &mut [PageBox]) {
    for page in pages {
        page.rect = Rect::default();
        page.above.clear();
    }
}

/// Note a box that the frame draws after these pages.
pub(super) fn cover(pages: &mut [PageBox], rect: Rect) {
    for page in pages {
        let over = rect.intersect(page.rect).intersect(page.clip);
        if !over.is_empty() {
            page.above.push(over);
        }
    }
}
