//! Failures injected at the FFI boundary. No object is released while the queue may still use
//! it: the counts of Vulkan objects, memory blocks and command buffers released stay put from
//! the failure until completion or lost-device teardown, and validation stays clean.
use crate::{corpus::replay, ffi::Point, tests::clear, *};

const LOST: vk::Result = vk::Result::ERROR_DEVICE_LOST;

fn open() -> VulkanDevice {
    let validation = std::env::var_os("EXACT_VULKAN_VALIDATION").is_some();
    let mut d = VulkanDevice::open(Capabilities::default(), validation, true).unwrap();
    replay(&mut d, SubmissionId(1), &clear([1., 0., 0., 1.]));
    d
}

fn frame(commands: Vec<Command>, bytes: Vec<u8>) -> Frame {
    Frame { commands, bytes }
}

fn read(into: u64) -> Frame {
    frame(
        vec![Command::ReadTexture {
            texture: Handle::new(0, 1),
            into,
        }],
        vec![],
    )
}

/// A frame that stages a new buffer, uploads to it and reads the texture back.
fn staged(index: u32) -> Frame {
    frame(
        vec![
            Command::CreateBuffer(
                Handle::new(index, 1),
                BufferDesc {
                    size: 64,
                    usage: BufferUsage::COPY_DST,
                },
            ),
            Command::WriteBuffer {
                buffer: Handle::new(index, 1),
                offset: 0,
                bytes: ByteRange {
                    offset: 0,
                    length: 16,
                },
            },
            Command::ReadTexture {
                texture: Handle::new(0, 1),
                into: 9,
            },
        ],
        vec![7; 16],
    )
}

fn counts(d: &VulkanDevice) -> (u64, u64) {
    let trace = d.cx.trace.borrow();
    (trace.created, trace.destroyed)
}

/// Asserts that whatever was released since `before` was made since then, by the refused
/// frame, so nothing older that the queue may use was released.
fn released_only_new(d: &VulkanDevice, before: (u64, u64)) {
    let (created, destroyed) = counts(d);
    assert!(
        destroyed - before.1 <= created - before.0,
        "released {} objects, made {}",
        destroyed - before.1,
        created - before.0
    );
}

/// A lost device stays lost: every later completion query and wait reports it.
fn lost(at: Point) -> Vec<(Point, vk::Result, u32)> {
    vec![
        (at, LOST, 1),
        (Point::Completed, LOST, u32::MAX),
        (Point::Wait, LOST, u32::MAX),
    ]
}

fn bodies(d: &mut VulkanDevice) -> Vec<(u64, ReplyBody)> {
    d.poll()
        .into_iter()
        .map(|r| (r.submission.0, r.body))
        .collect()
}

/// Drops the device and returns the release count after it and the retained diagnostics.
fn teardown(d: VulkanDevice) -> (u64, Vec<String>) {
    let cx = d.cx.clone();
    let log = cx.diagnostic_log();
    drop(d);
    let released = cx.trace.borrow().destroyed;
    let messages = log.lock().unwrap().clone();
    (released, messages)
}

fn lost_then_refused(replies: &[(u64, ReplyBody)], faulted: Option<u64>, refused: u64) {
    let fault = replies
        .iter()
        .filter(|(_, b)| matches!(b, ReplyBody::Fault { .. }))
        .map(|(s, _)| *s)
        .collect::<Vec<_>>();
    assert_eq!(
        fault,
        faulted.into_iter().collect::<Vec<_>>(),
        "{replies:?}"
    );
    assert!(
        replies
            .iter()
            .any(|(s, b)| *s == 0 && matches!(b, ReplyBody::DeviceLost { generation: 1 })),
        "{replies:?}"
    );
    assert!(
        replies
            .iter()
            .any(|(s, b)| *s == refused && matches!(b, ReplyBody::Refused(_))),
        "{replies:?}"
    );
    assert!(
        !replies
            .iter()
            .any(|(s, b)| *s == refused && matches!(b, ReplyBody::Fault { .. })),
        "the new submission is refused, not faulted: {replies:?}"
    );
}

#[test]
fn a_submit_that_reports_loss_keeps_its_work_until_teardown() {
    let mut d = open();
    d.cx.trace.borrow_mut().faults = lost(Point::Submit);
    let before = counts(&d);
    d.submit(SubmissionId(2), &staged(1));
    let replies = bodies(&mut d);
    assert_eq!(
        counts(&d).1,
        before.1,
        "nothing is released at a lost submit"
    );
    lost_then_refused(&replies, None, 2);
    assert_eq!((d.flight.len(), d.retired.len()), (1, 1));
    d.cx.trace.borrow_mut().faults.clear();
    let (released, messages) = teardown(d);
    assert!(released > before.1, "teardown releases the work");
    assert!(messages.is_empty(), "{}", messages.join("\n"));
}

