//! Lower runtime buffer offsets to ordinary, persistent bind groups.
use crate::{BindGroup, BindGroupLayout, Binding, BindingResource, Command, Handle, Kind};
use std::collections::BTreeMap;

/// A binding number and the full byte length of its backing buffer.
#[derive(Clone, Copy, Debug)]
pub struct OffsetBinding {
    pub binding: u32,
    pub buffer_size: u64,
}

/// One layout and its immutable base bindings in one device generation.
/// Keep the resources alive until retirement. Rebuild after device loss.
/// Use a bounded set of tuples. Every distinct tuple retains a group until
/// retirement. Buffer alias rules still apply across disjoint writable slices.
/// If a frame is refused or discarded, retry it or call [Self::discard_from].
pub struct OffsetPlan {
    layout: Handle<BindGroupLayout>,
    entries: Vec<Binding>,
    // Entry index and largest legal delta, in the caller's tuple order.
    slots: Vec<(usize, u64)>,
    groups: BTreeMap<Vec<u64>, Handle<BindGroup>>,
}

impl OffsetPlan {
    /// Each runtime tuple follows the order of `dynamic`. Selected buffers
    /// keep their binding size. Both base and added byte offsets must be
    /// multiples of 256 for portable uniform and storage bindings.
    pub fn new(
        layout: Handle<BindGroupLayout>,
        entries: Vec<Binding>,
        dynamic: &[OffsetBinding],
    ) -> Result<Self, String> {
        let mut indices = BTreeMap::new();
        for (i, entry) in entries.iter().enumerate() {
            if indices.insert(entry.binding, i).is_some() {
                return Err(format!("supply binding {} only once", entry.binding));
            }
            let current = match &entry.resource {
                BindingResource::Buffer(h, ..) => h.generation == layout.generation,
                BindingResource::Sampler(h) => h.generation == layout.generation,
                BindingResource::Texture(h) => h.generation == layout.generation,
                BindingResource::TextureHeap(views) => {
                    views.iter().all(|h| h.generation == layout.generation)
                }
            };
            if !current {
                return Err(format!(
                    "rebuild binding {} for the layout generation",
                    entry.binding
                ));
            }
        }
        let mut slots = Vec::with_capacity(dynamic.len());
        for &OffsetBinding {
            binding,
            buffer_size,
        } in dynamic
        {
            let index = indices
                .remove(&binding)
                .ok_or_else(|| format!("select existing binding {binding} exactly once"))?;
            let BindingResource::Buffer(_, base, size) = entries[index].resource else {
                return Err(format!("select a buffer for dynamic binding {binding}"));
            };
            if !base.is_multiple_of(256) || size == 0 {
                return Err(format!(
                    "give binding {binding} a 256-byte aligned base and positive size"
                ));
            }
            let limit = buffer_size
                .checked_sub(base)
                .and_then(|n| n.checked_sub(size))
                .ok_or_else(|| format!("fit binding {binding} inside its buffer"))?;
            slots.push((index, limit));
        }
        Ok(Self {
            layout,
            entries,
            slots,
            groups: BTreeMap::new(),
        })
    }

    /// Prepare all tuples before beginning the pass, then use each result
    /// with `SetComputeBindGroup` or `SetBindGroup`. Supply the session's
    /// next unused bind group handle. Only a new tuple advances it.
    pub fn prepare(
        &mut self,
        offsets: &[u64],
        next: &mut Handle<BindGroup>,
        commands: &mut Vec<Command>,
    ) -> Result<Handle<BindGroup>, String> {
        if next.generation != self.layout.generation {
            return Err("rebuild the offset plan for the current generation".into());
        }
        if let Some(&group) = self.groups.get(offsets) {
            return Ok(group);
        }
        if offsets.len() != self.slots.len() {
            return Err(format!("supply {} dynamic offsets", self.slots.len()));
        }
        let mut entries = self.entries.clone();
        for (&delta, &(index, limit)) in offsets.iter().zip(&self.slots) {
            let entry = &mut entries[index];
            if !delta.is_multiple_of(256) || delta > limit {
                return Err(format!(
                    "use a 256-byte aligned offset at most {limit} for binding {}",
                    entry.binding
                ));
            }
            let BindingResource::Buffer(_, base, _) = &mut entry.resource else {
                unreachable!()
            };
            *base += delta;
        }
        let group = *next;
        next.index = group
            .index
            .checked_add(1)
            .ok_or("bind group indices exhausted")?;
        commands.push(Command::CreateBindGroup(group, self.layout, entries));
        self.groups.insert(offsets.to_vec(), group);
        Ok(group)
    }

    /// Forget creations in a discarded suffix of the recording. Pass the
    /// monotonic group allocator's value saved before recording that suffix.
    /// Discard the corresponding commands too. Never roll back a committed
    /// creation, which must instead be destroyed by [Self::retire].
    pub fn discard_from(&mut self, first: Handle<BindGroup>) -> Result<(), String> {
        if first.generation != self.layout.generation {
            return Err("discard groups from the same device generation".into());
        }
        self.groups.retain(|_, group| group.index < first.index);
        Ok(())
    }

    /// Record once after the final pass that uses these groups.
    pub fn retire(self, commands: &mut Vec<Command>) {
        commands.extend(
            self.groups
                .into_values()
                .map(|h| Command::Destroy(Kind::BindGroup, Handle::new(h.index, h.generation))),
        );
    }
}
