use super::*;

#[derive(Clone, Copy, PartialEq, Eq)]
pub(super) enum Seed {
    None,
    ExtraBuffer,
    ReuseBeforeCompletion,
    SkipBufferZero,
    KeepStagedBuffer,
    KeepDiscarded,
    NilDepthState,
    /// A present to a layer of another format leaves the drawable unwritten.
    SkipsConversion,
    /// A window's readback reads the drawable before the picture is in it.
    ReadsBeforePicture,
    /// An acquire on `nextDrawable` leaves a stopped link's state unsettled.
    LeavesStopping,
    /// A resize keeps the drawable held before it, and its present takes it.
    PresentsStale,
    /// A snapshot made for one source format serves a source of another.
    SnapshotAnyFormat,
    /// Every submission that leaves work makes the poll deadline, read or not.
    EagerPollDeadline,
    /// Drops resolved per-pass timestamp nanoseconds to `None`.
    DropTimestamps,
}

pub(super) fn extra_buffer(d: &mut MetalDevice) {
    let cmd = d.queue.commandBuffer().unwrap();
    d.count.command_buffers_created(1);
    cmd.commit();
    d.count.command_buffers_committed(1);
    cmd.waitUntilCompleted();
    assert_eq!(cmd.status(), MTLCommandBufferStatus::Completed);
}

pub(super) fn poison_new_buffer(buffer: &ProtocolObject<dyn MTLBuffer>) {
    // Do not depend on the driver handing out dirty memory.
    use objc2::Message;
    ffi::Upload::new(buffer.retain())
        .unwrap()
        .write(0, &[0xA5; 4][..buffer.length().min(4)]);
}

fn frame(commands: Vec<Command>) -> Frame {
    Frame {
        commands,
        bytes: vec![],
    }
}

fn create(i: u32) -> Command {
    Command::CreateBuffer(
        Handle::new(i, 1),
        BufferDesc {
            size: 4,
            usage: BufferUsage::COPY_DST,
        },
    )
}

fn upload(i: u32) -> Frame {
    Frame {
        commands: vec![Command::WriteBuffer {
            buffer: Handle::new(i, 1),
            offset: 0,
            bytes: ByteRange {
                offset: 0,
                length: 4,
            },
        }],
        bytes: vec![42; 4],
    }
}

fn device() -> MetalDevice {
    MetalDevice::new(Capabilities::default()).unwrap()
}

fn submit(d: &mut MetalDevice, number: u64, f: &Frame) -> ReplyBody {
    let id = SubmissionId(number);
    d.submit(id, f);
    let mut replies = d.poll();
    assert_eq!(replies.len(), 1, "{replies:?}");
    let reply = replies.pop().unwrap();
    assert_eq!((reply.submission, reply.generation), (id, 1));
    reply.body
}

fn commit(d: &mut MetalDevice, n: u64, f: &Frame) {
    assert_eq!(submit(d, n, f), ReplyBody::Committed);
}

#[test]
fn empty_frame_commits_nothing() {
    let mut d = device();
    let empty = frame(vec![]);
    for id in 1..=600 {
        commit(&mut d, id, &empty);
    }
    commit(
        &mut d,
        601,
        &frame(vec![Command::CreatePipelineLayout(
            Handle::new(0, 1),
            vec![],
        )]),
    );
    commit(&mut d, 602, &frame(vec![create(0)]));
    commit(
        &mut d,
        603,
        &frame(vec![Command::Destroy(Kind::Buffer, Handle::new(0, 1))]),
    );
    let calls = d.counters();
    assert_eq!(
        (
            calls.command_buffers_created,
            calls.command_buffers_committed,
            calls.events_signaled
        ),
        (0, 0, 0)
    );
}

#[test]
fn anisotropic_sampler_commits_and_refuses_seeded_invalid() {
    let mut d = device();
    let linear = SamplerDesc {
        address: AddressMode::Repeat,
        mag: Filter::Linear,
        min: Filter::Linear,
        mipmap: Filter::Linear,
        compare: None,
    };
    commit(
        &mut d,
        1,
        &frame(vec![
            Command::CreateAnisotropicSampler(Handle::new(0, 1), linear.clone(), 8),
            Command::Destroy(Kind::Sampler, Handle::new(0, 1)),
        ]),
    );
    match submit(
        &mut d,
        2,
        &frame(vec![Command::CreateAnisotropicSampler(
            Handle::new(1, 1),
            SamplerDesc {
                mipmap: Filter::Nearest,
                ..linear
            },
            8,
        )]),
    ) {
        ReplyBody::Refused(r) => assert!(r.reason.contains("anisotropic filter"), "{r:?}"),
        other => panic!("expected refusal, got {other:?}"),
    }
}

fn check_command_buffers(seed: Seed, work: bool) -> Result<(), (u64, u64, u64)> {
    let mut d = device();
    commit(&mut d, 1, &frame(vec![create(0)]));
    d.seed = seed;
    let f = if work { upload(0) } else { frame(vec![]) };
    commit(&mut d, 2, &f);
    let c = d.frame_record().calls;
    let actual = (
        c.command_buffers_created,
        c.command_buffers_committed,
        c.events_signaled,
    );
    let n = u64::from(work);
    (actual == (n, n, n)).then_some(()).ok_or(actual)
}

#[test]
fn seeded_extra_native_command_buffer_is_refused() {
    for work in [false, true] {
        let n = u64::from(work);
        assert_eq!(check_command_buffers(Seed::None, work), Ok(()));
        let actual = check_command_buffers(Seed::ExtraBuffer, work);
        assert_eq!(actual, Err((n + 1, n + 1, n)));
        eprintln!("command-buffer law ({n} expected) refused {actual:?}");
    }
}

fn check_held_completion(seed: Seed) -> Result<(), (u64, u64)> {
    let mut d = device();
    commit(&mut d, 1, &frame(vec![create(0), create(1)]));
    d.hold_completion_at(Some(0));
    commit(&mut d, 2, &upload(0));
    // The test advances the native event but not the value the executor may reap.
    // The seed must not depend on races or recycle memory still in use by the GPU.
    assert!(d.event.waitUntilSignaledValue_timeoutMS(d.serial, 5000));
    d.seed = seed;
    commit(
        &mut d,
        3,
        &frame(vec![Command::Destroy(Kind::Buffer, Handle::new(0, 1))]),
    );
    commit(&mut d, 4, &upload(1));
    let c = d.counters();
    let actual = (c.objects_retired, c.staging_allocations);
    (actual == (0, 2)).then_some(()).ok_or(actual)
}

