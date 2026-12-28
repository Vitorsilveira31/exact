#[path = "../src/storage.rs"]
mod storage;
use ash::vk;
use storage::StorageLimits;

#[test]
fn storage_limits_include_binding_and_whole_pipeline_constraints() {
    let mut limits = vk::PhysicalDeviceLimits {
        max_storage_buffer_range: 8192,
        min_storage_buffer_offset_alignment: 64,
        max_descriptor_set_storage_buffers: 5,
        max_per_stage_descriptor_storage_buffers: 8,
        max_descriptor_set_storage_images: 12,
        max_per_stage_descriptor_storage_images: 9,
        max_per_stage_resources: 7,
        ..Default::default()
    };
    let small = StorageLimits::new(&limits, 4099);
    assert_eq!(small.max_buffer_size, 4096);
    assert_eq!(small.max_storage_buffer_binding_size, 4096);
    assert_eq!(small.min_storage_buffer_offset_alignment, 256);
    assert_eq!(small.max_storage_buffers_per_stage, 5);
    assert_eq!(small.max_storage_buffers_per_layout, 5);
    assert_eq!(small.max_storage_images_per_stage, 7);
    assert_eq!(small.max_storage_images_per_layout, 12);
    assert_eq!(small.max_resources_per_stage, 7);
    limits.min_storage_buffer_offset_alignment = 512;
    limits.max_per_stage_descriptor_storage_buffers = 3;
    let large = StorageLimits::new(&limits, 16384);
    assert_eq!(large.max_storage_buffer_binding_size, 8192);
    assert_eq!(large.min_storage_buffer_offset_alignment, 512);
    assert_eq!(large.max_storage_buffers_per_stage, 3);
}