#[test]
fn a_submit_that_fails_otherwise_releases_its_unsubmitted_work() {
    let mut d = open();
    d.cx.trace.borrow_mut().faults = vec![(Point::Begin, vk::Result::ERROR_OUT_OF_HOST_MEMORY, 1)];
    let before = counts(&d);
    d.submit(SubmissionId(2), &staged(1));
    let replies = bodies(&mut d);
    assert!(counts(&d).1 > before.1, "the staged buffer is released");
    assert!(
        matches!(&replies[..], [(2, ReplyBody::Refused(_))]),
        "{replies:?}"
    );
    replay(&mut d, SubmissionId(3), &staged(1));
    let (_, messages) = teardown(d);
    assert!(messages.is_empty(), "{}", messages.join("\n"));
}

#[test]
#[ignore = "requires a Vulkan adapter with sparse images"]
fn sparse_bind_survives_failed_upload_submission() {
    for timeline in [true, false] {
        let validation = std::env::var_os("EXACT_VULKAN_VALIDATION").is_some();
        let mut d = VulkanDevice::open(Capabilities::default(), validation, timeline).unwrap();
        let probe = Size {
            width: 1,
            height: 1,
        };
        let atlas = [AtlasDesc::depth(probe), AtlasDesc::color(probe)]
            .into_iter()
            .enumerate()
            .find_map(|(i, mut desc)| {
                let tile = d
                    .atlas_tile_size(desc.texture.format, desc.texture.usage)
                    .ok()?;
                desc.texture.size = Size {
                    width: tile.width * 4,
                    height: tile.height * 4,
                };
                let handle = Handle::new(i as u32, 1);
                let format = desc.texture.format;
                d.create_texture_atlas(handle, desc, 1)
                    .unwrap()
                    .tile_size()?;
                Some((handle, format))
            });
        let Some((handle, format)) = atlas else {
            let messages = d.close_with_validation_messages().unwrap();
            assert!(messages.is_empty(), "{}", messages.join("\n"));
            assert!(
                std::env::var("EXACT_VULKAN_REQUIRE_SPARSE").as_deref() != Ok("1"),
                "required sparse image unavailable for upload failure test"
            );
            eprintln!("no sparse color or depth atlas");
            continue;
        };
        eprintln!(
            "testing sparse {format:?} upload failure on {:?}",
            d.profile().completion
        );
        let a = AtlasTile { x: 0, y: 0 };
        let b = AtlasTile { x: 1, y: 0 };
        d.enqueue_atlas_tiles(handle, AtlasUpdate::Replace(&[a]))
            .unwrap();
        d.set_atlas_tiles(handle, &[a]).unwrap();
        assert!(d.flight.is_empty());
        d.cx.trace.borrow_mut().faults =
            vec![(Point::Submit, vk::Result::ERROR_OUT_OF_HOST_MEMORY, 1)];
        assert!(
            d.enqueue_atlas_tiles(handle, AtlasUpdate::Replace(&[b]))
                .is_err()
        );
        assert!(d.loss.is_some() && d.flight.is_empty());
        // The bind owns its memory and the unconsumed binary signal.
        assert!(d.cx.sparse_bind_pending.get());
        let messages = d.close_with_validation_messages().unwrap();
        assert!(messages.is_empty(), "{}", messages.join("\n"));
    }
}

