#[path = "../src/sparse.rs"]
mod sparse;

use ash::vk;
use exact_gpu_device::{AtlasTile, Size};
use sparse::{Pages, supported};

#[test]
fn sparse_depth_requires_bindable_queue_and_zero_reads() {
    let features = vk::PhysicalDeviceFeatures::default()
        .sparse_binding(true)
        .sparse_residency_image2_d(true);
    let strict = vk::PhysicalDeviceSparseProperties::default().residency_non_resident_strict(true);
    let queue = vk::QueueFlags::GRAPHICS | vk::QueueFlags::SPARSE_BINDING;
    assert!(supported(&features, &strict, queue));
    assert!(!supported(&features.sparse_binding(false), &strict, queue));
    assert!(!supported(
        &features.sparse_residency_image2_d(false),
        &strict,
        queue
    ));
    assert!(!supported(&features, &Default::default(), queue));
    assert!(!supported(&features, &strict, vk::QueueFlags::GRAPHICS));
}

#[test]
fn sparse_depth_reuses_only_evicted_slots_and_rejects_opaque_bindings() {
    let size = Size {
        width: 257,
        height: 128,
    };
    let props = vk::SparseImageFormatProperties::default()
        .aspect_mask(vk::ImageAspectFlags::DEPTH)
        .image_granularity(vk::Extent3D {
            width: 128,
            height: 128,
            depth: 1,
        });
    let depth = vk::SparseImageMemoryRequirements::default()
        .format_properties(props)
        .image_mip_tail_first_lod(1);
    let metadata = depth.format_properties(props.aspect_mask(vk::ImageAspectFlags::METADATA));
    let pages =
        |budget, req: &[vk::SparseImageMemoryRequirements]| Pages::new(size, budget, 65536, req);
    assert!(pages(2, &[]).is_none());
    assert!(pages(2, &[depth, metadata]).is_none());
    assert!(pages(2, &[metadata]).is_none());
    assert!(pages(2, &[depth.image_mip_tail_first_lod(0)]).is_none());
    assert!(pages(3, &[depth]).is_none());
    let [a, b, c] = [0, 1, 2].map(|x| AtlasTile { x, y: 0 });
    let initial = pages(2, &[depth]).unwrap();
    let first = initial.replace(initial.state.with_tiles(&[a, b]).unwrap());
    assert!(first.state.with_tiles(&[a, b, c]).is_err());
    let both = first.clear_except(&initial, 7).unwrap();
    assert_eq!(both.texture, 7);
    assert_eq!(both.regions.len(), 2);
    assert_eq!(
        both.bytes,
        128 * 128 * 4,
        "share one zero span across both tiles"
    );
    let next = first.replace(first.state.with_delta(&[a], &[c, c]).unwrap());
    let edge = next.clear_except(&first, 7).unwrap();
    assert_eq!(edge.regions, [next.state.region(c).unwrap()]);
    assert_eq!(edge.bytes, 128 * 4);
    let removed = first.binds_except(&next);
    let added = next.binds_except(&first);
    assert_eq!((removed.len(), added.len()), (1, 1));
    assert_eq!(removed[0].offset.x, 0);
    assert_eq!(added[0].offset.x, 256);
    assert_eq!(added[0].extent.width, 1);
    assert_eq!(
        added[0].subresource.aspect_mask,
        vk::ImageAspectFlags::DEPTH
    );
    assert_eq!(added[0].memory_offset, removed[0].memory_offset);
    let empty = next.replace(next.state.with_tiles(&[]).unwrap());
    let eviction = empty.clear_except(&next, 7).unwrap();
    assert!(eviction.regions.is_empty());
    assert_eq!(eviction.bytes, 0);
    let all = next.binds_except(&empty);
    assert_eq!(all[0].memory_offset, 65536);
    assert_eq!(all[1].memory_offset, 0);
    assert!(empty.binds_except(&next).is_empty());
}

