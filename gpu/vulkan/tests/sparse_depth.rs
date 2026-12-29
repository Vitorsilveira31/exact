#[path = "../src/sparse.rs"]
mod sparse;

use ash::vk;
use exact_gpu_device::{AtlasTile, AtlasUpdate, Format, Size};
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
    let pages = |budget, req: &[vk::SparseImageMemoryRequirements]| {
        Pages::new(size, budget, 65536, Format::Depth32Float, 0, req)
    };
    assert!(pages(2, &[]).is_none());
    assert!(pages(2, &[depth, metadata]).is_none());
    assert!(pages(2, &[metadata]).is_none());
    assert!(pages(2, &[depth.image_mip_tail_first_lod(0)]).is_none());
    assert!(pages(3, &[depth]).is_none());
    let [a, b, c] = [0, 1, 2].map(|x| AtlasTile { x, y: 0 });
    let mut pages = pages(2, &[depth]).unwrap();
    let mut d16 = Pages::new(size, 2, 65536, Format::Depth16Unorm, 0, &[depth]).unwrap();
    let edge16 = d16.plan(AtlasUpdate::Replace(&[c]), 3).unwrap().unwrap();
    assert_eq!(edge16.clear.bytes, 128 * 2);
    let first = pages
        .plan(AtlasUpdate::Replace(&[a, b]), 7)
        .unwrap()
        .unwrap();
    let both = &first.clear;
    assert_eq!(both.texture, 7);
    assert_eq!(both.regions.len(), 2);
    assert_eq!(
        both.bytes,
        128 * 128 * 4,
        "share one zero span across both tiles"
    );
    let slot_a = first.add[0].memory_offset;
    first.commit();
    assert!(pages.plan(AtlasUpdate::Replace(&[a, b, c]), 7).is_err());
    let region = pages.state.region(c).unwrap();
    let next = pages
        .plan(
            AtlasUpdate::Delta {
                remove: &[a],
                add: &[c, c],
            },
            7,
        )
        .unwrap()
        .unwrap();
    assert_eq!(next.clear.regions, [region]);
    assert_eq!(next.clear.bytes, 128 * 4);
    let removed = &next.remove;
    let added = &next.add;
    assert_eq!((removed.len(), added.len()), (1, 1));
    assert_eq!(removed[0].offset.x, 0);
    assert_eq!(added[0].offset.x, 256);
    assert_eq!(added[0].extent.width, 1);
    assert_eq!(
        added[0].subresource.aspect_mask,
        vk::ImageAspectFlags::DEPTH
    );
    assert_eq!(added[0].memory_offset, slot_a);
    next.commit();
    // Beside a resident tile, a refill must take the evicted slot, not the resident's.
    pages
        .plan(
            AtlasUpdate::Delta {
                remove: &[c],
                add: &[],
            },
            7,
        )
        .unwrap()
        .unwrap()
        .commit();
    let refill = pages
        .plan(
            AtlasUpdate::Delta {
                remove: &[],
                add: &[c],
            },
            7,
        )
        .unwrap()
        .unwrap();
    assert_eq!(refill.add[0].memory_offset, slot_a);
    refill.commit();
    let empty = pages.plan(AtlasUpdate::Replace(&[]), 7).unwrap().unwrap();
    assert!(empty.clear.regions.is_empty());
    assert_eq!(empty.clear.bytes, 0);
    assert_eq!(empty.remove.len(), 2);
    assert!(empty.add.is_empty());
    empty.commit();
    let refill = pages
        .plan(AtlasUpdate::Replace(&[a, b]), 7)
        .unwrap()
        .unwrap();
    assert_eq!(refill.add[0].memory_offset, 0);
    assert_eq!(refill.add[1].memory_offset, 65536);
    drop(refill);
    assert!(pages.state.resident().is_empty());
}

#[test]
fn atlas_tile_geometry_needs_one_matching_aspect() {
    let depth_size = |formats: &[vk::SparseImageFormatProperties]| {
        sparse::tile_size(formats, vk::ImageAspectFlags::DEPTH)
    };
    let tile = vk::Extent3D {
        width: 128,
        height: 64,
        depth: 1,
    };
    let depth = vk::SparseImageFormatProperties::default()
        .aspect_mask(vk::ImageAspectFlags::DEPTH)
        .image_granularity(tile);
    let color = depth.aspect_mask(vk::ImageAspectFlags::COLOR);
    assert_eq!(depth_size(&[color]), None);
    assert_eq!(
        sparse::tile_size(&[color], vk::ImageAspectFlags::COLOR),
        depth_size(&[depth])
    );
    let metadata = depth.aspect_mask(vk::ImageAspectFlags::METADATA);
    assert_eq!(
        depth_size(&[depth]),
        Some(Size {
            width: 128,
            height: 64
        })
    );
    assert_eq!(depth_size(&[]), None);
    assert_eq!(depth_size(&[depth, metadata]), None);
    assert_eq!(depth_size(&[metadata]), None);
    assert_eq!(depth_size(&[depth.image_granularity(tile.width(0))]), None);
    assert_eq!(depth_size(&[depth.image_granularity(tile.depth(2))]), None);
}

