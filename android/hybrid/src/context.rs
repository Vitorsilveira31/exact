//! A long press or a right click: the closest `contextmenu` action around an element runs, and
//! then the closest menu that `contextPopover` names opens at the finger.
#[cfg(exact_popover_anchor)]
use crate::dialogs::PendingInvokerTransition;
use exact_scene::{flag, ContextMenu, NativeEvent, Snapshot, Target};

/// What `node` itself does for a long press: whether it has an action, and its menu or zero.
pub(crate) fn asks(snapshot: &Snapshot, node: u32) -> Option<(bool, u32)> {
    let flags = snapshot.item(node)?.node.flags;
    let acts = flags & flag::NATIVECONTEXTMENU != 0;
    let menu = snapshot
        .row::<ContextMenu>(node)
        .map_or(0, |(row, _)| row.target);
    (acts || menu != 0).then_some((acts, menu))
}

/// Whether the element is still there and names the menu, after its action has run.
#[cfg(exact_popover_anchor)]
pub(crate) fn names(snapshot: &Snapshot, item: PendingInvokerTransition) -> bool {
    let (node, generation) = item.opener;
    let same = (snapshot.item(node)).is_some_and(|row| row.node.generation == generation);
    same && !snapshot.inert(node)
        && asks(snapshot, node).is_some_and(|(_, menu)| menu == item.target)
}

impl crate::Session {
    /// The closest enabled element with an action and the closest one with a menu. A dialog and a
    /// popover have a window of their own, so the search ends at their root.
    fn context_owners(&self, hit: u32) -> (Option<u32>, Option<u32>) {
        let scene = &self.snapshot;
        let mut owners = (None, None);
        let mut at = Some(hit);
        while let Some(node) = at {
            let row = scene.item(node);
            if row.is_some_and(|row| row.node.flags & flag::DISABLED == 0) {
                let (acts, menu) = asks(scene, node).unwrap_or_default();
                owners.0 = owners.0.or(acts.then_some(node));
                owners.1 = owners.1.or((menu != 0).then_some(node));
            }
            #[cfg(exact_dialogs)]
            if self.dialogs.has_own_window(node) {
                break;
            }
            at = scene.parent(node);
        }
        owners
    }

    /// `value` is the record of the event. Its third and fourth numbers are the point in the page.
    pub(crate) fn context_press(&mut self, hit: Target, value: String, now_ms: u64) -> bool {
        let shown = self.snapshot.item(hit.node);
        if shown.is_none_or(|row| row.node.generation != hit.generation)
            || self.snapshot.inert(hit.node)
        {
            return false;
        }
        let mut place = value.split(',').skip(2).map(str::parse::<f32>);
        let (Some(Ok(x)), Some(Ok(y))) = (place.next(), place.next()) else {
            return false;
        };
        let (action, owner) = self.context_owners(hit.node);
        let generation = |s: &Self, node| s.snapshot.item(node).map_or(0, |i| i.node.generation);
        if let Some(node) = action {
            let event = exact_engine_api::Event::Native {
                target: Target::new(hit.revision, node, generation(self, node)),
                kind: NativeEvent::Contextmenu,
                request: 0,
                value,
            };
            let generation = generation(self, node);
            self.engine.take_prevented();
            if !self.run_displayed(hit.revision, generation, event.into(), now_ms, true) {
                return false;
            }
            if self.engine.take_prevented() {
                return true;
            }
        }
        #[cfg(exact_popover_anchor)]
        if let Some(node) = owner {
            let (_, target) = asks(&self.snapshot, node).unwrap_or_default();
            self.dialogs
                .deferred_invokers
                .push(PendingInvokerTransition {
                    target,
                    command: 4,
                    opener: (node, generation(self, node)),
                    point: Some([x, y].map(f32::to_bits)),
                });
        }
        let _ = (owner, x, y);
        action.or(owner).is_some()
    }
}