/// Run again with `EXACT_VULKAN_PROFILE=vulkan11`: without maintenance4 an
/// image's size is known only after its creation.
#[test]
#[ignore = "requires a Vulkan adapter with sparse images"]
fn sparse_atlases_share_the_address_space_until_they_complete() {
    let strict = std::env::var("EXACT_VULKAN_REQUIRE_SPARSE").as_deref() == Ok("1");
    let mut d = open();
    let mut atlas = AtlasDesc::color(Size {
        width: 1,
        height: 1,
    });
    let Ok(tile) = d.atlas_tile_size(atlas.texture.format, atlas.texture.usage) else {
        assert!(!strict, "required sparse color image unavailable");
        eprintln!("sparse color images unavailable");
        return;
    };
    let mut fill = |d: &mut VulkanDevice, index, tiles| {
        atlas.texture.size = Size {
            width: tile.width * tiles,
            height: tile.height * tiles,
        };
        let atlas = atlas.clone();
        d.create_texture_atlas_with_policy(
            Handle::new(index, 1),
            atlas,
            1,
            SparsePolicy::RequireSparse,
        )
    };
    for index in 1..4 {
        fill(&mut d, index, 4).unwrap();
    }
    // 16384 texels a side take 1 GiB of addresses. A device with a small
    // address space runs out of it here.
    let tiles = 16384 / tile.width.max(tile.height);
    let full = (4..8)
        .find(|&index| fill(&mut d, index, tiles).is_err())
        .unwrap_or(8);
    assert!(full > 4, "no large atlas fits");
    eprintln!("{} large atlases fit", full - 4);
    let destroy = (4..full).map(|i| Command::Destroy(Kind::Texture, Handle::new(i, 1)));
    d.submit(SubmissionId(2), &frame(destroy.collect(), vec![]));
    d.cx.wait(d.serial).unwrap();
    // The destroyed atlases have completed, but nothing has polled the queue.
    for index in 4..full {
        fill(&mut d, index + 8, tiles).unwrap();
    }
    let messages = d.close_with_validation_messages().unwrap();
    assert!(messages.is_empty(), "{}", messages.join("\n"));
}

#[test]
#[ignore = "requires a Vulkan adapter with sparse buffers"]
fn sparse_buffer_calls_release_what_has_completed() {
    let mut d = open();
    let desc = BufferDesc {
        size: 1 << 20,
        usage: BufferUsage::STORAGE | BufferUsage::COPY_DST,
    };
    if d.sparse_buffer_page_size(&desc).unwrap().is_none() {
        assert!(
            std::env::var("EXACT_VULKAN_REQUIRE_SPARSE").as_deref() != Ok("1"),
            "required sparse storage buffers unavailable"
        );
        eprintln!("sparse storage buffers unavailable");
        return;
    }
    let create = |d: &mut VulkanDevice, index| {
        d.create_sparse_buffer(Handle::new(index, 1), desc.clone(), 1)
            .unwrap()
            .expect("sparse storage")
    };
    for (id, probe) in [(2, true), (3, false)] {
        create(&mut d, id);
        let destroy = Command::Destroy(Kind::Buffer, Handle::new(id, 1));
        d.submit(SubmissionId(id.into()), &frame(vec![destroy], vec![]));
        d.cx.wait(d.serial).unwrap();
        assert!(!d.retired.is_empty());
        if probe {
            d.sparse_buffer_page_size(&desc).unwrap();
        } else {
            create(&mut d, id + 8);
        }
        assert!(d.retired.is_empty(), "probe = {probe}");
    }
}

#[test]
#[ignore = "requires a Vulkan adapter with sparse buffers"]
fn sparse_buffer_bind_survives_failed_fill_submission() {
    for (timeline, evict) in [(true, false), (false, false), (true, true), (false, true)] {
        let validation = std::env::var_os("EXACT_VULKAN_VALIDATION").is_some();
        let mut d = VulkanDevice::open(Capabilities::default(), validation, timeline).unwrap();
        if !timeline {
            assert_eq!(d.profile().completion, Path::Legacy);
        }
        let mut desc = BufferDesc {
            size: 1 << 20,
            usage: BufferUsage::STORAGE | BufferUsage::COPY_DST,
        };
        let Some(stride) = d.sparse_buffer_page_size(&desc).unwrap() else {
            assert!(
                std::env::var("EXACT_VULKAN_REQUIRE_SPARSE").as_deref() != Ok("1"),
                "required sparse storage buffers unavailable"
            );
            let messages = d.close_with_validation_messages().unwrap();
            assert!(messages.is_empty(), "{}", messages.join("\n"));
            eprintln!("sparse storage buffers unavailable");
            continue;
        };
        desc.size = stride * 2;
        let handle = Handle::new(0, 1);
        assert_eq!(
            d.create_sparse_buffer(handle, desc, 1).unwrap(),
            Some(stride)
        );
        eprintln!(
            "testing sparse buffer failure (eviction only = {evict}) on {:?}",
            d.profile().completion
        );
        let replace = |d: &mut VulkanDevice, page| {
            d.enqueue_buffer_pages(
                handle,
                BufferPageUpdate::Replace(std::slice::from_ref(&(page..page + 1))),
            )
        };
        for page in [0, 1, 0] {
            assert_eq!(replace(&mut d, page).unwrap(), AtlasEnqueue::Queued);
        }
        d.wait_atlas().unwrap();
        assert!(d.flight.is_empty() && !d.cx.sparse_bind_pending.get());
        d.cx.trace.borrow_mut().faults =
            vec![(Point::Submit, vk::Result::ERROR_OUT_OF_HOST_MEMORY, 1)];
        let result = if evict {
            d.enqueue_buffer_pages(handle, BufferPageUpdate::Replace(&[]))
        } else {
            replace(&mut d, 1)
        };
        assert!(result.is_err());
        assert!(d.loss.is_some() && d.flight.is_empty());
        assert!(d.cx.sparse_bind_pending.get());
        d.cx.trace.borrow_mut().faults.clear();
        d.recover_device().unwrap();
        assert_eq!(d.generation(), 2);
        assert!(!d.cx.sparse_bind_pending.get());
        assert!(
            replace(&mut d, 0).is_err(),
            "stale handle survived recovery"
        );
        let messages = d.close_with_validation_messages().unwrap();
        assert!(messages.is_empty(), "{}", messages.join("\n"));
    }
}