#[test]
fn seeded_reuse_before_held_completion_is_refused() {
    assert_eq!(check_held_completion(Seed::None), Ok(()));
    let actual = check_held_completion(Seed::ReuseBeforeCompletion);
    assert_eq!(actual, Err((1, 1)));
    eprintln!("held completion refused (retired objects, staging allocations) {actual:?}");
}

#[test]
fn fourth_frame_refuses_without_publishing_until_completion_is_observed() {
    for retained in [1, 8] {
        let mut d = device();
        commit(&mut d, 1, &frame((0..retained).map(create).collect()));
        d.hold_completion_at(Some(0));
        for id in 2..=4 {
            commit(&mut d, id, &upload(0));
        }
        let mut fourth = upload(0);
        fourth.commands.push(create(retained));
        let refused = submit(&mut d, 5, &fourth);
        assert!(matches!(refused, ReplyBody::Refused(r) if r.reason.contains("in-flight limit")));
        assert_eq!(d.serial, 3);
        assert_eq!(d.counters().command_buffers_committed, 3);
        assert!(!d.resources.contains_key(&(Kind::Buffer as u32, retained)));
        d.hold_completion_at(None);
        commit(&mut d, 6, &fourth);
        assert_eq!(d.serial, 4);
    }
}

fn check_zero(seed: Seed) -> Result<(), Vec<u8>> {
    let mut d = device();
    d.seed = seed;
    commit(&mut d, 1, &frame(vec![create(0)]));
    let Object::Buffer(buffer) = &d.resources[&(Kind::Buffer as u32, 0)] else {
        panic!("committed buffer is missing");
    };
    let bytes = ffi::read(buffer, 4, 4, 1).unwrap();
    (bytes == [0; 4]).then_some(()).ok_or(bytes)
}

#[test]
fn seeded_skipped_buffer_zero_is_refused() {
    assert_eq!(check_zero(Seed::None), Ok(()));
    let Err(bytes) = check_zero(Seed::SkipBufferZero) else {
        panic!("uninitialized native buffer passed");
    };
    assert_eq!(bytes, [0xA5; 4]);
    eprintln!("zero initialization refused {bytes:?}");
}

#[test]
fn initial_uploads_clear_only_mips_that_need_zeroes() {
    let mut d = device();
    let desc = TextureDesc {
        size: Size {
            width: 4,
            height: 4,
        },
        format: Format::R8Unorm,
        usage: TextureUsage::COPY_SRC | TextureUsage::COPY_DST | TextureUsage::TEXTURE_BINDING,
        samples: SampleCount::One,
        layers: 0,
    };
    let texture = |i| Handle::new(i, 1);
    let create = |i| Command::CreateTexture(texture(i), desc.clone());
    let bytes = ByteRange {
        offset: 0,
        length: 16,
    };
    let rect = |y, width, height| Rect {
        x: 0,
        y,
        width,
        height,
    };
    let write = |i, y, height| Command::WriteTexture(texture(i), rect(y, 4, height), bytes, 4, 0);
    let mip = |i| Command::WriteTextureMip(texture(i), rect(0, 2, 2), bytes, 4, 0, 1);
    let read = |i| Command::ReadTexture {
        texture: texture(i),
        into: i.into(),
    };
    let mut f = frame(vec![
        create(0),
        Command::CreateMipTexture(texture(1), desc.clone(), 3),
        write(0, 0, 4),
        write(1, 0, 2),
        mip(1),
        write(1, 2, 2),
        read(1),
        // Equal row totals can hide a gap.
        create(2),
        write(2, 0, 2),
        write(2, 1, 2),
        read(2),
        create(3),
        write(3, 0, 2),
        read(3),
        write(3, 2, 2),
        create(4),
        Command::CreateTextureView(Handle::new(4, 1), texture(4)),
        write(4, 0, 4),
        Command::CreateTexture(
            texture(5),
            TextureDesc {
                layers: 2,
                ..desc.clone()
            },
        ),
        write(5, 0, 4),
        create(6),
        write(6, 2, 2),
        write(6, 0, 1),
        write(6, 1, 1),
        create(7),
        create(8),
        Command::CopyTexture {
            source: texture(7),
            region: rect(0, 2, 2),
            target: texture(8),
            x: 0,
            y: 0,
        },
        write(7, 0, 4),
        write(8, 0, 4),
        Command::CreateMipTexture(texture(9), desc, 2),
        Command::CreateTextureViewMip {
            handle: Handle::new(9, 1),
            texture: texture(9),
            base_mip: 1,
            mip_count: 1,
        },
        write(9, 0, 4),
        mip(9),
    ]);
    f.bytes = vec![91; 16];
    d.hold_completion_at(Some(0));
    commit(&mut d, 1, &f);
    assert_eq!(
        d.flight[0].transfers.creation_clears,
        [
            (1, 2),
            (2, 0),
            (3, 0),
            (4, 0),
            (5, 0),
            (7, 0),
            (8, 0),
            (9, 1)
        ]
    );
    d.flight[0].cmd.waitUntilCompleted();
    d.hold_completion_at(None);
    let mut reads = BTreeMap::new();
    for reply in d.poll() {
        let ReplyBody::Readback { id, bytes, .. } = reply.body else {
            panic!("{reply:?}");
        };
        reads.insert(id, bytes);
    }
    assert_eq!(reads[&1], f.bytes);
    assert_eq!(reads[&2], [&[91; 12][..], &[0; 4]].concat());
    assert_eq!(reads[&3], [&[91; 8][..], &[0; 8]].concat());
}

