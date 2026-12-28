use ash::vk;

/// Portable bind group offsets are aligned even on less restrictive drivers.
pub(crate) const BINDING_ALIGNMENT: u64 = 256;

/// Upper bounds for a frame on this device. A pipeline must satisfy both the
/// per-stage and whole-layout counts, including every element of each array.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct StorageLimits {
    /// Largest buffer in bytes, independent of how much can be bound at once.
    pub max_buffer_size: u64,
    /// Largest storage slice in bytes, before accounting for its offset.
    pub max_storage_buffer_binding_size: u64,
    /// Required byte alignment of a storage slice in a bind group.
    pub min_storage_buffer_offset_alignment: u64,
    pub max_storage_buffers_per_stage: u32,
    pub max_storage_buffers_per_layout: u32,
    pub max_storage_images_per_stage: u32,
    pub max_storage_images_per_layout: u32,
    /// Shared by storage and all other descriptor classes in the stage.
    pub max_resources_per_stage: u32,
}

impl StorageLimits {
    pub(crate) fn new(limits: &vk::PhysicalDeviceLimits, max_buffer_size: u64) -> Self {
        // Preflight rounds every buffer allocation up to a whole word.
        let max_buffer_size = max_buffer_size & !3;
        let stage = limits.max_per_stage_resources;
        let buffers = limits.max_descriptor_set_storage_buffers;
        let images = limits.max_descriptor_set_storage_images;
        Self {
            max_buffer_size,
            max_storage_buffer_binding_size: u64::from(limits.max_storage_buffer_range)
                .min(max_buffer_size),
            min_storage_buffer_offset_alignment: limits
                .min_storage_buffer_offset_alignment
                .max(BINDING_ALIGNMENT),
            max_storage_buffers_per_stage: limits
                .max_per_stage_descriptor_storage_buffers
                .min(stage)
                .min(buffers),
            max_storage_buffers_per_layout: buffers,
            max_storage_images_per_stage: limits
                .max_per_stage_descriptor_storage_images
                .min(stage)
                .min(images),
            max_storage_images_per_layout: images,
            max_resources_per_stage: stage,
        }
    }
}