#[test]
fn sparse_bridge_reuses_a_binary_without_waiting_on_the_host() {
    let validation = std::env::var_os("EXACT_VULKAN_VALIDATION").is_some();
    let d = VulkanDevice::open(Capabilities::default(), validation, false).unwrap();
    assert_eq!(d.profile().completion, Path::Legacy);
    let prior = d.cx.binary().unwrap();
    let mut pending = Vec::new();
    d.cx.trace.borrow_mut().faults = vec![(Point::Wait, vk::Result::TIMEOUT, 1)];
    for serial in 1..=2 {
        // Without sparse support, let the upload consume the bridge directly.
        let encoder =
            d.cx.begin::<presentation_mode::Plain>(&d.command_pools)
                .unwrap();
        d.cx.end(&encoder.commands).unwrap();
        d.cx.signal_sparse_prior(&prior).unwrap();
        assert!(d.cx.sparse_bind_pending.get());
        d.cx.submit(
            &encoder.commands,
            serial,
            &present::Presentation::default(),
            Some(prior.raw),
        )
        .unwrap();
        d.cx.sparse_bind_pending.set(false);
        pending.push(encoder);
    }
    d.cx.trace.borrow_mut().faults.clear();
    d.cx.wait(2).unwrap();
    drop(pending);
    drop(prior);
    let (_, messages) = teardown(d);
    assert!(messages.is_empty(), "{}", messages.join("\n"));
}

#[test]
fn recovery_refuses_a_device_without_granted_storage_formats() {
    let mut d = open();
    if !d.supports_extended_storage_formats() {
        eprintln!("NOT RUN: extended storage formats unavailable");
        return;
    }
    d.lose("adapter removed".into());
    model::select(Some(model::Model::Minimum11));
    let refused = d.recover_device();
    model::select(None);
    let reason = refused.unwrap_err();
    assert!(reason.contains("R8Unorm and Rg16Float"), "{reason}");
    assert_eq!(d.generation(), 1);
    d.recover_device().unwrap();
    assert!(d.supports_extended_storage_formats());
    let (_, messages) = teardown(d);
    assert!(messages.is_empty(), "{}", messages.join("\n"));
}

#[test]
fn storage_textures_and_layouts_need_the_extended_formats() {
    let check = |d: &VulkanDevice, format, kind| {
        let texture = Command::CreateTexture(
            Handle::new(0, 1),
            TextureDesc {
                size: Size {
                    width: 4,
                    height: 4,
                },
                format,
                layers: 0,
                samples: SampleCount::One,
                usage: TextureUsage::STORAGE_BINDING,
            },
        );
        let entry = BindingLayout {
            binding: 0,
            visibility: Stages::Compute,
            kind,
        };
        let layout = Command::CreateBindGroupLayout(Handle::new(0, 1), vec![entry]);
        [texture, layout].map(|c| d.check(&frame(vec![c], vec![])).map(drop))
    };
    let full = VulkanDevice::new(Capabilities::default()).unwrap();
    model::select(Some(model::Model::Minimum11));
    let narrow = VulkanDevice::new(Capabilities::default());
    model::select(None);
    let narrow = narrow.unwrap();
    for (format, kind) in [
        (Format::R8Unorm, BindingKind::StorageTextureWriteR8Unorm),
        (Format::Rg16Float, BindingKind::StorageTextureWriteRg16Float),
    ] {
        if full.supports_extended_storage_formats() {
            assert!(check(&full, format, kind).iter().all(Result::is_ok));
        }
        for refused in check(&narrow, format, kind) {
            let reason = refused.unwrap_err().reason;
            assert!(reason.contains("StorageImageExtendedFormats"), "{reason}");
        }
    }
    let kind = BindingKind::StorageTextureWriteRgba8Unorm;
    let [_, layout] = check(&narrow, Format::Rgba8Unorm, kind);
    layout.unwrap();
}