#[test]
fn initial_uploads_keep_the_clear_for_a_partial_compression_block() {
    let astc = Capabilities::TEXTURE_COMPRESSION_ASTC;
    if !MetalDevice::supported_capabilities()
        .unwrap()
        .contains(astc)
    {
        return;
    }
    let mut d = MetalDevice::new(astc).unwrap();
    let texture = Handle::new(0, 1);
    let desc = TextureDesc {
        size: Size {
            width: 4,
            height: 4,
        },
        format: Format::Astc4x4Unorm,
        usage: TextureUsage::TEXTURE_BINDING | TextureUsage::COPY_DST,
        samples: SampleCount::One,
        layers: 0,
    };
    let write = |level, side| {
        Command::WriteTextureMip(
            texture,
            Rect {
                x: 0,
                y: 0,
                width: side,
                height: side,
            },
            ByteRange {
                offset: 0,
                length: 16,
            },
            16,
            0,
            level,
        )
    };
    let mut f = frame(vec![
        Command::CreateMipTexture(texture, desc, 2),
        write(0, 4),
        write(1, 2),
    ]);
    f.bytes = vec![0; 16];
    d.hold_completion_at(Some(0));
    commit(&mut d, 1, &f);
    assert_eq!(d.flight[0].transfers.creation_clears, [(0, 1)]);
    d.flight[0].cmd.waitUntilCompleted();
    d.hold_completion_at(None);
    assert!(d.poll().is_empty());
}

fn check_allocation_refusal(seed: Seed) -> Result<(), &'static str> {
    let mut d = device();
    d.seed = seed;
    d.fail_nth_allocation(2);
    assert!(
        matches!(submit(&mut d, 1, &frame(vec![create(0), create(1)])),
            ReplyBody::Refused(r) if r.command_index == 1 && r.reason == "injected allocation failure")
    );
    assert_eq!(d.frame_record().calls.command_buffers_created, 0);
    assert!(matches!(submit(&mut d, 2, &upload(0)),
        ReplyBody::Refused(r) if r.reason.contains("unknown")));
    if !d.failed_buffer_released() {
        return Err("the aborted frame kept a staged native buffer");
    }
    commit(&mut d, 3, &frame(vec![create(0), create(1)]));
    commit(&mut d, 4, &upload(1));
    Ok(())
}

#[test]
fn seeded_retained_creation_after_abort_is_refused() {
    assert_eq!(check_allocation_refusal(Seed::None), Ok(()));
    let actual = check_allocation_refusal(Seed::KeepStagedBuffer);
    assert_eq!(actual, Err("the aborted frame kept a staged native buffer"));
    eprintln!("creation rollback refused {actual:?}");
}

fn upload_allocations(bytes: u32, discard_idle: bool) -> u64 {
    let mut d = device();
    let mut create = create(0);
    let Command::CreateBuffer(_, desc) = &mut create else {
        unreachable!()
    };
    desc.size = bytes.into();
    commit(&mut d, 1, &frame(vec![create]));
    let finish = |d: &mut MetalDevice| {
        assert!(d.event.waitUntilSignaledValue_timeoutMS(d.serial, 5000));
        assert!(d.poll().is_empty());
    };
    d.hold_completion_at(Some(0));
    for id in 2..=4 {
        commit(&mut d, id, &upload(0));
    }
    d.hold_completion_at(None);
    finish(&mut d);
    assert_eq!(d.counters().staging_allocations, 3);
    let mut large = upload(0);
    large.bytes.resize(bytes as usize, 23);
    let Command::WriteBuffer { bytes: range, .. } = &mut large.commands[0] else {
        unreachable!()
    };
    range.length = bytes;

    for id in 5..=7 {
        commit(&mut d, id, &large);
        finish(&mut d);
    }
    assert_eq!(
        d.belt.largest_request(),
        Some(2 << 20),
        "each staging run fits in 2 MiB"
    );
    d.reset_counters();
    let start = std::time::Instant::now();
    for id in 8..16 {
        if discard_idle {
            d.belt = Default::default();
        }
        commit(&mut d, id, &large);
        finish(&mut d);
    }
    let calls = d.counters();
    assert_eq!(calls.upload_bytes_logical, u64::from(bytes) * 8);
    eprintln!(
        "{bytes} bytes/upload, 8 uploads: {} allocation(s), {:?}",
        calls.staging_allocations,
        start.elapsed()
    );
    calls.staging_allocations
}

#[test]
fn larger_steady_uploads_reuse_completed_chunks() {
    for bytes in [2 << 20, 16 << 20] {
        assert_eq!(upload_allocations(bytes, false), 0, "steady allocations");
    }
}

#[test]
#[should_panic(expected = "steady allocations")]
fn seeded_allocating_each_upload_fails_steady_law() {
    assert_eq!(upload_allocations(2 << 20, true), 0, "steady allocations");
}

#[allow(dead_code)]
#[path = "../../wgpu/tests/fixtures/copy_texture.rs"]
mod copy_fixture;

fn discarded_reads(seed: Seed) -> Vec<Vec<u8>> {
    let mut d = device();
    d.seed = seed;
    d.submit(SubmissionId(1), &copy_fixture::discarded());
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
    let mut reads = vec![None; 3];
    while reads.iter().any(Option::is_none) {
        for reply in d.poll() {
            match reply.body {
                ReplyBody::Readback { id, bytes, .. } => reads[id as usize] = Some(bytes),
                ReplyBody::Committed | ReplyBody::PassTime { .. } => {}
                other => panic!("{other:?}"),
            }
        }
        assert!(std::time::Instant::now() < deadline);
    }
    reads.into_iter().flatten().collect()
}

/// A texture a pass discarded reads as zero when a copy reads it or writes
/// part of it; the seed that keeps the store's undefined contents is
/// refused by the same bytes.
#[test]
fn seeded_a_discarded_texture_left_undefined_is_refused() {
    let expected = copy_fixture::discarded_expected();
    assert_eq!(discarded_reads(Seed::None), expected);
    let kept = discarded_reads(Seed::KeepDiscarded);
    assert_ne!(kept, expected, "the kept discard read as zero");
    eprintln!("kept discard reads texture 0 as {:?}", &kept[0][..4]);
}

