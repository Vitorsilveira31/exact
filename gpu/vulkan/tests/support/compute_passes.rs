//! Compute passes on a live driver: timestamps, storage barriers and readback.
use super::*;

/// Live-driver parity and hardware verification for LLP 1232.001 (`TimestampQueries`,
/// `TransientAttachments`) and LLP 1232.002 (compute passes, RW storage buffers, mip views,
/// storage texture writes, indirect compute dispatch, and `ReadBuffer`).
#[test]
#[ignore = "requires a Vulkan driver"]
fn compute_timestamps_and_transient_attachments_on_vulkan() {
    let probe = native(Capabilities::default());
    let profile = probe.profile();
    let mut caps = Capabilities::default();
    if profile.timestamp_queries {
        caps = caps | Capabilities::TIMESTAMP_QUERIES;
    }
    if profile.transient_attachments {
        caps = caps | Capabilities::TRANSIENT_ATTACHMENTS;
    }
    drop(probe);

    let mut vk = native(caps);
    let mut wgpu = oracle(caps);
    same_adapter(&vk, &wgpu);

    let (wgsl, shader) = baked_compute();
    wgpu.register_shaders(vec![source(wgsl, &shader)]).unwrap();
    vk.register(vec![shader.clone()]).unwrap();

    let (frame, buf_size) = compute_frame(wgsl, profile.transient_attachments);
    let vk_frame = rewrite(&frame, &[(wgsl, shader)]);
    let collect = |dev: &mut dyn Device, f: &Frame| {
        let began = Instant::now();
        dev.submit(SubmissionId(1), f);
        let deadline = Instant::now() + Duration::from_secs(10);
        let mut committed = false;
        let mut readback = None;
        let mut times = BTreeMap::new();
        while !committed || readback.is_none() || (profile.timestamp_queries && times.len() < 3) {
            for reply in dev.poll() {
                assert_eq!((reply.submission, reply.generation), (SubmissionId(1), 1));
                match reply.body {
                    ReplyBody::Committed => committed = true,
                    ReplyBody::BufferReadback { id: 42, bytes } => readback = Some(bytes),
                    ReplyBody::PassTime { pass, nanos } => {
                        times.insert(pass, nanos);
                    }
                    ReplyBody::PipelineReady(_)
                    | ReplyBody::Presentation(exact_gpu_device::Presentation::NotReported) => {}
                    other => panic!("unexpected reply: {other:?}"),
                }
            }
            assert!(Instant::now() < deadline, "timed out waiting for replies");
            std::thread::sleep(Duration::from_micros(100));
        }
        (began.elapsed(), readback.unwrap(), times)
    };

    let (vk_wall, vk_bytes, vk_times) = collect(&mut vk, &vk_frame);
    let (wgpu_wall, wgpu_bytes, wgpu_times) = collect(&mut wgpu, &frame);
    eprintln!(
        "1232 hardware check: transient={} timestamps={} (valid_bits={}) vk_wall={:?} wgpu_wall={:?} vk_pass_ns={:?} wgpu_pass_ns={:?}",
        profile.transient_attachments,
        profile.timestamp_queries,
        profile.timestamp_valid_bits,
        vk_wall,
        wgpu_wall,
        vk_times,
        wgpu_times,
    );

    assert_eq!(vk_bytes.len(), buf_size as usize);
    assert_eq!(
        vk_bytes, wgpu_bytes,
        "Vulkan and wgpu compute outputs must match bit-for-bit"
    );
    let vals: Vec<u32> = vk_bytes[..20]
        .as_chunks::<4>()
        .0
        .iter()
        .map(|word| u32::from_le_bytes(*word))
        .collect();
    assert_eq!(&vals[..4], &[30, 61, 92, 123], "RW storage buffer math");
    assert_eq!(
        vals[4],
        0.3_f32.to_bits(),
        "mip0 -> mip1 storage texture min + cross-pass mip1 read"
    );

    if profile.timestamp_queries {
        for pass in [7u32, 11, 12] {
            let ns = vk_times.get(&pass).copied().flatten();
            assert!(
                ns.is_some(),
                "Vulkan pass {pass} missing GPU timestamp: {vk_times:?}"
            );
        }
        assert!(
            vk_times[&11].unwrap() > 0,
            "Vulkan 256-workgroup compute pass timestamp should be > 0 ns: {vk_times:?}"
        );
    }
    assert_clean(vk, "compute timestamps and transient attachments");
}

pub(super) fn h<K>(i: u32) -> Handle<K> {
    Handle::new(i, 1)
}

