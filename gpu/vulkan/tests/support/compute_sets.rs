use super::compute_passes::{compute_frame, h};
use super::*;

#[cfg(debug_assertions)]
#[test]
#[ignore = "requires a Vulkan driver"]
fn compute_rebinds_disturbed_sets() {
    let mut d = native(Capabilities::default());
    let (wgsl, shader) = baked_compute();
    d.register(vec![shader.clone()]).unwrap();
    let (mut frame, _) = compute_frame(wgsl, false);
    let commands = &mut frame.commands;
    let end = commands
        .iter()
        .position(|c| matches!(c, Command::EndComputePass))
        .unwrap();
    commands.truncate(end);
    // The fixture's two pipelines have incompatible set 0. Give the first
    // pipeline a second set, and sample mip 0 throughout this single pass.
    let first = commands
        .iter()
        .position(|c| matches!(c, Command::CreatePipelineLayout(..)))
        .unwrap();
    commands.splice(
        first..=first,
        [
            Command::CreateBindGroupLayout(
                h(2),
                vec![BindingLayout {
                    binding: 0,
                    visibility: Stages::Compute,
                    kind: BindingKind::TextureUnfilterable,
                }],
            ),
            Command::CreateBindGroup(
                h(2),
                h(2),
                vec![Binding {
                    binding: 0,
                    resource: BindingResource::Texture(h(2)),
                }],
            ),
            Command::CreatePipelineLayout(h(0), vec![h(0), h(2)]),
        ],
    );
    for cmd in commands.iter_mut() {
        if let Command::CreateBindGroup(id, _, entries) = cmd
            && *id == h(1)
        {
            entries[1].resource = BindingResource::Texture(h(2));
        }
    }
    commands.insert(commands.len() - 1, Command::SetComputeBindGroup(1, h(2)));
    commands.extend([
        Command::SetComputePipeline(h(1)),
        Command::SetComputeBindGroup(0, h(1)),
        Command::DispatchWorkgroups(1, 1, 1),
        Command::SetComputePipeline(h(0)),
        Command::SetComputeBindGroup(0, h(0)),
        Command::DispatchWorkgroups(1, 1, 1),
        Command::DispatchWorkgroups(1, 1, 1),
        Command::EndComputePass,
    ]);
    d.reset_counters();
    replay(&mut d, SubmissionId(1), &rewrite(&frame, &[(wgsl, shader)]));
    // The final repeated dispatch should reuse both sets.
    assert_eq!(d.counters().descriptor_binds, 2 + 1 + 2);
    assert_clean(d, "compute layout switches");
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn compute_storage_aliases_share_one_transition_per_dispatch() {
    use crate::hazards::{Access, Layout};
    let mut d = native(Capabilities::default());
    let (wgsl, shader) = baked_compute();
    d.register(vec![shader.clone()]).unwrap();
    let (mut frame, _) = compute_frame(wgsl, false);
    let commands = &mut frame.commands;
    let end = commands
        .iter()
        .position(|c| matches!(c, Command::CreatePipelineLayout(..)))
        .unwrap();
    commands.truncate(end);
    for cmd in commands.iter_mut() {
        if let Command::CreateMipTexture(_, desc, levels) = cmd {
            desc.size = Size {
                width: 8,
                height: 8,
            };
            *levels = 3;
        }
    }
    let entry = ByteRange {
        offset: frame.bytes.len() as u32,
        length: "write_pair".len() as u32,
    };
    frame.bytes.extend_from_slice(b"write_pair");
    commands.extend([
        Command::CreateBindGroupLayout(
            h(1),
            vec![BindingLayout {
                binding: 0,
                visibility: Stages::Compute,
                kind: BindingKind::StorageTextureWriteR32Float,
            }],
        ),
        Command::CreatePipelineLayout(h(0), vec![h(0), h(1)]),
        Command::CreateComputePipeline(
            h(0),
            ComputePipelineDesc {
                layout: h(0),
                shader: h(0),
                entry,
            },
        ),
    ]);
    // Group 0 writes mip 1 through view 3. Group 1 writes a different
    // texel through view 4 (also mip 1), then switches to mip 2.
    for (id, mip) in [(4, 1), (5, 2)] {
        commands.extend([
            Command::CreateTextureViewMip {
                handle: h(id),
                texture: h(2),
                base_mip: mip,
                mip_count: 1,
            },
            Command::CreateBindGroup(
                h(id),
                h(1),
                vec![Binding {
                    binding: 0,
                    resource: BindingResource::Texture(h(id)),
                }],
            ),
        ]);
    }
    let pass = commands.len();
    commands.extend([
        Command::BeginComputePass(ComputePassDesc {
            reads: vec![h(2)],
            writes: vec![h(3), h(5)],
            pass: 1,
        }),
        Command::SetComputePipeline(h(0)),
        Command::SetComputeBindGroup(0, h(0)),
        Command::SetComputeBindGroup(1, h(4)),
        Command::DispatchWorkgroups(1, 1, 1),
        Command::SetComputeBindGroup(1, h(5)),
        Command::DispatchWorkgroups(1, 1, 1),
        Command::EndComputePass,
    ]);
    let frame = rewrite(&frame, &[(wgsl, shader)]);
    for (read, refusal) in [
        (true, "read/write hazard"),
        (false, "duplicate compute pass write"),
    ] {
        let mut bad = frame.clone();
        let Command::BeginComputePass(desc) = &mut bad.commands[pass] else {
            unreachable!()
        };
        if read {
            desc.reads.push(h(4));
        } else {
            desc.writes.push(h(4));
        }
        let Err(err) = d.check(&bad) else {
            panic!("conflicting declarations accepted")
        };
        assert_eq!(err.command_index, pass as u32);
        assert!(err.reason.contains(refusal), "{err:?}");
    }
    replay(&mut d, SubmissionId(1), &frame);
    let writes = Access::SHADER_STORAGE_WRITE | Access::SHADER_WRITE;
    let sources: Vec<_> =
        d.cx.trace
            .borrow()
            .images
            .iter()
            .filter(|(_, new, _, dst)| *new == Layout::GENERAL && dst.1.intersects(writes))
            .map(|(old, _, src, _)| (*old, src.1.intersects(writes)))
            .collect();
    // Only one initial transition for the aliases; the next dispatch
    // requires a write-after-write dependency and a fresh mip transition.
    assert_eq!(
        sources,
        [
            (Layout::TRANSFER_DST_OPTIMAL, false),
            (Layout::GENERAL, true),
            (Layout::TRANSFER_DST_OPTIMAL, false),
        ]
    );
    assert_clean(d, "simultaneous compute storage aliases");
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn image_atomics_reduce_across_workgroups_and_dispatches() {
    let mut d = native(Capabilities::default());
    if !d.supports_image_atomic32() {
        eprintln!("R32Uint image atomics unavailable");
        return;
    }
    let (wgsl, shader) = baked_atomic();
    d.register(vec![shader.clone()]).unwrap();
    let mut bytes = wgsl.as_bytes().to_vec();
    let source = ByteRange {
        offset: 0,
        length: bytes.len() as u32,
    };
    let kinds = [
        BindingKind::StorageTextureAtomicR32Uint,
        BindingKind::StorageReadWrite,
    ];
    let mut commands = vec![
        Command::CreateTexture(
            h(0),
            TextureDesc {
                size: Size {
                    width: 1,
                    height: 1,
                },
                format: Format::R32Uint,
                usage: TextureUsage::STORAGE_BINDING,
                samples: SampleCount::One,
                layers: 0,
            },
        ),
        Command::CreateTextureView(h(0), h(0)),
        Command::CreateBuffer(
            h(0),
            BufferDesc {
                size: 4,
                usage: BufferUsage::STORAGE | BufferUsage::COPY_SRC,
            },
        ),
        Command::CreateShaderModule(h(0), source, Capabilities::default()),
        Command::CreateBindGroupLayout(
            h(0),
            (0..)
                .zip(kinds)
                .map(|(binding, kind)| BindingLayout {
                    binding,
                    visibility: Stages::Compute,
                    kind,
                })
                .collect(),
        ),
        Command::CreateBindGroup(
            h(0),
            h(0),
            (0..)
                .zip([
                    BindingResource::Texture(h(0)),
                    BindingResource::Buffer(h(0), 0, 4),
                ])
                .map(|(binding, resource)| Binding { binding, resource })
                .collect(),
        ),
        Command::CreatePipelineLayout(h(0), vec![h(0)]),
    ];
    let entries = ["clear", "reduce", "resolve"];
    for (i, name) in (0..).zip(entries) {
        let entry = ByteRange {
            offset: bytes.len() as u32,
            length: name.len() as u32,
        };
        bytes.extend_from_slice(name.as_bytes());
        commands.push(Command::CreateComputePipeline(
            h(i),
            ComputePipelineDesc {
                layout: h(0),
                shader: h(0),
                entry,
            },
        ));
    }
    commands.extend([
        Command::BeginComputePass(ComputePassDesc {
            reads: vec![],
            writes: vec![h(0)],
            pass: 1,
        }),
        Command::SetComputeBindGroup(0, h(0)),
    ]);
    for (i, workgroups) in [(0, 1), (1, 4), (2, 1)] {
        commands.extend([
            Command::SetComputePipeline(h(i)),
            Command::DispatchWorkgroups(workgroups, 1, 1),
        ]);
    }
    commands.extend([
        Command::EndComputePass,
        Command::ReadBuffer {
            buffer: h(0),
            offset: 0,
            size: 4,
            into: 1,
        },
    ]);
    let frame = rewrite(&Frame { commands, bytes }, &[(wgsl, shader)]);
    d.submit(SubmissionId(1), &frame);
    let deadline = Instant::now() + Duration::from_secs(10);
    let reduced = loop {
        let found = d.poll().into_iter().find_map(|reply| match reply.body {
            ReplyBody::BufferReadback { bytes, .. } => Some(bytes),
            ReplyBody::Committed | ReplyBody::PipelineReady(_) => None,
            other => panic!("unexpected reply: {other:?}"),
        });
        if let Some(bytes) = found {
            break bytes;
        }
        assert!(Instant::now() < deadline, "readback timed out");
        std::thread::yield_now();
    };
    // The 256 invocations offer every value from 45 to 300.
    assert_eq!(reduced, 45u32.to_le_bytes());
    assert_clean(d, "image atomics");
}
