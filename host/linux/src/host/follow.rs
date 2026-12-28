//! Follow changes in the measured end while the reader stays there (LLP 1172.002.001).
use super::*;

#[cfg(feature = "follow-end")]
#[derive(Default)]
pub(super) struct Follow {
    pins: HashMap<u32, Pin>,
    scale: f32,
}

#[cfg(feature = "follow-end")]
struct Pin {
    generation: u32,
    pinned: bool,
}

#[cfg(all(feature = "follow-end", target_os = "linux", feature = "commands"))]
impl Follow {
    pub(super) fn clear(&mut self) {
        self.pins.clear();
    }
}

impl<C: Calls, H: Http, const D: bool, const E: bool, const R: bool, const S: u32>
    Host<C, H, D, E, R, S>
{
    #[cfg(feature = "follow-end")]
    pub fn scroll_scale(&mut self, scale: f32) {
        self.follow.scale = scale;
    }

    #[cfg(feature = "follow-end")]
    pub(super) fn observe_followers(&mut self, painted: &Painted) {
        let scene = &self.snapshot;
        for view in &painted.scrollers {
            let node = view.node;
            if self.follow.pins.contains_key(&node)
                || !self.engine.scroll_follows_end(scene.header.revision, node)
            {
                continue;
            }
            if let Some(item) = scene.item(node) {
                // A fitting first frame has no ScrollExtent row. A long one opens at the top.
                self.follow.pins.insert(
                    node,
                    Pin {
                        generation: item.node.generation,
                        pinned: scroll_limit(scene, &item.node) == 0.,
                    },
                );
            }
        }
    }

    #[cfg(feature = "follow-end")]
    pub(super) fn place_followers(&mut self) {
        let scene = &self.snapshot;
        self.follow.pins.retain(|&node, pin| {
            let Some(item) = scene
                .item(node)
                .filter(|i| i.node.generation == pin.generation)
            else {
                self.scroll.remove(&node);
                return false;
            };
            let most = scroll_limit(scene, &item.node);
            let offset = self.scroll.entry(node).or_default();
            *offset = if pin.pinned { most } else { offset.min(most) };
            true
        });
    }

    pub(super) fn user_scroll(&mut self, node: u32, wanted: f32, most: f32) {
        #[cfg(feature = "follow-end")]
        if let Some(pin) = self.follow.pins.get_mut(&node) {
            pin.pinned = (most - wanted.clamp(0., most)) * self.follow.scale.max(1.) <= 1.;
        }
        self.scroll_to(node, wanted, most);
    }
}

#[cfg(feature = "follow-end")]
#[test]
fn a_pinned_list_follows_appends_past_the_last_report() {
    let plan = contract::compile(r#"component App:
  state count = 3
  action append:
    count = count + 1
  view:
    column:
      button "Append" press=append testId="append"
      list listStyle="none" virtualized=true scrollFollowEnd=true estimated-item-height=24 height=72:
        for i in range(count) key=i:
          view height=24
"#).unwrap();
    let mut host = Host::boot(plan, "/", (), (), (256, 144)).unwrap();
    host.frame().unwrap();
    let node = host.presented().unwrap().scrollers[0].node;
    let generation = host.snapshot.item(node).unwrap().node.generation;
    // Desktop registers pins for plain scroll views. Supply a pin here to exercise
    // its precedence when the same node also has a measured list offset.
    host.follow.pins.insert(
        node,
        Pin {
            generation,
            pinned: true,
        },
    );
    host.set_focus(host.find("append"));
    for end in [24., 48.] {
        host.key(Key::Ok).unwrap();
        host.frame().unwrap();
        assert_eq!(host.presented().unwrap().scrollers[0].offset, end);
    }
}