/// The record of discarded textures changes only with a frame that runs: a
/// frame refused between the discarding passes and the copies leaves it, and
/// the copies still read zero.
#[test]
fn a_refused_frame_leaves_the_discarded_record() {
    let mut d = device();
    let whole = copy_fixture::discarded();
    let at = whole
        .commands
        .iter()
        .position(|c| matches!(c, Command::CopyTexture { .. }))
        .unwrap();
    let (passes, copies) = whole.commands.split_at(at);
    let settled = |d: &mut MetalDevice, n: u64, f: &Frame| {
        d.submit(SubmissionId(n), f);
        d.poll()
            .into_iter()
            .map(|r| r.body)
            .find(|b| !matches!(b, ReplyBody::PassTime { .. }))
            .unwrap()
    };
    assert_eq!(
        settled(&mut d, 1, &frame(passes.to_vec())),
        ReplyBody::Committed
    );
    let before = d.discarded.clone();
    assert_eq!(before.len(), 2, "two textures discarded");
    let mut refused = copies.to_vec();
    if let Some(Command::CopyTexture { region, .. }) = refused.first_mut() {
        region.width = 0;
    }
    assert!(matches!(
        settled(&mut d, 2, &frame(refused)),
        ReplyBody::Refused(_)
    ));
    assert_eq!(d.discarded, before);
    d.submit(SubmissionId(3), &frame(copies.to_vec()));
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
    let mut reads = vec![None; 3];
    while reads.iter().any(Option::is_none) {
        for reply in d.poll() {
            if let ReplyBody::Readback { id, bytes, .. } = reply.body {
                reads[id as usize] = Some(bytes);
            }
        }
        assert!(std::time::Instant::now() < deadline);
    }
    let reads: Vec<_> = reads.into_iter().flatten().collect();
    assert_eq!(reads, copy_fixture::discarded_expected());
    assert!(d.discarded.is_empty(), "each read texture is defined");
}

/// Discarded texture entries are keyed by `(texture_handle_index, mip_level)`,
/// pruned on `Command::Destroy`, cleared on `lose_device`, and zeroed when
/// discarded through a `CreateTextureViewMip` view.
#[test]
fn discarded_tracking_prunes_on_destroy_clears_on_loss_and_handles_mip_views() {
    let mut d = device();
    let desc = TextureDesc {
        size: Size {
            width: 8,
            height: 8,
        },
        format: Format::Rgba8Unorm,
        usage: TextureUsage::RENDER_ATTACHMENT
            | TextureUsage::COPY_SRC
            | TextureUsage::COPY_DST
            | TextureUsage::TEXTURE_BINDING,
        samples: SampleCount::One,
        layers: 0,
    };
    // 1. Repeated create -> discard -> destroy must not leak `d.discarded`.
    for i in 1..=8u32 {
        let tex = Handle::new(i, 1);
        let view = Handle::new(i, 1);
        let f = frame(vec![
            Command::CreateTexture(tex, desc.clone()),
            Command::CreateTextureView(view, tex),
            Command::BeginRenderPass(PassDesc {
                colors: vec![ColorAttachment {
                    view,
                    resolve: None,
                    load: ColorLoad::Clear([Scalar::new(1.0); 4]),
                    store: Store::Discard,
                }],
                depth: None,
                reads: vec![],
                pass: 0,
            }),
            Command::EndRenderPass,
            Command::Destroy(Kind::TextureView, Handle::new(view.index, view.generation)),
            Command::Destroy(Kind::Texture, Handle::new(tex.index, tex.generation)),
        ]);
        d.submit(SubmissionId(u64::from(i)), &f);
        let replies = d.poll();
        assert!(
            replies.iter().any(|r| r.body == ReplyBody::Committed),
            "iteration {i}: {replies:?}"
        );
        assert!(
            d.discarded.is_empty(),
            "Command::Destroy must prune discarded set (iteration {i})"
        );
    }

    // 2. Discarding a `CreateTextureViewMip` view records `(tex.index, base_mip)` and
    //    subsequent ReadTexture on mip 0 zeroes mip 0 when discarded via mip-0 view, while
    //    discarding mip 1 tracks `(tex.index, 1)` and clears on `lose_device`.
    let mip_tex = Handle::new(20, 1);
    let mip0_view = Handle::new(20, 1);
    let mip1_view = Handle::new(21, 1);
    let f = frame(vec![
        Command::CreateMipTexture(mip_tex, desc, 3),
        Command::CreateTextureViewMip {
            handle: mip0_view,
            texture: mip_tex,
            base_mip: 0,
            mip_count: 1,
        },
        Command::CreateTextureViewMip {
            handle: mip1_view,
            texture: mip_tex,
            base_mip: 1,
            mip_count: 1,
        },
        Command::BeginRenderPass(PassDesc {
            colors: vec![ColorAttachment {
                view: mip0_view,
                resolve: None,
                load: ColorLoad::Clear([Scalar::new(1.0); 4]),
                store: Store::Discard,
            }],
            depth: None,
            reads: vec![],
            pass: 0,
        }),
        Command::EndRenderPass,
        Command::BeginRenderPass(PassDesc {
            colors: vec![ColorAttachment {
                view: mip1_view,
                resolve: None,
                load: ColorLoad::Clear([Scalar::new(1.0); 4]),
                store: Store::Discard,
            }],
            depth: None,
            reads: vec![],
            pass: 1,
        }),
        Command::EndRenderPass,
    ]);
    d.submit(SubmissionId(20), &f);
    assert!(d.poll().iter().any(|r| r.body == ReplyBody::Committed));
    assert!(d.discarded.contains(&(20, 0)));
    assert!(d.discarded.contains(&(20, 1)));

    // Reading mip 0 via ReadTexture defines `(20, 0)` (zeroed), leaving `(20, 1)` discarded.
    let read_f = frame(vec![Command::ReadTexture {
        texture: mip_tex,
        into: 9,
    }]);
    d.submit(SubmissionId(21), &read_f);
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
    let mut got = None;
    while got.is_none() {
        for reply in d.poll() {
            if let ReplyBody::Readback { id: 9, bytes, .. } = reply.body {
                got = Some(bytes);
            }
        }
        assert!(std::time::Instant::now() < deadline);
    }
    assert!(got.unwrap().iter().all(|&b| b == 0));
    assert!(!d.discarded.contains(&(20, 0)));
    assert!(d.discarded.contains(&(20, 1)));

    // 3. `lose_device` clears any remaining discarded entries.
    d.lose_device();
    assert!(d.discarded.is_empty());
}