#[cfg(any(target_os = "linux", target_os = "windows"))]
#[test]
#[ignore = "requires a Vulkan adapter"]
fn bind_swap_and_evict_depth_pages() {
    use exact_gpu_device::*;
    use exact_gpu_vulkan::VulkanDevice;
    use std::time::{Duration, Instant};

    for format in [Format::Depth16Unorm, Format::Depth32Float] {
        let mut device = if std::env::var_os("EXACT_VULKAN_VALIDATION").is_some() {
            VulkanDevice::with_validation(Capabilities::default())
        } else {
            VulkanDevice::new(Capabilities::default())
        }
        .unwrap();
        let mut desc = AtlasDesc::depth(Size {
            width: 17,
            height: 11,
        });
        desc.texture.format = format;
        let query = device.atlas_tile_size(format, desc.texture.usage);
        if let Ok(tile) = query {
            desc.texture.size = Size {
                width: tile.width * 4,
                height: tile.height * 4,
            };
        }
        let size = desc.texture.size;
        let handle = Handle::new(0, 1);
        let backing = device.create_texture_atlas(handle, desc, 2).unwrap();
        eprintln!("{format:?} sparse tile query {query:?}, backing {backing:?}");
        let [a, b, retained] = [0, 1, 2].map(|x| AtlasTile { x, y: 0 });
        match backing {
            AtlasBacking::Sparse(tile) => {
                assert_eq!(query, Ok(tile));
                let update = AtlasUpdate::Replace(&[a, retained]);
                assert_eq!(
                    device.enqueue_atlas_tiles(handle, update).unwrap(),
                    AtlasEnqueue::Queued
                );
                assert!(device.has_pending_work());
                assert_eq!(
                    device.enqueue_atlas_tiles(handle, update).unwrap(),
                    AtlasEnqueue::Unchanged
                );
                // The unchanged synchronous update still retires the queued upload.
                device.set_atlas_tiles(handle, &[a, retained]).unwrap();
                assert!(!device.has_pending_work());
            }
            AtlasBacking::Dense(reason) => {
                assert!(
                    matches!(
                        reason,
                        AtlasFallback::UnsupportedDevice
                            | AtlasFallback::UnsupportedFormat
                            | AtlasFallback::UnsupportedLayout
                    ),
                    "{format:?}: {reason:?}"
                );
                if let Err(expected) = query {
                    assert_eq!(reason, expected);
                }
            }
        }
        let view = Handle::new(0, 1);
        let clear = vec![
            Command::CreateTextureView(view, handle),
            Command::BeginRenderPass(PassDesc {
                colors: vec![],
                depth: Some(DepthAttachment {
                    view,
                    load: DepthLoad::Clear(Scalar::new(1.0)),
                    store: Store::Store,
                }),
                reads: vec![],
                pass: 0,
            }),
            Command::EndRenderPass,
        ];
        let dirty = match format {
            Format::Depth16Unorm => u16::MAX.to_le_bytes().to_vec(),
            _ => 1.0f32.to_le_bytes().to_vec(),
        };
        let check = |bytes: Vec<u8>, written: &[AtlasTile]| {
            let zero = vec![0; dirty.len()];
            assert_eq!(
                bytes.len(),
                (size.width * size.height) as usize * dirty.len()
            );
            for (i, pixel) in bytes.chunks_exact(dirty.len()).enumerate() {
                let resident = backing.tile_size().is_none_or(|tile| {
                    written.contains(&AtlasTile {
                        x: i as u32 % size.width / tile.width,
                        y: i as u32 / size.width / tile.height,
                    })
                });
                assert_eq!(
                    pixel,
                    if resident { &dirty } else { &zero },
                    "{format:?} pixel {i}"
                );
            }
        };
        check(read_after(&mut device, handle, 1, clear), &[a, retained]);
        if backing.tile_size().is_some() {
            for (i, (from, to)) in [(a, b), (b, a)].into_iter().cycle().take(8).enumerate() {
                device
                    .enqueue_atlas_tiles(
                        handle,
                        AtlasUpdate::Delta {
                            remove: &[from],
                            add: &[to],
                        },
                    )
                    .unwrap();
                if i < 2 {
                    check(
                        read_after(&mut device, handle, 2 + i as u64, vec![]),
                        &[retained],
                    );
                }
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
        }
        let messages = device.close_with_validation_messages().unwrap();
        assert!(messages.is_empty(), "{}", messages.join("\n"));
    }
}

#[test]
fn color_tiles_retain_their_aspect_and_initial_word_after_eviction() {
    let size = Size {
        width: 256,
        height: 128,
    };
    let props = vk::SparseImageFormatProperties::default()
        .aspect_mask(vk::ImageAspectFlags::COLOR)
        .image_granularity(vk::Extent3D {
            width: 128,
            height: 128,
            depth: 1,
        });
    let req = vk::SparseImageMemoryRequirements::default()
        .format_properties(props)
        .image_mip_tail_first_lod(1);
    let word = 1_f32.to_bits();
    let mut pages = Pages::new(size, 1, 65536, Format::R32Uint, word, &[req]).unwrap();
    let [a, b] = [0, 1].map(|x| AtlasTile { x, y: 0 });
    let region = pages.state.region(b).unwrap();
    let first = pages.plan(AtlasUpdate::Replace(&[a]), 9).unwrap().unwrap();
    let slot = first.add[0].memory_offset;
    first.commit();
    let second = pages.plan(AtlasUpdate::Replace(&[b]), 9).unwrap().unwrap();
    assert_eq!(second.clear.word, word);
    assert_eq!(second.clear.regions, [region]);
    assert_eq!(
        second.add[0].subresource.aspect_mask,
        vk::ImageAspectFlags::COLOR
    );
    assert_eq!(second.add[0].memory_offset, slot);
}

#[test]
fn dense_initialization_covers_the_last_row_without_uploading_the_whole_atlas() {
    let size = Size {
        width: 4096,
        height: 65,
    };
    let clear = sparse::ImageClear::dense(7, size, 0x1234_5678);
    assert_eq!(clear.word, 0x1234_5678);
    assert_eq!(clear.bytes, 1 << 20);
    assert_eq!(clear.regions.len(), 2);
    assert_eq!(clear.regions[0].height, 64);
    assert_eq!((clear.regions[1].y, clear.regions[1].height), (64, 1));
}

#[cfg(any(target_os = "linux", target_os = "windows"))]
fn read(
    d: &mut exact_gpu_vulkan::VulkanDevice,
    h: exact_gpu_device::Handle<exact_gpu_device::Texture>,
    id: u64,
) -> Vec<u8> {
    read_after(d, h, id, vec![])
}

#[cfg(any(target_os = "linux", target_os = "windows"))]
#[test]
#[ignore = "requires a Vulkan adapter with sparse depth"]
fn recycled_depth_pages_start_at_zero_beside_retained_depth() {
    use exact_gpu_device::*;
    use exact_gpu_vulkan::VulkanDevice;
    let mut d = if std::env::var_os("EXACT_VULKAN_VALIDATION").is_some() {
        VulkanDevice::with_validation(Capabilities::default())
    } else {
        VulkanDevice::new(Capabilities::default())
    }
    .unwrap();
    let one = |format| match format {
        Format::Depth16Unorm => u16::MAX.to_le_bytes().to_vec(),
        _ => 1_f32.to_le_bytes().to_vec(),
    };
    for (i, format) in (0..).zip([Format::Depth32Float, Format::Depth16Unorm]) {
        let mut atlas = AtlasDesc::depth(Size {
            width: 1,
            height: 1,
        });
        atlas.texture.format = format;
        let Ok(tile) = d.atlas_tile_size(format, atlas.texture.usage) else {
            eprintln!("sparse {format:?} unavailable");
            continue;
        };
        atlas.texture.size = Size {
            width: tile.width * 3,
            ..tile
        };
        let handle = Handle::new(i, 1);
        let backing = d.create_texture_atlas(handle, atlas, 2).unwrap();
        if backing != AtlasBacking::Sparse(tile) {
            eprintln!("sparse {format:?} fallback: {backing:?}");
            continue;
        }
        let [evicted, retained, recycled] = [0, 1, 2].map(|x| AtlasTile { x, y: 0 });
        d.set_atlas_tiles(handle, &[evicted, retained]).unwrap();
        let view = Handle::new(i, 1);
        let fill = Frame {
            commands: vec![
                Command::CreateTextureView(view, handle),
                Command::BeginRenderPass(PassDesc {
                    colors: vec![],
                    depth: Some(DepthAttachment {
                        view,
                        load: DepthLoad::Clear(Scalar::new(1.0)),
                        store: Store::Store,
                    }),
                    reads: vec![],
                    pass: 0,
                }),
                Command::EndRenderPass,
            ],
            bytes: vec![],
        };
        let id = 10 * u64::from(i);
        d.submit(SubmissionId(id + 1), &fill);
        assert!(d.poll().iter().any(|r| r.body == ReplyBody::Committed));
        let texel = format.bytes_per_pixel() as usize;
        let row = tile.width as usize * texel;
        // One row of the atlas as its three tiles: whether each texel of a tile holds `want`.
        let holds = |bytes: &[u8], x: usize, want: &[u8]| {
            bytes[x * row..(x + 1) * row]
                .chunks_exact(texel)
                .all(|t| t == want)
        };
        let (one, zero) = (one(format), vec![0; texel]);
        let bytes = read(&mut d, handle, id + 2);
        assert!(holds(&bytes, 0, &one) && holds(&bytes, 1, &one));
        // The budget is two pages, so the new tile takes the page the evicted one filled.
        d.set_atlas_tiles(handle, &[retained, recycled]).unwrap();
        let bytes = read(&mut d, handle, id + 3);
        assert!(holds(&bytes, 0, &zero), "evicted tile reads as zero");
        assert!(holds(&bytes, 1, &one), "retained tile keeps its depth");
        assert!(holds(&bytes, 2, &zero), "recycled page starts at zero");
        eprintln!("sparse {format:?} drawn, recycled and read");
    }
    let messages = d.close_with_validation_messages().unwrap();
    assert!(messages.is_empty(), "{}", messages.join("\n"));
}

#[cfg(any(target_os = "linux", target_os = "windows"))]
#[test]
#[ignore = "requires a Vulkan adapter"]
fn color_pages_initialize_preserve_and_revalidate_copies() {
    use exact_gpu_device::*;
    use exact_gpu_vulkan::VulkanDevice;
    let strict = std::env::var("EXACT_VULKAN_REQUIRE_SPARSE").as_deref() == Ok("1");
    let mut d = if std::env::var_os("EXACT_VULKAN_VALIDATION").is_some() {
        VulkanDevice::with_validation(Capabilities::default())
    } else {
        VulkanDevice::new(Capabilities::default())
    }
    .unwrap();
    for (index, (format, init)) in [
        (Format::Rgba8Unorm, 0x98765432),
        (Format::R32Float, 1.0f32.to_bits()),
        (Format::R32Uint, 0x87654321),
    ]
    .into_iter()
    .enumerate()
    {
        let mut atlas = AtlasDesc::color(Size {
            width: 17,
            height: 11,
        });
        atlas.texture.format = format;
        atlas.init = AtlasInit::Word(init);
        let [dense, sparse] = [0, 1].map(|i| Handle::new(2 * index as u32 + i, 1));
        let id = 10 * index as u64 + 1;
        assert!(
            d.create_texture_atlas_with_policy(
                dense,
                atlas.clone(),
                0,
                SparsePolicy::RequireSparse
            )
            .is_err()
        );
        assert_eq!(
            d.create_texture_atlas(dense, atlas.clone(), 0).unwrap(),
            AtlasBacking::Dense(AtlasFallback::Disabled)
        );
        assert_eq!(read(&mut d, dense, id), init.to_le_bytes().repeat(17 * 11));
        let tile = match d.atlas_tile_size(format, atlas.texture.usage) {
            Ok(tile) => tile,
            Err(reason) => {
                assert!(
                    !strict,
                    "required sparse {format:?} unavailable: {reason:?}"
                );
                eprintln!("sparse {format:?} unavailable: {reason:?}");
                continue;
            }
        };
        atlas.texture.size = Size {
            width: tile.width * 3 + 1,
            height: tile.height * 2,
        };
        let policy = if strict {
            SparsePolicy::RequireSparse
        } else {
            SparsePolicy::AllowDense
        };
        let backing = d
            .create_texture_atlas_with_policy(sparse, atlas, 2, policy)
            .unwrap_or_else(|e| panic!("{format:?}: {e}"));
        if let AtlasBacking::Dense(reason) = backing {
            assert!(!strict, "required sparse {format:?} fell back: {reason:?}");
            eprintln!("sparse {format:?} fallback: {reason:?}");
            continue;
        }
        assert_eq!(backing, AtlasBacking::Sparse(tile));
        let [a, b, c] = [0, 1, 3].map(|x| AtlasTile { x, y: 0 });
        d.set_atlas_tiles(sparse, &[a, b]).unwrap();
        let pixel = Rect {
            x: 0,
            y: 0,
            width: 1,
            height: 1,
        };
        let upload = Frame {
            commands: vec![Command::WriteTexture(
                sparse,
                pixel.clone(),
                ByteRange {
                    offset: 0,
                    length: 4,
                },
                4,
                0,
            )],
            bytes: 0.5f32.to_le_bytes().to_vec(),
        };
        let copy = Frame {
            commands: vec![Command::CopyTexture {
                source: sparse,
                region: pixel,
                target: dense,
                x: 0,
                y: 0,
            }],
            bytes: vec![],
        };
        let mut prepared = d.prepare_detached(&upload).unwrap();
        prepared.replay(&mut d, SubmissionId(id + 1));
        assert_eq!(d.poll()[0].body, ReplyBody::Committed);
        d.submit(SubmissionId(id + 2), &copy);
        assert_eq!(d.poll()[0].body, ReplyBody::Committed);
        assert_eq!(&read(&mut d, dense, id + 3)[..4], 0.5f32.to_le_bytes());
        let back = Frame {
            commands: vec![Command::CopyTexture {
                source: dense,
                region: Rect {
                    x: 0,
                    y: 0,
                    width: 1,
                    height: 1,
                },
                target: sparse,
                x: tile.width,
                y: 0,
            }],
            bytes: vec![],
        };
        let mut restore = d.prepare_detached(&back).unwrap();
        restore.replay(&mut d, SubmissionId(id + 4));
        assert_eq!(d.poll()[0].body, ReplyBody::Committed);
        d.enqueue_atlas_tiles(sparse, AtlasUpdate::Replace(&[b, c]))
            .unwrap();
        prepared.replay(&mut d, SubmissionId(id + 5));
        assert!(
            matches!(&d.poll()[0].body,ReplyBody::Refused(r) if r.reason.contains("atlas tiles"))
        );
        let bytes = read(&mut d, sparse, id + 6);
        let at = |x: u32| &bytes[x as usize * 4..x as usize * 4 + 4];
        assert_eq!(at(0), [0; 4], "evicted tile reads as zero");
        assert_eq!(
            at(tile.width),
            0.5f32.to_le_bytes(),
            "retained tile keeps copy"
        );
        assert_eq!(at(tile.width + 1), init.to_le_bytes());
        assert_eq!(
            at(3 * tile.width),
            init.to_le_bytes(),
            "new edge tile initialized"
        );
        d.set_atlas_tiles(sparse, &[a]).unwrap();
        restore.replay(&mut d, SubmissionId(id + 7));
        assert!(
            matches!(&d.poll()[0].body,ReplyBody::Refused(r) if r.reason.contains("atlas tiles"))
        );
        assert_eq!(&read(&mut d, sparse, id + 8)[..4], init.to_le_bytes());
        eprintln!("sparse {format:?} mapped, copied and remapped");
    }
    let messages = d.close_with_validation_messages().unwrap();
    assert!(messages.is_empty(), "{}", messages.join("\n"));
}

#[cfg(any(target_os = "linux", target_os = "windows"))]
fn read_after(
    d: &mut exact_gpu_vulkan::VulkanDevice,
    h: exact_gpu_device::Handle<exact_gpu_device::Texture>,
    id: u64,
    mut commands: Vec<exact_gpu_device::Command>,
) -> Vec<u8> {
    use exact_gpu_device::*;
    use std::time::{Duration, Instant};
    commands.push(Command::ReadTexture {
        texture: h,
        into: 1,
    });
    d.submit(
        SubmissionId(id),
        &Frame {
            commands,
            bytes: vec![],
        },
    );
    let deadline = Instant::now() + Duration::from_secs(10);
    let mut committed = false;
    let mut pixels = None;
    loop {
        for r in d.poll() {
            assert_eq!(r.submission, SubmissionId(id));
            match r.body {
                ReplyBody::Committed => committed = true,
                ReplyBody::PassTime { .. } => {}
                ReplyBody::Readback { bytes, .. } => pixels = Some(bytes),
                other => panic!("unexpected reply {other:?}"),
            }
        }
        if committed && let Some(bytes) = pixels {
            return bytes;
        }
        assert!(Instant::now() < deadline, "atlas readback timed out");
        std::thread::yield_now();
    }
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
