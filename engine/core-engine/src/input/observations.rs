//! A measurement names the applied site. Only the live clip fraction comes from AppKit.
use super::*;
use exact_core::SlotId;
use exact_plan::{EventKind, NodesId};
#[cfg(test)]
use exact_scene::NativeEvent;
use exact_scene::Site;

fn measure(
    core: &exact_core::CoreSession,
    row: &exact_core::scene_delta::TextNode,
    site: &mut Site,
) {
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
    site.content_x = left;
    site.content_y = top;
    site.content_width = (width - left - right - bl - br).max(0.);
    site.content_height = (height - top - bottom - bt - bb).max(0.);
}

pub(crate) fn project(
    plan: &Plan,
    declaration: u32,
    core: &exact_core::CoreSession,
    row: &exact_core::scene_delta::TextNode,
    node: u32,
    sides: &mut exact_scene::Sides,
) {
    if declaration == exact_core_plan::lists::VIEW {
        return;
    }
    let mut site = Site::new(node, declaration);
    let item = plan.node(NodesId(declaration));
    for id in item.handlers.iter() {
        match plan.handler(id).event {
            EventKind::Resize => site.resize = 1,
            EventKind::Intersect => site.intersect = 1,
            EventKind::Truncationchange => site.truncation = 1,
            _ => {}
        }
    }
    if site.resize != 0 {
        measure(core, row, &mut site);
    }
    if site.intersect != 0 {
        let margin = crate::root_margin::RootMargin::read(plan, &item);
        (site.margin, site.margin_percent) = (margin.sides, margin.percent);
    }
    if site.truncation != 0 {
        let cut = core.layout_driver().is_some_and(|d| d.cuts_text(row.id));
        site.truncation += u32::from(cut);
    }
    site.observer_root = u32::from(
        core.computed_style(row.id)
            .is_some_and(|s| s.overflow.iter().any(|v| matches!(v, 1..=3))),
    );
    if site.resize | site.intersect | site.truncation | site.observer_root != 0 {
        let entry = sides.sites.entry(node.into()).or_default();
        site.grouped_edges = entry.0.grouped_edges;
        entry.0 = site;
    }
}

fn arguments(kind: EventKind, site: Site, value: &str) -> Option<Vec<Value>> {
    match kind {
        EventKind::Resize if site.resize != 0 && value.is_empty() => {
            let [x, y, w, h] = [
                site.content_x,
                site.content_y,
                site.content_width,
                site.content_height,
            ]
            .map(f64::from);
            let rect = Value::record([x, y, w, h, y, x + w, y + h, x].map(Value::Number).into());
            Some(vec![Value::Number(w), Value::Number(h), rect])
        }
        EventKind::Truncationchange if site.truncation != 0 && value.is_empty() => {
            Some(vec![Value::Bool(site.truncation == 2)])
        }
        EventKind::Intersect if site.intersect != 0 && value.len() <= 32 => {
            let (inside, number) = value.split_once(',')?;
            let ratio = number.parse::<f64>().ok()?;
            let inside = match inside {
                "1" => true,
                "0" if ratio == 0. => false,
                _ => return None,
            };
            (0.0..=1.0).contains(&ratio).then(|| {
                vec![Value::record(vec![
                    Value::Bool(inside),
                    Value::Number(ratio),
                ])]
            })
        }
        _ => None,
    }
}

#[derive(Default)]
pub(crate) struct Readings {
    revision: u64,
    resized: std::collections::BTreeSet<u32>,
    /// The texts that said whether they are cut.
    told: std::collections::BTreeSet<u32>,
    feedback: std::collections::BTreeMap<u32, (u64, u32, (f32, f32))>,
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    pub(super) fn observe(
        &mut self,
        target: Target,
        event: EventKind,
        request: u64,
        value: &str,
        writes: &mut Vec<Write>,
    ) -> Verdict {
        let Some(session) = self.session.as_ref() else {
            return Verdict::Ended;
        };
        let Some(id) = session.shown_target(&self.view.numbers, target.node, target.generation)
        else {
            return Verdict::Dropped;
        };
        let site = {
            let scene = self.view.scene.snapshot();
            if self.view.status.recovering()
                || self.view.status.in_flight()
                || target.revision != scene.header.revision
                || !scene
                    .item(target.node)
                    .is_some_and(|item| item.node.generation == target.generation)
            {
                return Verdict::Dropped;
            }
            let Some((site, _)) = scene.row::<Site>(target.node) else {
                return Verdict::Dropped;
            };
            *site
        };
        let Some(args) = arguments(event, site, value) else {
            return Verdict::AppRefused;
        };
        if request != 0 || session.handler(id, event).is_none() {
            return Verdict::Dropped;
        }
        self.receiver.readings.show(target.revision);
        let before = match event {
            EventKind::Resize if self.receiver.readings.accept(target, site) => self.live_size(id),
            EventKind::Truncationchange if self.receiver.readings.told.insert(target.node) => None,
            EventKind::Resize | EventKind::Truncationchange => return Verdict::Dropped,
            _ => None,
        };
        let result = self.deliver_action_args(id, event, &args, writes);
        if let Some(before) = before.filter(|_| result == Verdict::Accepted) {
            if let Some(size) = self.live_size(id).filter(|size| *size != before) {
                self.receiver.readings.feedback.insert(
                    target.node,
                    (target.revision.wrapping_add(1), target.generation, size),
                );
            }
        }
        result
    }

    // A previous listener can already have changed this box since publication.
    fn live_size(&self, id: SlotId) -> Option<(f32, f32)> {
        let session = self.session.as_ref()?;
        let row = session.reader().get(id)?;
        let mut site = Site::default();
        measure(session.core(), &row, &mut site);
        Some((site.content_width, site.content_height))
    }
}

impl Readings {
    /// Forget what an earlier revision reported.
    fn show(&mut self, revision: u64) {
        if self.revision != revision {
            self.resized.clear();
            self.told.clear();
            self.feedback.retain(|_, value| value.0 == revision);
            self.revision = revision;
        }
    }

    fn accept(&mut self, target: Target, site: Site) -> bool {
        let size = (site.content_width, site.content_height);
        self.resized.insert(target.node)
            && self.feedback.remove(&target.node)
                != Some((target.revision, target.generation, size))
    }
}

#[cfg(test)]
#[path = "observations_tests.rs"]
mod tests;