#[test]
fn an_atlas_whose_wait_fails_is_created_again_after_recovery() {
    let size = Size {
        width: 64,
        height: 64,
    };
    for pending in [false, true] {
        let mut d = open();
        if pending {
            d.cx.trace.borrow_mut().held = Some((d.serial, u32::MAX));
        } else {
            d.cx.trace.borrow_mut().faults = lost(Point::Wait);
        }
        let released = counts(&d).1;
        d.create_depth_atlas(Handle::new(1, 1), size, 1)
            .unwrap_err();
        assert!(d.loss.is_some());
        assert_eq!(counts(&d).1, released, "the queue may still use the atlas");
        d.cx.trace.borrow_mut().held = None;
        d.cx.trace.borrow_mut().faults.clear();
        d.recover_device().unwrap();
        d.create_depth_atlas(Handle::new(1, 2), size, 1).unwrap();
        let (_, messages) = teardown(d);
        assert!(messages.is_empty(), "{}", messages.join("\n"));
    }
}

#[test]
fn a_pending_sparse_bind_alone_requires_queue_completion() {
    let mut d = open();
    if !d.flight.is_empty() {
        d.cx.wait(d.serial).unwrap();
        d.settle();
    }
    assert!(d.flight.is_empty() && d.retired.is_empty());

    // A failed bind leaves the bridge without a covering frame serial.
    let prior = d.cx.binary().unwrap();
    d.cx.signal_sparse_prior(&prior).unwrap();
    d.lose("sparse bind failed".into());
    d.cx.trace.borrow_mut().faults = vec![(Point::Idle, vk::Result::TIMEOUT, 1)];
    let before = counts(&d).1;
    assert_eq!(
        d.close_generation(Instant::now() + present::BOUND, generation::Close::Recover),
        Err(vk::Result::TIMEOUT)
    );
    assert!(d.cx.sparse_bind_pending.get());
    assert_eq!(counts(&d).1, before);

    d.cx.trace.borrow_mut().faults.clear();
    d.close_generation(Instant::now() + present::BOUND, generation::Close::Recover)
        .unwrap();
    assert!(!d.cx.sparse_bind_pending.get());
    drop(prior);
    let (released, messages) = teardown(d);
    assert!(released > before);
    assert!(messages.is_empty(), "{}", messages.join("\n"));
}

#[test]
fn a_failed_wait_at_teardown_keeps_everything_the_queue_may_use() {
    for fail in [
        None,
        Some(vk::Result::ERROR_OUT_OF_HOST_MEMORY),
        Some(vk::Result::TIMEOUT),
    ] {
        let mut d = open();
        d.cx.trace.borrow_mut().held = Some((d.serial, u32::MAX));
        d.submit(SubmissionId(2), &staged(1));
        if let Some(result) = fail {
            d.cx.trace.borrow_mut().faults = vec![(Point::Idle, result, 1)];
        }
        let before = counts(&d).1;
        let (released, _) = teardown(d);
        if fail == Some(vk::Result::TIMEOUT) {
            assert_eq!(released, before, "a missed bound releases nothing");
        } else {
            assert!(released > before, "a completed wait releases the work");
        }
    }
}

fn loss_while_recording(point: Point, completed_first: bool) {
    let mut d = open();
    if !completed_first {
        d.cx.trace.borrow_mut().held = Some((d.serial, u32::MAX));
    }
    d.submit(SubmissionId(2), &read(2));
    if completed_first {
        d.cx.wait(d.serial).unwrap();
    }
    // Completion read before the loss is still published; otherwise the loss is sticky.
    d.cx.trace.borrow_mut().faults = if completed_first {
        vec![(point, LOST, 1)]
    } else {
        lost(point)
    };
    let before = counts(&d);
    d.submit(SubmissionId(3), &staged(1));
    let replies = bodies(&mut d);
    assert!(d.loss.is_some());
    if completed_first {
        assert!(
            replies
                .iter()
                .any(|(s, b)| *s == 2 && matches!(b, ReplyBody::Readback { .. })),
            "what completed is published: {replies:?}"
        );
        lost_then_refused(&replies, None, 3);
    } else {
        released_only_new(&d, before);
        lost_then_refused(&replies, Some(2), 3);
    }
    d.cx.trace.borrow_mut().held = None;
    d.cx.trace.borrow_mut().faults.clear();
    d.recover_device().unwrap();
    assert_eq!(d.generation(), 2);
    let messages = d.take_validation_messages();
    assert!(messages.is_empty(), "{}", messages.join("\n"));
}

