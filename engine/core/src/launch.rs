//! The boxes a launch mounts, lowered from an admitted plan.
use crate::{
    layout_seam::{Constraints, LayoutKind},
    scene_names,
    style_ir::{StyleIr, StyleRule, StyleSite},
    CoreFault, CoreSession, CoreVerdict, SlotId, Turn,
};
use alloc::vec::Vec;

/// The static boxes one launch can mount.
pub const MOUNT_LIMIT: usize = 50_000;
const _: () = assert!(MOUNT_LIMIT <= crate::slot::SLOT_LIMIT as usize);

struct LaunchBox<'a> {
    kind: LayoutKind,
    /// The index of a box pushed earlier.
    parent: Option<u32>,
    text: &'a str,
    site: StyleSite,
}

pub struct LaunchScene<'a> {
    space: Constraints,
    boxes: Vec<LaunchBox<'a>>,
}

impl<'a> LaunchScene<'a> {
    pub fn new(space: Constraints) -> Self {
        Self {
            space,
            boxes: Vec::new(),
        }
    }

    pub fn push(
        &mut self,
        kind: LayoutKind,
        parent: Option<u32>,
        text: &'a str,
        rules: &[StyleRule],
    ) -> Result<(), CoreFault> {
        self.boxes.push(LaunchBox {
            kind,
            parent,
            text,
            site: StyleSite::new(StyleIr::compile(rules)?),
        });
        Ok(())
    }

    /// Refuse a negative root size, and a parent that is not mounted first or cannot hold
    /// its child.
    pub fn check(self) -> Result<Self, CoreFault> {
        let holds = |(i, node): (usize, &LaunchBox)| {
            node.parent.is_none_or(|p| {
                let parent = self.boxes[..i].get(p as usize);
                parent.is_some_and(|parent| parent.kind.accepts_child(node.kind))
            })
        };
        let sized = self.boxes.is_empty() || self.space.width >= 0 && self.space.height >= 0;
        if sized && self.boxes.iter().enumerate().all(holds) {
            Ok(self)
        } else {
            Err(CoreFault::InvalidPlan)
        }
    }
}

impl CoreSession {
    /// Mount a stateless launch, naming the boxes that `shows` selects.
    pub fn boot_named(
        &mut self,
        scene: &LaunchScene<'_>,
        mut shows: impl FnMut(usize) -> bool,
    ) -> Result<scene_names::Names, CoreVerdict> {
        let mut names = scene_names::Names::default();
        self.turn(|t| t.mount_launch(scene, |_, i, id| names.show(id, shows(i))))?;
        Ok(names)
    }

    /// Replace the mounted nodes atomically. Only a successful replacement retires UI
    /// continuations.
    pub fn reload(
        &mut self,
        mount: impl FnOnce(&mut Turn<'_>) -> Result<(), CoreFault>,
    ) -> Result<(), CoreVerdict> {
        let generation = self
            .door
            .next_ui_generation()
            .ok_or(CoreVerdict::ResourceExhausted)?;
        let previous = self.reader();
        self.turn(|t| {
            for index in 0..previous.len() {
                let node = previous.node_at(index).ok_or(CoreFault::StaleSlot)?;
                let id = node.id;
                // Removing a window also stages removal of every mounted member.
                if t.session.keyed.window_owners.get(id.bits()).is_none()
                    && (node.layout.is_none() || t.session.layout.output(id).is_some())
                {
                    t.remove(id)?;
                }
            }
            mount(t)
        })?;
        self.door.install_ui_generation(generation);
        Ok(())
    }
}

impl Turn<'_> {
    /// Mount the boxes in order. `mount` applies each box's authored fields in this turn.
    pub fn mount_launch(
        &mut self,
        scene: &LaunchScene<'_>,
        mut mount: impl FnMut(&mut Self, usize, SlotId) -> Result<(), CoreFault>,
    ) -> Result<(), CoreFault> {
        let mut mounted = Vec::new();
        self.stage(|_| Ok(mounted.try_reserve_exact(scene.boxes.len())?))?;
        for (index, node) in scene.boxes.iter().enumerate() {
            let parent = match node.parent {
                Some(p) => Some(*mounted.get(p as usize).ok_or(CoreFault::InvalidPlan)?),
                None => None,
            };
            let site = node.site.clone();
            let id = self.layout_node(node.text, parent, node.kind, scene.space, site)?;
            if let Err(fault) = mount(self, index, id) {
                self.fault = Some(fault);
                return Err(fault);
            }
            mounted.push(id);
        }
        Ok(())
    }
}
