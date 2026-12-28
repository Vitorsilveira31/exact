//! Tells an element with a `resize` action the size of its content box, when the element first
//! shows and after each change.
use super::{Action, Backend, Target};
use std::collections::{HashMap, HashSet};

fn size(host: &impl Backend, node: u32) -> Option<[f32; 2]> {
    let [_, _, width, height] = host.surface().engine.content_box(node)?;
    Some([width, height])
}

/// What each shown element was last told, by node and generation.
#[derive(Default)]
pub(in crate::desktop) struct Sizes {
    /// Whether the app has such an action, read once.
    hears: Option<bool>,
    /// The scene in which every element has heard its size.
    scene: Option<(u64, u64)>,
    told: HashMap<(u32, u32), [f32; 2]>,
}

impl Sizes {
    /// An action can change the scene. The elements after it are measured when the new frame is
    /// on screen.
    pub fn report(&mut self, host: &mut impl Backend, active: u64) -> Result<(), String> {
        let surface = host.surface();
        let engine = surface.engine;
        if !*self.hears.get_or_insert_with(|| engine.hears_resizes()) {
            return Ok(());
        }
        let scene = surface.view.snapshot;
        let shown = Some((scene.header.session, scene.header.revision));
        if self.scene == shown {
            return Ok(());
        }
        let observers = engine.resize_observers(scene);
        let mounted: HashSet<_> = observers.iter().collect();
        self.told.retain(|told, _| mounted.contains(told));
        for (node, generation) in observers {
            let Some(now) = size(host, node) else {
                continue;
            };
            if self.told.get(&(node, generation)) == Some(&now) {
                continue;
            }
            host.input(Action::Resize(Target {
                visit: active,
                node,
                generation,
            }))?;
            // An action that sizes its own element through state does not hear of that, or it could
            // run forever. What a reply changes later is a new size.
            let after = size(host, node).unwrap_or(now);
            self.told.insert((node, generation), after);
            if host.stale() {
                return Ok(());
            }
        }
        self.scene = shown;
        Ok(())
    }
}