#[test]
fn loss_while_staging_faults_the_oldest_and_recovers() {
    loss_while_recording(Point::Allocate, false);
    loss_while_recording(Point::Allocate, true);
}

#[test]
fn loss_while_encoding_faults_the_oldest_and_recovers() {
    loss_while_recording(Point::Begin, false);
    loss_while_recording(Point::Begin, true);
}

fn fourth_frame(
    faults: Vec<(Point, vk::Result, u32)>,
    waits: u32,
) -> (VulkanDevice, Vec<(u64, ReplyBody)>) {
    let mut d = open();
    d.cx.trace.borrow_mut().held = Some((d.serial, waits));
    for id in 2..5 {
        d.submit(SubmissionId(id), &read(id));
    }
    assert_eq!(d.flight.len(), 3);
    d.cx.trace.borrow_mut().faults = faults;
    let before = counts(&d);
    d.submit(SubmissionId(5), &read(5));
    let replies = bodies(&mut d);
    if d.loss.is_some() {
        assert_eq!(counts(&d).1, before.1, "nothing in flight is released");
        let mut trace = d.cx.trace.borrow_mut();
        trace.faults.clear();
        trace.held = None;
    }
    (d, replies)
}

#[test]
fn loss_while_waiting_for_the_fourth_frame_faults_the_oldest() {
    let (d, replies) = fourth_frame(lost(Point::Wait), u32::MAX);
    lost_then_refused(&replies, Some(2), 5);
    let (_, messages) = teardown(d);
    assert!(messages.is_empty(), "{}", messages.join("\n"));
}

/// The fourth frame waits for the oldest and is committed. The four readbacks then arrive
/// under their own submissions, in submission order, whenever each completes: the wait
/// establishes only that the oldest finished.
#[test]
fn a_slow_oldest_frame_is_waited_for() {
    let (mut d, mut replies) = fourth_frame(vec![], 0);
    assert!(d.loss.is_none(), "{replies:?}");
    assert!(
        replies
            .iter()
            .any(|(s, b)| *s == 5 && matches!(b, ReplyBody::Committed)),
        "{replies:?}"
    );
    let readbacks = |replies: &[(u64, ReplyBody)]| {
        replies
            .iter()
            .filter(|(_, b)| matches!(b, ReplyBody::Readback { .. }))
            .map(|(s, _)| *s)
            .collect::<Vec<_>>()
    };
    let end = std::time::Instant::now() + std::time::Duration::from_secs(30);
    while readbacks(&replies).len() < 4 && std::time::Instant::now() < end {
        replies.extend(bodies(&mut d));
    }
    assert_eq!(readbacks(&replies), [2, 3, 4, 5], "{replies:?}");
    let mut order = crate::corpus::Order::default();
    replies.iter().for_each(|(s, b)| order.check(*s, b));
    replay(&mut d, SubmissionId(6), &read(6));
}

#[test]
fn an_oldest_frame_past_the_limit_is_faulted_and_the_device_lost() {
    let (d, replies) = fourth_frame(vec![], u32::MAX);
    lost_then_refused(&replies, Some(2), 5);
    assert!(
        replies.iter().any(
            |(_, b)| matches!(b, ReplyBody::Fault { reason, .. } if reason.contains("timed out"))
        ),
        "{replies:?}"
    );
    let (_, messages) = teardown(d);
    assert!(messages.is_empty(), "{}", messages.join("\n"));
}

/// The order check refuses a completion reply delivered after a younger submission's.
#[test]
#[should_panic(expected = "2 completed before its commit or after a younger one")]
fn seeded_completion_out_of_submission_order_is_refused() {
    let done = || ReplyBody::Fault {
        command_index: None,
        reason: String::new(),
    };
    let mut order = crate::corpus::Order::default();
    for (id, body) in [
        (2, ReplyBody::Committed),
        (3, ReplyBody::Committed),
        (3, done()),
        (2, done()),
    ] {
        order.check(id, &body);
    }
}

#[path = "second_frame.rs"]
mod second_frame;
