//! A `resize` listener hears the size of its content box once Kotlin shows it (LLP 1258.003 D4).
//! The size is the layout's own, so Kotlin neither measures it nor sends it.
use crate::Session;
use exact_engine_api::{Event, ShownInput, ShownInputs, Verdict};
use exact_scene::{NativeEvent, Site, Target};
use std::collections::BTreeMap;

/// The mount and the size that each listener heard last.
#[derive(Default)]
pub(crate) struct Sizes {
    heard: BTreeMap<u32, (u32, [f32; 2])>,
    /// An acknowledgement carries no time, so a request that a listener makes takes the latest.
    pub now_ms: u64,
}

impl Session {
    /// Report each content box that has another size in the revision now shown.
    /// As in `ResizeObserver`, a new listener that is not displayed hears zero.
    pub(crate) fn report_sizes(&mut self) {
        let mut heard = BTreeMap::new();
        let mut due = Vec::new();
        let revision = self.snapshot.header.revision;
        for (site, _) in self.snapshot.rows::<Site>().values() {
            let node = site.node;
            let Some(item) = self.snapshot.item(node).filter(|_| site.resize != 0) else {
                continue;
            };
            let generation = item.node.generation;
            let last = self.sizes.heard.get(&node).copied();
            let last = last.filter(|last| last.0 == generation);
            let size = (generation, [site.content_width, site.content_height]);
            if last != Some(size) {
                due.push((Target::new(revision, node, generation), last));
            }
            heard.insert(node, size);
        }
        self.sizes.heard = heard;
        if due.is_empty() {
            return;
        }
        for (target, last) in due {
            let report = Event::Native {
                target,
                kind: NativeEvent::Resize,
                request: 0,
                value: String::new(),
            };
            let posted = ShownInputs::post_shown(
                &mut self.engine,
                self.shown_identity,
                revision,
                target.generation,
                ShownInput::from(report),
            );
            if posted == Verdict::Queued {
                self.drain_engine();
            } else {
                // The next revision reports it again.
                match last {
                    Some(last) => self.sizes.heard.insert(target.node, last),
                    None => self.sizes.heard.remove(&target.node),
                };
            }
        }
        self.pump_loader(self.sizes.now_ms);
    }
}