#[test]
fn depth_tile_geometry_needs_one_nonempty_depth_aspect() {
    let tile = vk::Extent3D {
        width: 128,
        height: 64,
        depth: 1,
    };
    let depth = vk::SparseImageFormatProperties::default()
        .aspect_mask(vk::ImageAspectFlags::DEPTH)
        .image_granularity(tile);
    let metadata = depth.aspect_mask(vk::ImageAspectFlags::METADATA);
    assert_eq!(
        sparse::tile_size(&[depth]),
        Some(Size {
            width: 128,
            height: 64
        })
    );
    assert_eq!(sparse::tile_size(&[]), None);
    assert_eq!(sparse::tile_size(&[depth, metadata]), None);
    assert_eq!(sparse::tile_size(&[metadata]), None);
    assert_eq!(
        sparse::tile_size(&[depth.image_granularity(tile.width(0))]),
        None
    );
    assert_eq!(
        sparse::tile_size(&[depth.image_granularity(tile.depth(2))]),
        None
    );
}

#[cfg(any(target_os = "linux", target_os = "windows"))]
#[test]
#[ignore = "requires a Vulkan adapter"]
fn bind_swap_and_evict_depth_pages() {
    use exact_gpu_device::{AtlasEnqueue, AtlasUpdate, Capabilities, Device, Handle};
    use exact_gpu_vulkan::VulkanDevice;
    use std::time::{Duration, Instant};
    let mut device = if std::env::var_os("EXACT_VULKAN_VALIDATION").is_some() {
        VulkanDevice::with_validation(Capabilities::default())
    } else {
        VulkanDevice::new(Capabilities::default())
    }
    .unwrap();
    let Some(tile) = device.depth_atlas_tile_size() else {
        eprintln!("sparse depth unavailable");
        return;
    };
    let size = Size {
        width: tile.width * 4,
        height: tile.height * 4,
    };
    let handle = Handle::new(0, 1);
    if device
        .create_depth_atlas(handle, size, 2)
        .unwrap()
        .is_none()
    {
        eprintln!("dense atlas fallback");
        return;
    }
    let [a, b, retained] = [0, 1, 2].map(|x| AtlasTile { x, y: 0 });
    assert_eq!(
        device
            .enqueue_atlas_tiles(handle, AtlasUpdate::Replace(&[a, retained]))
            .unwrap(),
        AtlasEnqueue::Queued
    );
    assert!(device.has_pending_work());
    assert_eq!(
        device
            .enqueue_atlas_tiles(handle, AtlasUpdate::Replace(&[a, retained]))
            .unwrap(),
        AtlasEnqueue::Unchanged
    );
    // The unchanged synchronous update still retires the queued upload.
    device.set_atlas_tiles(handle, &[a, retained]).unwrap();
    assert!(!device.has_pending_work());
    for (from, to) in [(a, b), (b, a)].into_iter().cycle().take(8) {
        device
            .enqueue_atlas_tiles(
                handle,
                AtlasUpdate::Delta {
                    remove: &[from],
                    add: &[to],
                },
            )
            .unwrap();
    }
    device
        .enqueue_atlas_tiles(handle, AtlasUpdate::Replace(&[]))
        .unwrap();
    assert!(device.has_pending_work(), "eviction must retain its bind");
    let deadline = Instant::now() + Duration::from_secs(10);
    while device.has_pending_work() {
        assert!(device.poll().is_empty(), "atlas work is internal");
        assert!(Instant::now() < deadline);
        std::thread::yield_now();
    }
    device
        .update_atlas_tiles(handle, AtlasUpdate::Replace(&[b]))
        .unwrap();
    assert!(!device.has_pending_work());
    // Drop while the final eviction is still tracked.
    device
        .enqueue_atlas_tiles(handle, AtlasUpdate::Replace(&[]))
        .unwrap();
    let messages = device.close_with_validation_messages().unwrap();
    assert!(messages.is_empty(), "{}", messages.join("\n"));
    eprintln!("sparse depth swap completed");
}