#[allow(dead_code)]
#[path = "../../wgpu/tests/fixtures/render_modes.rs"]
pub(super) mod modes;

const VALIDATED: &str = "EXACT_METAL_VALIDATED_CHILD";

/// In a child under Metal's API validation, draw with a pipeline without
/// depth; elsewhere, do nothing.
#[test]
fn validated_draw_without_depth() {
    let Some(seed) = std::env::var_os(VALIDATED) else {
        return;
    };
    let rec = exact_gpu_bake::rewrite_frames(
        &[modes::frame(SampleCount::One, false, false)],
        crate::target(),
        exact_gpu_manifest::MetalMathMode::DefaultFast,
    )
    .unwrap();
    let mut d = device();
    if seed == "nil" {
        d.seed = Seed::NilDepthState;
    }
    d.register_shaders(rec.metal_variants).unwrap();
    d.submit(SubmissionId(1), &rec.frames[0]);
    assert!(d.event.waitUntilSignaledValue_timeoutMS(d.serial, 5000));
    let replies = d.poll();
    assert!(
        replies.iter().any(|r| r.body == ReplyBody::Committed),
        "{replies:?}"
    );
}

fn under_validation(seed: &str) -> bool {
    std::process::Command::new(std::env::current_exe().unwrap())
        .args(["--exact", "tests::validated_draw_without_depth"])
        .env("MTL_DEBUG_LAYER", "1")
        .env(VALIDATED, seed)
        .output()
        .unwrap()
        .status
        .success()
}

/// A pipeline without depth sets the device's default depth state, which
/// Metal's API validation accepts; the seed sets nil, which it refuses.
#[test]
fn seeded_a_nil_depth_state_is_refused_by_metal_validation() {
    assert!(under_validation("default"));
    assert!(!under_validation("nil"));
}

#[test]
fn supported_capabilities_probe_and_unsupported_request_fails_closed() {
    let supported = MetalDevice::supported_capabilities().expect("probe Metal capabilities");
    let err = MetalDevice::new(Capabilities::MULTI_DRAW_INDIRECT)
        .err()
        .expect("ungranted capability must fail closed before queue creation");
    assert!(err.contains("unavailable Metal capabilities"), "{err}");
    let device = MetalDevice::new(supported).expect("device opens with probed capabilities");
    assert_eq!(device.capabilities(), supported);
}

#[test]
fn timestamp_tick_conversion_rejects_error_value_and_degenerate_calibration() {
    assert_eq!(
        timestamps::convert_ticks(MTLCounterErrorValue, 100, (0, 0), (1000, 1000)),
        None
    );
    assert_eq!(
        timestamps::convert_ticks(10, MTLCounterErrorValue, (0, 0), (1000, 1000)),
        None
    );
    assert_eq!(
        timestamps::convert_ticks(10, 20, (100, 50), (100, 60)),
        None
    );
    assert_eq!(
        timestamps::convert_ticks(10, 20, (100, 50), (200, 50)),
        None
    );
    assert_eq!(
        timestamps::convert_ticks(100, 200, (1000, 500), (2000, 750)),
        Some(400)
    );
    assert_eq!(
        timestamps::convert_ticks(200, 100, (1000, 500), (2000, 750)),
        Some(0)
    );
}

#[test]
fn seeded_metal_timestamp_queries_emit_some_nanos_and_survive_recovery() {
    let supported = MetalDevice::supported_capabilities().expect("probe");
    if !supported.contains(Capabilities::TIMESTAMP_QUERIES) {
        return;
    }
    let rec = exact_gpu_bake::rewrite_frames(
        &[modes::frame(SampleCount::One, false, false)],
        crate::target(),
        exact_gpu_manifest::MetalMathMode::DefaultFast,
    )
    .expect("bake draw frame");
    let run_pass = |seed: Seed, recover: bool| -> Result<Option<u64>, String> {
        let mut d = MetalDevice::new(Capabilities::TIMESTAMP_QUERIES)?;
        d.seed = seed;
        d.register_shaders(rec.metal_variants.clone())?;
        let mut frame = rec.frames[0].clone();
        if recover {
            d.lose_device();
            let _ = d.poll();
            d.recover_device()?;
            assert!(d.capabilities().contains(Capabilities::TIMESTAMP_QUERIES));
            for cmd in &mut frame.commands {
                match cmd {
                    Command::CreateBuffer(h, _) => h.generation = 2,
                    Command::CreateTexture(h, _) | Command::CreateMipTexture(h, _, _) => {
                        h.generation = 2
                    }
                    Command::CreateTextureView(h, t) => {
                        h.generation = 2;
                        t.generation = 2;
                    }
                    Command::CreateBakedShaderModule(h, ..) => h.generation = 2,
                    Command::CreatePipelineLayout(h, gs) => {
                        h.generation = 2;
                        for g in gs {
                            g.generation = 2;
                        }
                    }
                    Command::CreateRenderPipeline(h, desc) => {
                        h.generation = 2;
                        desc.layout.generation = 2;
                        desc.shader.generation = 2;
                    }
                    Command::WriteBuffer { buffer, .. } => buffer.generation = 2,
                    Command::BeginRenderPass(p) => {
                        for c in &mut p.colors {
                            c.view.generation = 2;
                            if let Some(r) = &mut c.resolve {
                                r.generation = 2;
                            }
                        }
                        if let Some(depth) = &mut p.depth {
                            depth.view.generation = 2;
                        }
                        for r in &mut p.reads {
                            r.generation = 2;
                        }
                    }
                    Command::SetPipeline(h) => h.generation = 2,
                    Command::SetVertexBuffer(_, h, ..) => h.generation = 2,
                    Command::SetIndexBuffer(h, ..) => h.generation = 2,
                    Command::ReadTexture { texture, .. } => texture.generation = 2,
                    _ => {}
                }
            }
        }
        d.submit(SubmissionId(1), &frame);
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
        let mut got = None;
        while got.is_none() {
            for r in d.poll() {
                if let ReplyBody::PassTime { nanos, .. } = r.body {
                    got = Some(nanos);
                }
            }
            assert!(
                std::time::Instant::now() < deadline,
                "timed out waiting for PassTime"
            );
        }
        Ok(got.unwrap())
    };
    assert!(
        run_pass(Seed::None, false).unwrap().is_some(),
        "real Metal draw pass must report Some(ns)"
    );
    assert!(
        run_pass(Seed::DropTimestamps, false).unwrap().is_none(),
        "seeded DropTimestamps must yield None"
    );
    assert!(
        run_pass(Seed::None, true).unwrap().is_some(),
        "recovered Metal device must recreate timestamp buffers and report Some(ns)"
    );
}

