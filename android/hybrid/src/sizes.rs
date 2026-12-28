//! A `resize` listener hears the size of its content box once Kotlin shows it, and a
//! `truncationchange` listener whether its text is cut (LLP 1258.003 D4). Both are the layout's
//! own, so Kotlin neither measures nor sends them.
use crate::Session;
use exact_engine_api::{Event, ShownInput, ShownInputs, Verdict};
use exact_scene::{NativeEvent, Site, Target};
use std::collections::BTreeMap;

/// What a listener heard last.
#[derive(Clone, Copy, PartialEq)]
enum Heard {
    Size([f32; 2]),
    Truncation(u32),
}

/// What the listeners of each node and event heard last, and the mount that heard it.
#[derive(Default)]
pub(crate) struct Sizes {
    heard: BTreeMap<(u32, u32), (u32, Heard)>,
    /// An acknowledgement carries no time, so a request that a listener makes takes the latest.
    pub now_ms: u64,
}

impl Session {
    /// Report each content box that has another size in the revision now shown, and each text
    /// that is cut or whole again. As in `ResizeObserver`, a new listener that is not displayed
    /// hears zero.
    pub(crate) fn report_sizes(&mut self) {
        let mut heard = BTreeMap::new();
        let mut due = Vec::new();
        let revision = self.snapshot.header.revision;
        for (site, _) in self.snapshot.rows::<Site>().values() {
            let Some(item) = self.snapshot.item(site.node) else {
                continue;
            };
            let generation = item.node.generation;
            let size = Heard::Size([site.content_width, site.content_height]);
            let readings = [
                (site.resize != 0).then_some((NativeEvent::Resize, size)),
                (site.truncation != 0)
                    .then_some((NativeEvent::Truncation, Heard::Truncation(site.truncation))),
            ];
            for (kind, reading) in readings.into_iter().flatten() {
                let key = (site.node, kind as u32);
                let last = self.sizes.heard.get(&key).copied();
                let last = last.filter(|last| last.0 == generation);
                if last != Some((generation, reading)) {
                    due.push((Target::new(revision, site.node, generation), kind, last));
                }
                heard.insert(key, (generation, reading));
            }
        }
        self.sizes.heard = heard;
        if due.is_empty() {
            return;
        }
        for (target, kind, last) in due {
            let report = Event::Native {
                target,
                kind,
                request: 0,
                value: String::new(),
            };
            let posted = ShownInputs::post_shown(
                crate::core_engine::core(&mut self.engine),
                self.shown_identity,
                revision,
                target.generation,
                ShownInput::from(report),
            );
            if posted == Verdict::Queued {
                self.drain_engine();
            } else {
                // The next revision reports it again.
                let key = (target.node, kind as u32);
                match last {
                    Some(last) => self.sizes.heard.insert(key, last),
                    None => self.sizes.heard.remove(&key),
                };
            }
        }
        self.pump_loader(self.sizes.now_ms);
    }
}