/// Runs one frame and returns the depth it reads back.
#[cfg(any(target_os = "linux", target_os = "windows"))]
fn submit(
    device: &mut exact_gpu_vulkan::VulkanDevice,
    commands: Vec<exact_gpu_device::Command>,
) -> Vec<f32> {
    use exact_gpu_device::{Device, Frame, ReplyBody, SubmissionId};
    let frame = Frame {
        commands,
        bytes: vec![],
    };
    device.submit(SubmissionId(1), &frame);
    device.finish();
    let mut depth = vec![];
    for reply in device.poll() {
        match reply.body {
            ReplyBody::Readback { bytes, .. } => {
                depth = bytes
                    .as_chunks()
                    .0
                    .iter()
                    .map(|b| f32::from_ne_bytes(*b))
                    .collect();
            }
            ReplyBody::Committed | ReplyBody::PassTime { .. } => {}
            other => panic!("{other:?}"),
        }
    }
    depth
}

#[cfg(any(target_os = "linux", target_os = "windows"))]
#[test]
#[ignore = "requires a Vulkan adapter"]
fn surviving_tiles_keep_stored_depth_and_lose_discarded_depth() {
    use exact_gpu_device::*;
    use exact_gpu_vulkan::VulkanDevice;
    let mut device = if std::env::var_os("EXACT_VULKAN_VALIDATION").is_some() {
        VulkanDevice::with_validation(Capabilities::default())
    } else {
        VulkanDevice::new(Capabilities::default())
    }
    .unwrap();
    let Some(tile) = device.depth_atlas_tile_size() else {
        eprintln!("sparse depth unavailable");
        return;
    };
    let size = Size {
        width: tile.width * 4,
        height: tile.height * 2,
    };
    let (atlas, view) = (Handle::new(0, 1), Handle::new(0, 1));
    if device.create_depth_atlas(atlas, size, 3).unwrap().is_none() {
        eprintln!("dense atlas fallback");
        return;
    }
    let tiles = [0, 1, 2, 3].map(|x| AtlasTile { x, y: 0 });
    let pass = |load, store| {
        [
            Command::BeginRenderPass(PassDesc {
                colors: vec![],
                depth: Some(DepthAttachment { view, load, store }),
                reads: vec![],
                pass: 1,
            }),
            Command::EndRenderPass,
        ]
    };
    // The depth in the middle of each tile of the top row.
    let read = |device: &mut VulkanDevice| {
        let depth = submit(
            device,
            vec![Command::ReadTexture {
                texture: atlas,
                into: 1,
            }],
        );
        tiles.map(|t| {
            let x = t.x * tile.width + tile.width / 2;
            depth[(tile.height / 2 * size.width + x) as usize]
        })
    };
    assert_eq!(read(&mut device), [0.; 4], "nothing is mapped");
    device.set_atlas_tiles(atlas, &tiles[..2]).unwrap();
    let mut commands = vec![Command::CreateTextureView(view, atlas)];
    commands.extend(pass(DepthLoad::Clear(Scalar::new(0.5)), Store::Store));
    submit(&mut device, commands);
    device.set_atlas_tiles(atlas, &tiles[1..]).unwrap();
    assert_eq!(read(&mut device), [0., 0.5, 0., 0.]);

    // A discarded pass leaves the whole attachment undefined, so its tiles read as zero.
    submit(&mut device, pass(DepthLoad::Load, Store::Discard).into());
    device.set_atlas_tiles(atlas, &tiles[..2]).unwrap();
    assert_eq!(read(&mut device), [0.; 4]);
    submit(
        &mut device,
        pass(DepthLoad::Clear(Scalar::new(0.25)), Store::Store).into(),
    );
    device
        .update_atlas_tiles(
            atlas,
            AtlasUpdate::Delta {
                remove: &tiles[..1],
                add: &tiles[3..],
            },
        )
        .unwrap();
    let [_, kept, _, added] = read(&mut device);
    assert_eq!((kept, added), (0.25, 0.));
    assert_eq!(device.take_validation_messages(), [""; 0]);
}