#[test]
fn mapped_upload_keeps_its_allocation_and_row_padding() {
    let device = MetalDevice::new(Capabilities::default()).unwrap();
    let page = ffi::Upload::new(transfer::shared(&device.raw, 16).unwrap()).unwrap();
    page.write(0, &[9; 16]);
    let recycled = page.clone();
    drop(page);
    recycled.write_rows(4, 4, &[1, 2, 0, 3, 4], 3, 2, 2);
    assert_eq!(
        ffi::read_bytes(recycled.buffer(), 16).unwrap(),
        [9, 9, 9, 9, 1, 2, 9, 9, 3, 4, 9, 9, 9, 9, 9, 9]
    );
}

#[test]
fn prepared_upload_replays_with_distinct_submissions() {
    let mut d = device();
    assert!(d.prepare(upload(1)).is_err());
    assert!(d.prepare(frame(vec![create(1)])).is_err());
    commit(&mut d, 1, &frame(vec![create(1)]));
    let mut template = d.prepare(upload(1)).unwrap();
    for id in [2, 3] {
        template.replay(SubmissionId(id));
        let replies = template.poll();
        assert_eq!(replies.len(), 1);
        assert_eq!(replies[0].submission, SubmissionId(id));
        assert_eq!(replies[0].body, ReplyBody::Committed);
    }
    let work = template.into_frame();
    {
        let mut rebound = d.prepare(&work).unwrap();
        rebound.replay(SubmissionId(4));
        assert_eq!(rebound.poll()[0].body, ReplyBody::Committed);
    }
    commit(
        &mut d,
        5,
        &frame(vec![Command::Destroy(Kind::Buffer, Handle::new(1, 1))]),
    );
    let missing = d.prepare(&work).err().unwrap();
    assert!(missing.reason.contains("unknown Buffer handle"));
    d.lose_device();
    let _ = d.poll();
    d.recover_device().unwrap();
    let mut replacement = create(1);
    let Command::CreateBuffer(handle, _) = &mut replacement else {
        unreachable!()
    };
    handle.generation = d.generation();
    d.submit(SubmissionId(6), &frame(vec![replacement]));
    assert_eq!(d.poll()[0].body, ReplyBody::Committed);
    let stale = d.prepare(&work).err().unwrap();
    assert!(stale.reason.contains("stale generation"));
}