pub(super) fn compute_frame(wgsl: &str, transient: bool) -> (Frame, u64) {
    let push = |buf: &mut Vec<u8>, data: &[u8]| {
        let offset = buf.len() as u32;
        buf.extend_from_slice(data);
        ByteRange {
            offset,
            length: data.len() as u32,
        }
    };

    let elem_count: u64 = 256 * 64;
    let buf_size: u64 = elem_count * 4;
    let mut bytes = Vec::new();
    let wgsl_range = push(&mut bytes, wgsl.as_bytes());
    let main_entry = push(&mut bytes, b"main");
    let read_entry = push(&mut bytes, b"read_mip1");
    let init_u32: Vec<u8> = [10u32, 20, 30, 40]
        .iter()
        .flat_map(|v| v.to_le_bytes())
        .collect();
    let init_buf_range = push(&mut bytes, &init_u32);
    let init_f32: Vec<u8> = [0.8_f32, 0.3, 0.9, 0.5]
        .iter()
        .flat_map(|v| v.to_le_bytes())
        .collect();
    let init_tex_range = push(&mut bytes, &init_f32);
    let indirect_args: Vec<u8> = [1u32, 1, 1].iter().flat_map(|v| v.to_le_bytes()).collect();
    let indirect_range = push(&mut bytes, &indirect_args);

    let depth_usage = if transient {
        TextureUsage::RENDER_ATTACHMENT | TextureUsage::TRANSIENT
    } else {
        TextureUsage::RENDER_ATTACHMENT
    };
    let frame = Frame {
        commands: vec![
            Command::CreateTexture(
                h(0),
                TextureDesc {
                    size: Size {
                        width: 64,
                        height: 64,
                    },
                    format: Format::Rgba8Unorm,
                    usage: TextureUsage::RENDER_ATTACHMENT | TextureUsage::COPY_SRC,
                    samples: SampleCount::One,
                    layers: 0,
                },
            ),
            Command::CreateTextureView(h(0), h(0)),
            Command::CreateTexture(
                h(1),
                TextureDesc {
                    size: Size {
                        width: 64,
                        height: 64,
                    },
                    format: Format::Depth32Float,
                    usage: depth_usage,
                    samples: SampleCount::One,
                    layers: 0,
                },
            ),
            Command::CreateTextureView(h(1), h(1)),
            Command::CreateBuffer(
                h(0),
                BufferDesc {
                    size: buf_size,
                    usage: BufferUsage::STORAGE | BufferUsage::COPY_DST | BufferUsage::COPY_SRC,
                },
            ),
            Command::WriteBuffer {
                buffer: h(0),
                offset: 0,
                bytes: init_buf_range,
            },
            Command::CreateBuffer(
                h(1),
                BufferDesc {
                    size: 12,
                    usage: BufferUsage::INDIRECT | BufferUsage::COPY_DST,
                },
            ),
            Command::WriteBuffer {
                buffer: h(1),
                offset: 0,
                bytes: indirect_range,
            },
            Command::CreateMipTexture(
                h(2),
                TextureDesc {
                    size: Size {
                        width: 2,
                        height: 2,
                    },
                    format: Format::R32Float,
                    usage: TextureUsage::COPY_DST
                        | TextureUsage::TEXTURE_BINDING
                        | TextureUsage::STORAGE_BINDING,
                    samples: SampleCount::One,
                    layers: 0,
                },
                2,
            ),
            Command::WriteTextureMip(
                h(2),
                Rect {
                    x: 0,
                    y: 0,
                    width: 2,
                    height: 2,
                },
                init_tex_range,
                8,
                0,
                0,
            ),
            Command::CreateTextureViewMip {
                handle: h(2),
                texture: h(2),
                base_mip: 0,
                mip_count: 1,
            },
            Command::CreateTextureViewMip {
                handle: h(3),
                texture: h(2),
                base_mip: 1,
                mip_count: 1,
            },
            Command::CreateShaderModule(h(0), wgsl_range, Capabilities::default()),
            Command::CreateBindGroupLayout(
                h(0),
                vec![
                    BindingLayout {
                        binding: 0,
                        visibility: Stages::Compute,
                        kind: BindingKind::StorageReadWrite,
                    },
                    BindingLayout {
                        binding: 1,
                        visibility: Stages::Compute,
                        kind: BindingKind::TextureUnfilterable,
                    },
                    BindingLayout {
                        binding: 2,
                        visibility: Stages::Compute,
                        kind: BindingKind::StorageTextureWriteR32Float,
                    },
                ],
            ),
            Command::CreateBindGroup(
                h(0),
                h(0),
                vec![
                    Binding {
                        binding: 0,
                        resource: BindingResource::Buffer(h(0), 0, buf_size),
                    },
                    Binding {
                        binding: 1,
                        resource: BindingResource::Texture(h(2)),
                    },
                    Binding {
                        binding: 2,
                        resource: BindingResource::Texture(h(3)),
                    },
                ],
            ),
            Command::CreatePipelineLayout(h(0), vec![h(0)]),
            Command::CreateComputePipeline(
                h(0),
                ComputePipelineDesc {
                    layout: h(0),
                    shader: h(0),
                    entry: main_entry,
                },
            ),
            Command::CreateBindGroupLayout(
                h(1),
                vec![
                    BindingLayout {
                        binding: 0,
                        visibility: Stages::Compute,
                        kind: BindingKind::StorageReadWrite,
                    },
                    BindingLayout {
                        binding: 1,
                        visibility: Stages::Compute,
                        kind: BindingKind::TextureUnfilterable,
                    },
                ],
            ),
            Command::CreateBindGroup(
                h(1),
                h(1),
                vec![
                    Binding {
                        binding: 0,
                        resource: BindingResource::Buffer(h(0), 0, buf_size),
                    },
                    Binding {
                        binding: 1,
                        resource: BindingResource::Texture(h(3)),
                    },
                ],
            ),
            Command::CreatePipelineLayout(h(1), vec![h(1)]),
            Command::CreateComputePipeline(
                h(1),
                ComputePipelineDesc {
                    layout: h(1),
                    shader: h(0),
                    entry: read_entry,
                },
            ),
            Command::BeginRenderPass(PassDesc {
                colors: vec![ColorAttachment {
                    view: h(0),
                    resolve: None,
                    load: ColorLoad::Clear([
                        Scalar::new(0.25),
                        Scalar::new(0.5),
                        Scalar::new(0.75),
                        Scalar::new(1.0),
                    ]),
                    store: Store::Store,
                }],
                depth: Some(DepthAttachment {
                    view: h(1),
                    load: DepthLoad::Clear(Scalar::new(1.0)),
                    store: Store::Discard,
                }),
                reads: vec![],
                pass: 7,
            }),
            Command::EndRenderPass,
            Command::BeginComputePass(ComputePassDesc {
                reads: vec![h(2)],
                writes: vec![h(3)],
                pass: 11,
            }),
            Command::SetComputePipeline(h(0)),
            Command::SetComputeBindGroup(0, h(0)),
            Command::DispatchWorkgroups(256, 1, 1),
            Command::EndComputePass,
            Command::BeginComputePass(ComputePassDesc {
                reads: vec![h(3)],
                writes: vec![],
                pass: 12,
            }),
            Command::SetComputePipeline(h(1)),
            Command::SetComputeBindGroup(0, h(1)),
            Command::DispatchWorkgroupsIndirect(h(1), 0),
            Command::EndComputePass,
            Command::ReadBuffer {
                buffer: h(0),
                offset: 0,
                size: buf_size,
                into: 42,
            },
        ],
        bytes,
    };
    (frame, buf_size)
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn compute_storage_barriers_follow_dispatches() {
    use crate::hazards::{Access, Layout};
    let mut d = native(Capabilities::default());
    let (wgsl, shader) = baked_compute();
    d.register(vec![shader.clone()]).unwrap();
    let (mut frame, _) = compute_frame(wgsl, false);
    let first_pass = |c: &Command| matches!(c, Command::BeginRenderPass(_));
    frame
        .commands
        .truncate(frame.commands.iter().position(first_pass).unwrap());
    // Keep the fixture's sampled mip 0. Write mip 1, then mip 2, then
    // mip 1 through a distinct view using an indirect dispatch.
    for c in &mut frame.commands {
        if let Command::CreateMipTexture(_, desc, levels) = c {
            desc.size = Size {
                width: 4,
                height: 4,
            };
            *levels = 3;
        }
    }
    let mut bindings = frame
        .commands
        .iter()
        .find_map(|c| match c {
            Command::CreateBindGroup(group, _, entries) if *group == h(0) => Some(entries.clone()),
            _ => None,
        })
        .unwrap();
    for (id, mip) in [(4, 2), (5, 1)] {
        bindings[2].resource = BindingResource::Texture(h(id));
        frame.commands.extend([
            Command::CreateTextureViewMip {
                handle: h(id),
                texture: h(2),
                base_mip: mip,
                mip_count: 1,
            },
            Command::CreateBindGroup(h(id), h(0), bindings.clone()),
        ]);
    }
    frame.commands.extend([
        Command::BeginComputePass(ComputePassDesc {
            reads: vec![],
            writes: vec![h(3)],
            pass: 1,
        }),
        Command::EndComputePass,
        Command::BeginComputePass(ComputePassDesc {
            reads: vec![h(2)],
            writes: vec![h(3), h(4)],
            pass: 2,
        }),
        Command::SetComputePipeline(h(0)),
        Command::SetComputeBindGroup(0, h(0)),
        Command::DispatchWorkgroups(1, 1, 1),
        Command::SetComputeBindGroup(0, h(4)),
        Command::DispatchWorkgroups(1, 1, 1),
        Command::SetComputeBindGroup(0, h(5)),
        Command::DispatchWorkgroupsIndirect(h(1), 0),
        Command::EndComputePass,
    ]);
    replay(&mut d, SubmissionId(1), &rewrite(&frame, &[(wgsl, shader)]));
    let writes = Access::SHADER_STORAGE_WRITE | Access::SHADER_WRITE;
    let sources: Vec<_> =
        d.cx.trace
            .borrow()
            .images
            .iter()
            .filter(|(_, new, _, dst)| *new == Layout::GENERAL && dst.1.intersects(writes))
            .map(|(old, _, src, _)| (*old, src.1.intersects(writes)))
            .collect();
    assert_eq!(
        sources,
        [
            (Layout::TRANSFER_DST_OPTIMAL, false),
            (Layout::TRANSFER_DST_OPTIMAL, false),
            (Layout::GENERAL, true),
        ]
    );
    assert_clean(d, "compute storage barriers");
}
