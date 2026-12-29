//! What `elementFromPoint` and `elementsFromPoint` read: the boxes of the last layout with
//! what the session knows of each.
use super::*;
use exact_core::scene_delta::{StringProperty, TextNode};
use exact_scene::points::{Layer, Points, Reading};
use std::rc::Rc;

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Tell an app that asks what is under a point how far the window has scrolled its page.
    #[cfg(not(exact_core_product))]
    pub fn scroll_page(&mut self, page: [f32; 2]) {
        let known = self.view.measured.as_ref().map_or([0.; 2], |m| m.page);
        if known != page && self.reads_points() {
            self.view.measured.get_or_insert_default().page = page;
        }
    }

    /// Which boxes are open can change without a revision, so each action reads them again.
    pub(super) fn sync_points(&mut self) {
        let reads = |session: &Session<DATA, SELECT>| session.layout_reads().points;
        if !self.session.as_ref().is_some_and(reads) {
            return;
        }
        let points = self.points();
        if let Some((session, points)) = self.session.as_mut().zip(points) {
            session.set_action_points(points);
        }
    }

    pub(super) fn points(&self) -> Option<Points> {
        let session = self.session.as_ref()?;
        if let Some(last) = &self.view.last {
            let scene = self.view.scene.snapshot();
            return Some(self.points_in(session, &scene, &last.tables.sides));
        }
        // A test can run actions without ever taking a revision.
        #[cfg(exact_engine_development)]
        if self.inspect.dev.is_some() {
            let tables = Self::walked(session, &self.view, self.inspect.dev.as_deref()).ok()?;
            let orders = self.selected_tab_orders();
            let sides = tables.sides.clone();
            let scene = exact_scene::Snapshot::for_reading(tables, orders).ok()?;
            return Some(self.points_in(session, &scene, &sides));
        }
        None
    }

    fn points_in(
        &self,
        session: &Session<DATA, SELECT>,
        scene: &exact_scene::Snapshot,
        sides: &exact_scene::Sides,
    ) -> Points {
        let core = session.core();
        let reader = session.reader();
        let open = session.open_modals().unwrap_or_default();
        let shown = crate::screen::Shown::new(open);
        #[cfg(not(exact_core_product))]
        let page = self.view.measured.as_ref().map(|m| m.page);
        #[cfg(exact_core_product)]
        let page: Option<[f32; 2]> = None;
        let page = page.unwrap_or_default().map(f64::from);
        scene.points(sides, page, |node| {
            let slot = self.view.numbers.resolve(&reader, node.node)?;
            let row = reader.get(slot)?;
            let id = row.properties.owned(StringProperty::Id).ok().flatten();
            let layer = self.layer(node.node, &row, id.as_deref(), open)?;
            if layer.is_none() && self.hidden(&row, &shown) {
                return None;
            }
            let style = core.computed_style(slot);
            let clips = style.is_some_and(|s| s.overflow.iter().any(|v| matches!(v, 1..=3)));
            let scrolls = core.is_scroller(slot);
            #[cfg(exact_engine_development)]
            let scrolls = scrolls || self.view.numbers.moved(slot);
            Some(Reading {
                // The build names some of its own elements.
                id: id
                    .filter(|id| !id.is_empty() && !id.starts_with("_exact_"))
                    .map(Rc::from),
                travel: if scrolls {
                    Self::travel(session, &self.view.numbers, slot)
                } else {
                    [0.; 2]
                },
                hears: reader.extended(slot).and_then(|style| style.interactive) != Some(false),
                clips: clips || scrolls,
                layer,
            })
        })
    }

    /// Where a dialog or a popover is among those that are open; the outer none for a closed one.
    fn layer(
        &self,
        _node: u32,
        row: &TextNode,
        id: Option<&str>,
        open: &[String],
    ) -> Option<Option<Layer>> {
        let tag = row.properties.string(StringProperty::SemanticTag);
        let dialog = tag.is_some_and(|tag| tag == "dialog");
        let popover = carried::owned_text(&row.properties, PropId::Popover).is_some();
        if !dialog && !popover {
            return Some(None);
        }
        let opened = id.and_then(|id| open.iter().position(|name| name == id));
        // A test opens a popover without a host.
        #[cfg(exact_engine_development)]
        let opened = opened.or_else(|| Some(open.len() + self.opened_in_test(row)?));
        // The host opens a popover for its button itself, and tells the engine.
        #[cfg(exact_native)]
        let opened = opened.or_else(|| {
            let shown = &self.view.dialogs.presented;
            Some(open.len() + shown.iter().position(|&node| node == _node)?)
        });
        Some(Some(Layer {
            opened: opened?,
            modal: dialog && !popover,
        }))
    }
}