#[test]
fn placed_texture_clears_between_logical_owners() {
    let mut d = device();
    let desc = TextureDesc {
        size: Size {
            width: 4,
            height: 4,
        },
        format: Format::Rgba8Unorm,
        samples: SampleCount::One,
        layers: 0,
        usage: TextureUsage::COPY_SRC | TextureUsage::COPY_DST | TextureUsage::TEXTURE_BINDING,
    };
    let mut f = frame(vec![
        Command::CreateTexture(Handle::new(1, 1), desc.clone()),
        Command::WriteTexture(
            Handle::new(1, 1),
            Rect {
                x: 0,
                y: 0,
                width: 4,
                height: 4,
            },
            ByteRange {
                offset: 0,
                length: 64,
            },
            16,
            0,
        ),
        Command::ReadTexture {
            texture: Handle::new(1, 1),
            into: 1,
        },
        Command::Destroy(Kind::Texture, Handle::new(1, 1)),
        Command::CreateTexture(Handle::new(2, 1), desc.clone()),
        Command::CreateTexture(Handle::new(3, 1), desc),
        Command::Present {
            target: PresentTarget::SharedTexture(Handle::new(3, 1)),
        },
        Command::ReadTexture {
            texture: Handle::new(2, 1),
            into: 2,
        },
    ]);
    f.bytes = vec![91; 64];
    d.submit(SubmissionId(1), &f);
    let mut reads = BTreeMap::new();
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
    while reads.len() < 2 {
        for reply in d.poll() {
            match reply.body {
                ReplyBody::Readback { id, bytes, .. } => {
                    reads.insert(id, bytes);
                }
                ReplyBody::Committed | ReplyBody::Presentation(Presentation::NotReported) => {}
                other => panic!("{other:?}"),
            }
        }
        assert!(std::time::Instant::now() < deadline);
    }
    assert_eq!(reads[&1], f.bytes);
    assert_eq!(reads[&2], vec![0; 64]);
    if d.raw.supportsFamily(MTLGPUFamily::Apple6) {
        let Object::Texture(t) = &d.resources[&(Kind::Texture as u32, 2)] else {
            unreachable!()
        };
        assert_eq!(t.raw.heap().unwrap().r#type(), MTLHeapType::Placement);
    }
}

#[cfg(debug_assertions)]
#[test]
fn atlas_stream_is_bounded_and_loses_partial_mappings_on_failure() {
    let mut d = device();
    let h = Handle::new(7, 1);
    let size = Size {
        width: 512,
        height: 512,
    };
    if d.create_atlas(h, size, 1).unwrap().is_none() {
        return;
    }
    let a = [AtlasTile { x: 0, y: 0 }];
    d.reset_counters();
    d.hold_completion_at(Some(0));
    for tiles in [&a[..], &[], &a] {
        assert_eq!(
            d.enqueue_atlas_tiles(h, AtlasUpdate::Replace(tiles))
                .unwrap(),
            AtlasEnqueue::Queued
        );
    }
    assert_eq!(
        d.enqueue_atlas_tiles(h, AtlasUpdate::Replace(&[])).unwrap(),
        AtlasEnqueue::Busy
    );
    assert_eq!(
        d.enqueue_atlas_tiles(h, AtlasUpdate::Replace(&a)).unwrap(),
        AtlasEnqueue::Unchanged
    );
    assert_eq!(d.commands_in_flight(), 3);
    let calls = d.counters();
    assert_eq!(
        (
            calls.command_buffers_created,
            calls.command_buffers_committed
        ),
        (3, 3)
    );
    d.fail_next_command_buffer();
    d.hold_completion_at(None);
    assert!(d.set_atlas_tiles(h, &a).is_err());
    assert!(d.lost);
    d.recover_device().unwrap();
    assert!(d.enqueue_atlas_tiles(h, AtlasUpdate::Replace(&a)).is_err());
}

#[test]
fn atlas_evicts_and_zeroes_remapped_tiles() {
    let mut d = device();
    let size = Size {
        width: 512,
        height: 512,
    };
    let h = Handle::new(7, 1);
    let tile = d.create_atlas(h, size, 1).unwrap();
    let write = Frame {
        commands: vec![Command::WriteTexture(
            h,
            Rect {
                x: 0,
                y: 0,
                width: 1,
                height: 1,
            },
            ByteRange {
                offset: 0,
                length: 4,
            },
            4,
            0,
        )],
        bytes: vec![99; 4],
    };
    let a = AtlasTile { x: 0, y: 0 };
    let b = AtlasTile { x: 1, y: 0 };
    if tile.is_none() {
        assert!(!d.raw.supportsFamily(MTLGPUFamily::Apple6) || cfg!(target_env = "sim"));
        return;
    }
    let Object::Texture(t) = &d.resources[&(Kind::Texture as u32, h.index)] else {
        unreachable!()
    };
    assert_eq!(
        t.raw.heap().unwrap().size(),
        2 * d.raw.sparseTileSizeInBytes()
    );
    assert!(d.prepare(write.clone()).is_err());
    d.set_atlas_tiles(h, &[a]).unwrap();
    assert!(d.set_atlas_tiles(h, &[a, b]).is_err());
    commit(&mut d, 1, &write);
    assert_eq!(atlas_pixel(&mut d, h, 2), [99; 4]);
    d.update_atlas_tiles(
        h,
        AtlasUpdate::Delta {
            remove: &[a],
            add: &[a],
        },
    )
    .unwrap();
    assert_eq!(atlas_pixel(&mut d, h, 4), [99; 4]);
    assert!(
        d.update_atlas_tiles(
            h,
            AtlasUpdate::Delta {
                remove: &[],
                add: &[b]
            }
        )
        .is_err()
    );
    d.enqueue_atlas_tiles(
        h,
        AtlasUpdate::Delta {
            remove: &[a],
            add: &[b],
        },
    )
    .unwrap();
    assert!(d.prepare(write).is_err());
    assert!(d.has_pending_work());
    d.enqueue_atlas_tiles(h, AtlasUpdate::Replace(&[a]))
        .unwrap();
    assert_eq!(atlas_pixel(&mut d, h, 3), [0; 4]);
}

fn atlas_pixel(d: &mut MetalDevice, h: Handle<Texture>, id: u64) -> [u8; 4] {
    atlas_bytes(d, h, id)[..4].try_into().unwrap()
}

fn atlas_bytes(d: &mut MetalDevice, h: Handle<Texture>, id: u64) -> Vec<u8> {
    d.submit(
        SubmissionId(id),
        &frame(vec![Command::ReadTexture {
            texture: h,
            into: 0,
        }]),
    );
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
    loop {
        for reply in d.poll() {
            match reply.body {
                ReplyBody::Readback { bytes, .. } => {
                    return bytes;
                }
                ReplyBody::Committed => {}
                other => panic!("{other:?}"),
            }
        }
        assert!(std::time::Instant::now() < deadline);
    }
}

#[cfg(debug_assertions)]
#[test]
fn failed_dense_atlas_clear_loses_the_generation() {
    let mut d = device();
    d.fail_next_command_buffer();
    assert!(
        d.create_atlas(
            Handle::new(1, 1),
            Size {
                width: 64,
                height: 64
            },
            0
        )
        .is_err()
    );
    assert!(d.lost);
}

#[cfg(debug_assertions)]
#[test]
fn atlas_waits_only_for_a_valid_call_and_faults_the_failed_submission() {
    let mut d = device();
    commit(&mut d, 1, &frame(vec![create(0)]));
    d.hold_completion_at(Some(0));
    for id in 2..=4 {
        commit(&mut d, id, &upload(0));
    }
    assert_eq!(d.commands_in_flight(), 3);
    // A command buffer that fails never signals its serial.
    d.flight[0].serial = u64::MAX;
    assert!(d.set_atlas_tiles(Handle::new(9, 1), &[]).is_err());
    assert!(!d.lost, "an unknown atlas must be refused without a wait");

    let size = Size {
        width: 64,
        height: 64,
    };
    d.fail_next_command_buffer();
    assert!(d.create_atlas(Handle::new(1, 1), size, 0).is_err());
    let replies = d.poll();
    let fault = replies
        .iter()
        .find(|r| matches!(r.body, ReplyBody::Fault { .. }));
    assert_eq!(fault.map(|r| r.submission), Some(SubmissionId(2)));
    assert!(d.lost);
}

/// A signaled buffer without its timestamps still holds a slot. The window is
/// short, so the queue is filled many times to meet it.
#[cfg(debug_assertions)]
#[test]
fn measured_atlas_updates_wait_for_a_slot() {
    let mut d = device();
    let h = Handle::new(7, 1);
    let size = Size {
        width: 512,
        height: 512,
    };
    if d.create_atlas(h, size, 1).unwrap().is_none() {
        return;
    }
    d.measure_gpu_elapsed(true);
    let a = [AtlasTile { x: 0, y: 0 }];
    for _ in 0..200 {
        d.hold_completion_at(Some(0));
        for tiles in [&a[..], &[], &a] {
            d.enqueue_atlas_tiles(h, AtlasUpdate::Replace(tiles))
                .unwrap();
        }
        d.hold_completion_at(None);
        d.set_atlas_tiles(h, &[]).unwrap();
        assert_eq!(d.commands_in_flight(), 0);
    }
}

#[test]
fn atlas_dense_fallback_and_stale_handles() {
    let mut d = device();
    let h = Handle::new(3, 1);
    let size = Size {
        width: 64,
        height: 64,
    };
    assert_eq!(d.create_atlas(h, size, 0).unwrap(), None);
    assert_eq!(atlas_pixel(&mut d, h, 0), [0; 4]);
    assert!(d.create_atlas(h, size, 0).is_err());
    assert!(d.set_atlas_tiles(h, &[]).is_err());
    assert!(d.set_atlas_tiles(Handle::new(3, 2), &[]).is_err());
    commit(
        &mut d,
        1,
        &frame(vec![Command::Destroy(Kind::Texture, Handle::new(3, 1))]),
    );
    assert!(d.create_atlas(h, size, 1).is_err());
}

#[allow(dead_code)]
#[path = "../../vulkan/tests/support/device_frames.rs"]
mod device_frames;

#[test]
fn depth_atlas_renders_samples_and_evicts() {
    let mut d = device();
    let mut sample = device_frames::frames()
        .into_iter()
        .find(|case| case.name == "sample Depth32Float Nearest")
        .unwrap()
        .frame;
    let mut depth = None;
    sample.commands.retain(|c| {
        if let Command::CreateTexture(h, desc) = c
            && desc.format == Format::Depth32Float
        {
            depth = Some(*h);
            return false;
        }
        true
    });
    let h = depth.unwrap();
    // Replace the fixture's depth clear with a depth-only triangle at 0.75.
    let clear = sample
        .commands
        .iter()
        .position(|c| matches!(c, Command::BeginRenderPass(_)))
        .unwrap();
    sample.commands.drain(clear..clear + 2);
    let mut draw = modes::frame(SampleCount::One, true, false);
    let end = draw
        .commands
        .iter()
        .position(|c| matches!(c, Command::EndRenderPass))
        .unwrap();
    draw.commands.truncate(end + 1);
    draw.commands.retain_mut(|c| match c {
        Command::CreateTexture(_, desc) => desc.format != Format::Depth32Float,
        Command::CreateTextureView(view, texture) if view.index == 2 => {
            *texture = h;
            true
        }
        _ => true,
    });
    let size = Size {
        width: 512,
        height: 512,
    };
    let predicted = d.depth_atlas_tile_size();
    if !d.raw.supportsFamily(MTLGPUFamily::Apple8) {
        assert_eq!(predicted, None);
    }
    assert_eq!(d.counters().allocations, 0);
    let dense = Handle::new(8, 1);
    assert_eq!(d.create_depth_atlas(dense, size, 0).unwrap(), None);
    assert_eq!(atlas_pixel(&mut d, dense, 0), [0; 4]);
    let tile = objc2::rc::autoreleasepool(|_| d.create_depth_atlas(h, size, 1)).unwrap();
    let Some(tile) = tile else {
        assert!(!d.raw.supportsFamily(MTLGPUFamily::Apple8) || cfg!(target_env = "sim"));
        assert_eq!(predicted, None);
        return;
    };
    assert_eq!(predicted, Some(tile));
    let Object::Texture(t) = &d.resources[&(Kind::Texture as u32, h.index)] else {
        unreachable!()
    };
    assert_eq!(t.raw.heap().unwrap().r#type(), MTLHeapType::Sparse);
    assert_eq!(t.raw.hazardTrackingMode(), MTLHazardTrackingMode::Tracked);
    // The first of the 4×4 samples lands at (64, 64).
    let a = AtlasTile {
        x: 64 / tile.width,
        y: 64 / tile.height,
    };
    d.set_atlas_tiles(h, &[a]).unwrap();
    let copy = |source, target| {
        frame(vec![Command::CopyTexture {
            source,
            target,
            region: Rect {
                x: 0,
                y: 0,
                width: size.width,
                height: size.height,
            },
            x: 0,
            y: 0,
        }])
    };
    assert!(d.prepare(copy(dense, h)).is_err());
    let rec = exact_gpu_bake::rewrite_frames(
        &[draw, sample],
        crate::target(),
        exact_gpu_manifest::MetalMathMode::DefaultFast,
    )
    .unwrap();
    d.register_shaders(rec.metal_variants).unwrap();
    let mut frames = rec.frames.into_iter();
    let draw = frames.next().unwrap();
    let mut sample = frames.next().unwrap();
    let Some(Command::ReadTexture { texture, .. }) = sample.commands.pop() else {
        panic!()
    };
    let render = |d: &mut MetalDevice, id, f: &Frame| {
        d.submit(SubmissionId(id), f);
        let replies = d.poll();
        assert!(
            replies.iter().any(|r| r.body == ReplyBody::Committed),
            "{replies:?}"
        );
    };
    render(&mut d, 1, &draw);
    render(&mut d, 2, &sample);
    assert_eq!(atlas_pixel(&mut d, texture, 3), [191; 4]);
    commit(&mut d, 4, &copy(h, dense));
    let pixels = atlas_bytes(&mut d, dense, 5);
    let offset = (64 * size.width as usize + 64) * 4;
    assert_eq!(
        pixels[offset..offset + 4],
        0.75f32.to_ne_bytes(),
        "{tile:?}"
    );
    assert_eq!(pixels[pixels.len() - 4..], [0; 4]);
    d.set_atlas_tiles(h, &[]).unwrap();
    let last_pass = sample
        .commands
        .iter()
        .rposition(|c| matches!(c, Command::BeginRenderPass(_)))
        .unwrap();
    let resample = frame(sample.commands.split_off(last_pass));
    render(&mut d, 6, &resample);
    assert_eq!(atlas_pixel(&mut d, texture, 7), [0; 4]);
    d.set_atlas_tiles(h, &[a]).unwrap();
    render(&mut d, 8, &resample);
    assert_eq!(atlas_pixel(&mut d, texture, 9), [0; 4]);
}

#[test]
fn registration_makes_a_detached_replay_validate_again() {
    let setup = exact_gpu_ring_fixture::case(1, 15, 0);
    let baked = exact_gpu_bake::rewrite_frames(&[setup], target(), MetalMathMode::DefaultFast);
    let mut device = MetalDevice::new(Capabilities::default()).unwrap();
    let mut stamp = device.replay_state.stamp(device.generation());
    device
        .register_shaders(baked.unwrap().metal_variants)
        .unwrap();
    let mut validations = 0;
    for _ in 0..2 {
        let validate = || {
            validations += 1;
            Ok(())
        };
        stamp
            .check(&device.replay_state, device.generation(), validate)
            .unwrap();
    }
    assert_eq!(validations, 1);
}

mod atlas;
