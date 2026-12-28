use super::*;
use std::ops::Range;

pub(super) fn descriptor_type(kind: BindingKind, dynamic: bool) -> vk::DescriptorType {
    if !dynamic {
        return cv::binding(kind);
    }
    match kind {
        BindingKind::Uniform => vk::DescriptorType::UNIFORM_BUFFER_DYNAMIC,
        BindingKind::StorageRead | BindingKind::StorageReadWrite => {
            vk::DescriptorType::STORAGE_BUFFER_DYNAMIC
        }
        _ => unreachable!("validated dynamic buffer binding"),
    }
}

pub(super) struct BufferBinding {
    pub id: u32,
    pub range: Range<u64>,
    pub scope: Scope,
    pub write: bool,
    pub slot: Option<usize>,
}

impl Group {
    // Vulkan requires the full tuple even when the ordinary setter resets it.
    pub(crate) fn offsets<'a>(&'a self, command: &'a Command) -> &'a [u32] {
        match command {
            Command::SetBindGroupOffsets(_, _, offsets)
            | Command::SetComputeBindGroupOffsets(_, _, offsets) => offsets,
            Command::SetBindGroup(..) | Command::SetComputeBindGroup(..) => &self.zeros,
            _ => unreachable!("bind group setter"),
        }
    }

    pub(crate) fn buffer_ranges(
        &self,
        offsets: &[u32],
    ) -> impl Iterator<Item = (u32, Range<u64>, Scope, bool)> {
        self.buffers.iter().map(move |b| {
            let delta = b.slot.map_or(0, |i| u64::from(offsets[i]));
            (
                b.id,
                b.range.start + delta..b.range.end + delta,
                b.scope,
                b.write,
            )
        })
    }
}
