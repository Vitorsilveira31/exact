use crate::*;
use std::collections::{BTreeMap, BTreeSet};

/// Maps texture indices to the first texture occupying the same storage.
/// Only a validated destroy releases storage. A view or group cannot access a
/// destroyed texture. Presentation can retain a picture past the last command.
#[derive(Default)]
pub struct TexturePlacements(BTreeMap<u32, u32>);

impl TexturePlacements {
    pub fn plan(frame: &Frame) -> Self {
        Self::plan_excluding(frame, |_| false)
    }

    /// External storage can outlive its handle. It must neither supply a slot
    /// nor consume one that later allocations may reuse.
    pub fn plan_excluding(frame: &Frame, external: impl Fn(u32) -> bool) -> Self {
        use Command::*;
        let mut slots = Self::default();
        if !frame
            .commands
            .iter()
            .any(|c| matches!(c, Destroy(Kind::Texture, _)))
        {
            return slots;
        }
        // Exclude every picture before assigning slots. A presented texture
        // must neither inherit a previous slot nor lend it after destruction.
        let presented: BTreeSet<_> = frame
            .commands
            .iter()
            .filter_map(|c| match c {
                Present { target } => Some(target.texture().index),
                _ => None,
            })
            .collect();
        let mut live = BTreeMap::new();
        let mut free: Vec<(&TextureDesc, u32, u32)> = Vec::new();
        for c in &frame.commands {
            match c {
                CreateTexture(h, d) | CreateMipTexture(h, d, _)
                    if !d.usage.contains(TextureUsage::TRANSIENT)
                        && !external(h.index)
                        && !presented.contains(&h.index) =>
                {
                    let levels = if let CreateMipTexture(_, _, n) = c {
                        *n
                    } else {
                        1
                    };
                    let root = if let Some(i) = free
                        .iter()
                        .position(|&(desc, n, _)| d == desc && levels == n)
                    {
                        let (_, _, root) = free.swap_remove(i);
                        slots.0.insert(root, root);
                        slots.0.insert(h.index, root);
                        root
                    } else {
                        h.index
                    };
                    live.insert(h.index, (d, levels, root));
                }
                Destroy(Kind::Texture, h) => {
                    if let Some(slot) = live.remove(&h.index) {
                        free.push(slot);
                    }
                }
                _ => {}
            }
        }
        slots
    }

    /// None selects the normal allocator. The root itself allocates the slot.
    pub fn root(&self, index: u32) -> Option<u32> {
        self.0.get(&index).copied()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn placement_requires_release_and_matching_mips_and_usage() {
        let create = |i, levels, usage| {
            Command::CreateMipTexture(
                Handle::new(i, 1),
                TextureDesc {
                    size: Size {
                        width: 8,
                        height: 8,
                    },
                    layers: 0,
                    format: Format::Rgba8Unorm,
                    samples: SampleCount::One,
                    usage,
                },
                levels,
            )
        };
        let release = |i| Command::Destroy(Kind::Texture, Handle::new(i, 1));
        let usage = TextureUsage::TEXTURE_BINDING;
        let mut frame = Frame {
            bytes: vec![],
            commands: vec![
                create(0, 2, usage),
                create(1, 2, usage),
                release(0),
                create(2, 1, usage),
                create(3, 2, TextureUsage::COPY_DST),
                create(4, 2, usage),
                create(5, 2, usage),
                release(4),
                create(6, 2, usage),
            ],
        };
        validate(&frame, &ResourceTable::new(1, Capabilities::default())).unwrap();
        let slots = TexturePlacements::plan(&frame);
        assert_eq!(slots.0, BTreeMap::from([(0, 0), (4, 0), (6, 0)]));
        let slots = TexturePlacements::plan_excluding(&frame, |id| id == 0);
        assert_eq!(slots.0, BTreeMap::from([(4, 4), (6, 4)]));
        let slots = TexturePlacements::plan_excluding(&frame, |id| id == 4);
        assert_eq!(slots.0, BTreeMap::from([(0, 0), (5, 0)]));

        frame.commands.insert(
            6,
            Command::Present {
                target: PresentTarget::SharedTexture(Handle::new(4, 1)),
            },
        );
        validate(&frame, &ResourceTable::new(1, Capabilities::default())).unwrap();
        assert_eq!(
            TexturePlacements::plan(&frame).0,
            BTreeMap::from([(0, 0), (5, 0)])
        );
        frame.commands.push(Command::Present {
            target: PresentTarget::SharedTexture(Handle::new(5, 1)),
        });
        assert_eq!(
            TexturePlacements::plan(&frame).0,
            BTreeMap::from([(0, 0), (6, 0)])
        );
    }
}
