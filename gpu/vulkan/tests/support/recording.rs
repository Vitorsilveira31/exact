//! Texture memory reuse, prepared replay, 64-bit atomics, compressed region copies,
//! specialization constants and the shading rate, read back from a driver.
use super::{
    assert_clean, baked_buffer_reduction, baked_constants, baked_positions, baked_reduction,
    baked_texels, native,
};
use crate::{resources::Object, tests::clear, *};
use exact_gpu_device::Command::*;
use exact_gpu_manifest::{ConstantValue, PipelineConstants};

const RED: [u8; 4] = [255, 0, 0, 255];
const WAIT: std::time::Duration = std::time::Duration::from_secs(10);

fn h<K>(index: u32) -> Handle<K> {
    Handle::new(index, 1)
}

/// Every readback of one submission, by its number.
fn reads(replies: Vec<Reply>, id: u64, into: &mut BTreeMap<u64, Vec<u8>>) {
    for reply in replies {
        assert_eq!(reply.submission, SubmissionId(id));
        match reply.body {
            ReplyBody::Readback { id, bytes, .. } | ReplyBody::BufferReadback { id, bytes } => {
                into.insert(id, bytes);
            }
            ReplyBody::Refused(refusal) => panic!("{refusal:?}"),
            ReplyBody::Fault { .. } | ReplyBody::DeviceLost { .. } => panic!("{reply:?}"),
            _ => {}
        }
    }
}

fn submit(device: &mut VulkanDevice, id: u64, frame: &Frame) -> BTreeMap<u64, Vec<u8>> {
    device.submit(SubmissionId(id), frame);
    // A blocking wait would bypass the delayed completion observations.
    let deadline = std::time::Instant::now() + WAIT;
    let mut found = BTreeMap::new();
    loop {
        reads(device.poll(), id, &mut found);
        if device.flight.is_empty() {
            return found;
        }
        assert!(
            std::time::Instant::now() < deadline,
            "submission {id} timed out"
        );
        std::thread::sleep(std::time::Duration::from_micros(100));
    }
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn a_released_texture_lends_cleared_memory_to_the_next_one() {
    let mut device = native(Capabilities::default());
    let mut frame = clear([1., 0., 0., 1.]);
    let CreateTexture(_, desc) = frame.commands[0].clone() else {
        unreachable!()
    };
    let BeginRenderPass(mut pass) = frame.commands[2].clone() else {
        unreachable!()
    };
    pass.colors[0].view = h(1);
    let draw = BeginRenderPass(pass);
    frame.commands.extend([
        Destroy(Kind::TextureView, h(0)),
        Destroy(Kind::Texture, h(0)),
        CreateTexture(h(1), desc.clone()),
        ReadTexture {
            texture: h(1),
            into: 2,
        },
        CreateTexture(h(2), desc.clone()),
        ReadTexture {
            texture: h(2),
            into: 3,
        },
        // A pass is the last use, so that no barrier between transfers orders it.
        CreateTextureView(h(1), h(1)),
        draw,
        EndRenderPass,
        Destroy(Kind::TextureView, h(1)),
        Destroy(Kind::Texture, h(1)),
        CreateTexture(h(3), desc),
        ReadTexture {
            texture: h(3),
            into: 4,
        },
    ]);
    let found = submit(&mut device, 1, &frame);
    assert_eq!(found[&1], RED.repeat(6));
    assert_eq!(found[&2], [0; 24], "reused memory kept the old picture");
    assert_eq!(found[&3], [0; 24]);
    assert_eq!(found[&4], [0; 24]);
    let reused = |index| {
        let Object::Texture(texture) = &device.objects[&(Kind::Texture as u32, index)] else {
            unreachable!()
        };
        texture.raw.allocated().reused
    };
    assert!(reused(3), "the released memory was not reused");
    assert!(!reused(2), "a live texture lent its memory");
    assert_clean(device, "texture memory reuse");
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn a_prepared_frame_replays_under_each_submission_and_validates_no_entry() {
    let mut device = native(Capabilities::default());
    let mut create = clear([1., 0., 0., 1.]);
    let work = Frame {
        commands: create.commands.split_off(2),
        bytes: vec![],
    };
    assert_eq!(
        device.prepare(create.clone()).err().unwrap().command_index,
        0,
        "a template took a creation"
    );
    submit(&mut device, 1, &create);
    #[cfg(debug_assertions)]
    device.reset_counters();
    let mut template = device.prepare(work).unwrap();
    for id in [2, 3, 4] {
        template.replay(SubmissionId(id));
        let mut found = BTreeMap::new();
        let deadline = std::time::Instant::now() + WAIT;
        while found.is_empty() {
            reads(template.poll(), id, &mut found);
            assert!(std::time::Instant::now() < deadline);
        }
        assert_eq!(found[&1], RED.repeat(6));
    }
    let work = template.into_frame();
    #[cfg(debug_assertions)]
    assert_eq!(device.counters().validation_entries, 0);
    device.finish();
    device.lose_device();
    assert!(device.prepare(work).is_err(), "a lost device was prepared");
}

/// The commands that bind `kinds` and `resources` to `entry` and dispatch it `passes` times.
fn dispatch(
    frame: &mut Frame,
    index: u32,
    entry: &[u8],
    bindings: Vec<(BindingKind, BindingResource)>,
    pass: ComputePassDesc,
    passes: usize,
) {
    let name = ByteRange {
        offset: frame.bytes.len() as u32,
        length: entry.len() as u32,
    };
    frame.bytes.extend(entry);
    let (layout, group) = bindings
        .into_iter()
        .zip(0..)
        .map(|((kind, resource), binding)| {
            (
                BindingLayout {
                    binding,
                    visibility: Stages::Compute,
                    kind,
                },
                Binding { binding, resource },
            )
        })
        .unzip();
    frame.commands.extend([
        CreateBindGroupLayout(h(index), layout),
        CreateBindGroup(h(index), h(index), group),
        CreatePipelineLayout(h(index), vec![h(index)]),
        CreateComputePipeline(
            h(index),
            ComputePipelineDesc {
                layout: h(index),
                shader: h(index),
                entry: name,
            },
        ),
    ]);
    for _ in 0..passes {
        frame.commands.extend([
            BeginComputePass(pass.clone()),
            SetComputePipeline(h(index)),
            SetComputeBindGroup(0, h(index)),
            DispatchWorkgroups(1, 1, 1),
            EndComputePass,
        ]);
    }
}

fn texture(format: Format, side: u32, usage: TextureUsage) -> TextureDesc {
    TextureDesc {
        size: Size {
            width: side,
            height: side,
        },
        format,
        usage,
        samples: SampleCount::One,
        layers: 0,
    }
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn image_atomics_keep_the_greatest_key_across_passes() {
    let mut device = native(Capabilities::default());
    if !device.visibility_reduction().supports_image_atomic64() {
        eprintln!("NOT RUN: the driver has no 64-bit image atomics");
        return;
    }
    let (_, shader) = baked_reduction();
    let mut frame = Frame {
        bytes: vec![],
        commands: vec![
            CreateBakedShaderModule(h(0), shader.reflection.key, Capabilities::default()),
            CreateTexture(
                h(0),
                texture(
                    Format::R64Uint,
                    1,
                    TextureUsage::STORAGE_BINDING | TextureUsage::COPY_SRC,
                ),
            ),
            CreateTextureView(h(0), h(0)),
        ],
    };
    device.register(vec![shader]).unwrap();
    dispatch(
        &mut frame,
        0,
        b"reduce",
        vec![(
            BindingKind::StorageTextureAtomicR64Uint,
            BindingResource::Texture(h(0)),
        )],
        ComputePassDesc {
            reads: vec![],
            writes: vec![h(0)],
            pass: 1,
        },
        2,
    );
    frame.commands.push(ReadTexture {
        texture: h(0),
        into: 1,
    });
    let found = submit(&mut device, 1, &frame);
    // Depth 7 wins with the lowest ID, 0.
    assert_eq!(found[&1], (7u64 << 32).to_le_bytes());
    assert_clean(device, "64-bit image atomics");
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn buffer_atomics_keep_the_greatest_key_across_passes() {
    let mut device = native(Capabilities::default());
    if !device.visibility_reduction().supports_buffer_atomic64() {
        eprintln!("NOT RUN: the driver has no 64-bit buffer atomics");
        return;
    }
    let (_, shader) = baked_buffer_reduction();
    let mut frame = Frame {
        bytes: vec![],
        commands: vec![
            CreateBakedShaderModule(h(0), shader.reflection.key, Capabilities::default()),
            CreateBuffer(
                h(0),
                BufferDesc {
                    size: 16,
                    usage: BufferUsage::STORAGE | BufferUsage::COPY_SRC,
                },
            ),
        ],
    };
    device.register(vec![shader]).unwrap();
    dispatch(
        &mut frame,
        0,
        b"reduce",
        vec![(
            BindingKind::StorageReadWrite,
            BindingResource::Buffer(h(0), 0, 16),
        )],
        ComputePassDesc {
            reads: vec![],
            writes: vec![],
            pass: 1,
        },
        2,
    );
    frame.commands.push(ReadBuffer {
        buffer: h(0),
        offset: 0,
        size: 16,
        into: 1,
    });
    let found = submit(&mut device, 1, &frame);
    // Invocations 56 to 63 share depth 7. The first of each parity has the greatest ID.
    assert_eq!(
        found[&1],
        [(7u64 << 32) | 7, (7 << 32) | 6]
            .map(u64::to_le_bytes)
            .concat()
    );
    assert_clean(device, "64-bit buffer atomics");
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn a_block_region_copy_fills_only_its_region_of_a_mip() {
    let mut device = native(Capabilities::default());
    if !device.profile().texture_compression_bc {
        eprintln!("NOT RUN: the driver has no BC formats");
        return;
    }
    drop(device);
    device = native(Capabilities::TEXTURE_COMPRESSION_BC);
    let (_, shader) = baked_texels();
    // Two rows of one BC4 block, 256 bytes apart, after a block that must not be copied.
    let mut bytes = vec![0; 8 + 256 + 8];
    bytes[8..10].fill(255);
    bytes[264..266].fill(255);
    let length = bytes.len() as u32;
    let mut frame = Frame {
        bytes,
        commands: vec![
            CreateBakedShaderModule(h(0), shader.reflection.key, Capabilities::default()),
            CreateBuffer(
                h(0),
                BufferDesc {
                    size: u64::from(length),
                    usage: BufferUsage::COPY_SRC | BufferUsage::COPY_DST,
                },
            ),
            WriteBuffer {
                buffer: h(0),
                offset: 0,
                bytes: ByteRange { offset: 0, length },
            },
            CreateBuffer(
                h(1),
                BufferDesc {
                    size: 256,
                    usage: BufferUsage::STORAGE | BufferUsage::COPY_SRC,
                },
            ),
            CreateMipTexture(
                h(0),
                texture(
                    Format::Bc4RUnorm,
                    16,
                    TextureUsage::TEXTURE_BINDING | TextureUsage::COPY_DST,
                ),
                2,
            ),
            CreateTextureView(h(0), h(0)),
            CopyBlockRegion {
                source: h(0),
                offset: 8,
                bytes_per_row: 256,
                target: h(0),
                region: Rect {
                    x: 4,
                    y: 0,
                    width: 4,
                    height: 8,
                },
                layer: 0,
                mip: 1,
            },
        ],
    };
    device.register(vec![shader]).unwrap();
    dispatch(
        &mut frame,
        0,
        b"texels",
        vec![
            (
                BindingKind::StorageReadWrite,
                BindingResource::Buffer(h(1), 0, 256),
            ),
            (BindingKind::Texture, BindingResource::Texture(h(0))),
        ],
        ComputePassDesc {
            reads: vec![h(0)],
            writes: vec![],
            pass: 1,
        },
        1,
    );
    frame.commands.push(ReadBuffer {
        buffer: h(1),
        offset: 0,
        size: 256,
        into: 1,
    });
    let found = submit(&mut device, 1, &frame);
    let texels: Vec<u32> = found[&1]
        .as_chunks::<4>()
        .0
        .iter()
        .map(|word| u32::from_le_bytes(*word))
        .collect();
    let expected: Vec<u32> = (0..64).map(|i| u32::from(i % 8 >= 4)).collect();
    assert_eq!(texels, expected);
    assert_clean(device, "compressed region copy");
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn each_specialization_computes_with_its_own_constants() {
    let mut device = native(Capabilities::default());
    if !device.profile().shader_f16 {
        eprintln!("NOT RUN: the driver has no 16-bit floats");
        return;
    }
    drop(device);
    device = native(Capabilities::SHADER_F16);
    let (_, shader) = baked_constants();
    // The 16-bit value leaves each later one at an offset that is no multiple of four.
    let all = PipelineConstants::new(&[
        (2, ConstantValue::Bool(true)),
        (3, ConstantValue::F16(0x3e00)),
        (5, ConstantValue::I32(-3)),
        (7, ConstantValue::F32(0.25)),
        (9, ConstantValue::U32(70_000)),
    ])
    .unwrap();
    let one = PipelineConstants::new(&[(9, ConstantValue::U32(6))]).unwrap();
    let defaults = [0, 0.5f32.to_bits(), 1, 2f32.to_bits(), 4];
    let cases = [
        (PipelineConstants::default(), defaults),
        (
            all,
            [
                1,
                1.5f32.to_bits(),
                (-3i32) as u32,
                0.25f32.to_bits(),
                70_000,
            ],
        ),
        (one, [0, 0.5f32.to_bits(), 1, 2f32.to_bits(), 6]),
    ];
    let mut frame = Frame {
        bytes: vec![],
        commands: vec![],
    };
    for (index, (constants, _)) in (0..).zip(&cases) {
        device.specialize(shader.clone(), constants).unwrap();
        frame.commands.extend([
            CreateBakedShaderModule(
                h(index),
                constants.key(shader.reflection.key),
                Capabilities::SHADER_F16,
            ),
            CreateBuffer(
                h(index),
                BufferDesc {
                    size: 20,
                    usage: BufferUsage::STORAGE | BufferUsage::COPY_SRC,
                },
            ),
        ]);
        dispatch(
            &mut frame,
            index,
            b"constants",
            vec![(
                BindingKind::StorageReadWrite,
                BindingResource::Buffer(h(index), 0, 20),
            )],
            ComputePassDesc {
                reads: vec![],
                writes: vec![],
                pass: index,
            },
            1,
        );
        frame.commands.push(ReadBuffer {
            buffer: h(index),
            offset: 0,
            size: 20,
            into: u64::from(index),
        });
    }
    let found = submit(&mut device, 1, &frame);
    for (index, (_, expected)) in (0..).zip(&cases) {
        assert_eq!(found[&index], expected.map(u32::to_le_bytes).concat());
    }
    assert_clean(device, "specialization constants");
}

/// The picture of a pass whose fragments write their own position, 4 by 2 pixels.
fn positions(mut device: VulkanDevice) -> Vec<u8> {
    let (_, shader) = baked_positions();
    let mut frame = clear([0.; 4]);
    frame.bytes = b"coverpositions".to_vec();
    let CreateTexture(_, desc) = &mut frame.commands[0] else {
        unreachable!()
    };
    desc.size.width = 4;
    frame.commands.splice(
        3..3,
        [
            SetPipeline(h(0)),
            Draw(Span { start: 0, end: 3 }, Span { start: 0, end: 1 }),
        ],
    );
    frame.commands.splice(
        2..2,
        [
            CreateBakedShaderModule(h(0), shader.reflection.key, Capabilities::default()),
            CreatePipelineLayout(h(0), vec![]),
            CreateRenderPipeline(
                h(0),
                PipelineDesc {
                    layout: h(0),
                    shader: h(0),
                    vertex_entry: ByteRange {
                        offset: 0,
                        length: 5,
                    },
                    fragment_entry: Some(ByteRange {
                        offset: 5,
                        length: 9,
                    }),
                    vertices: vec![],
                    targets: vec![ColorTarget {
                        format: Format::Rgba8Unorm,
                        blend: None,
                        write_mask: 15,
                    }],
                    depth: None,
                    topology: Topology::TriangleList,
                    strip_index: None,
                    samples: SampleCount::One,
                    cull: Cull::None,
                    front: FrontFace::Ccw,
                },
            ),
        ],
    );
    device.register(vec![shader]).unwrap();
    let found = submit(&mut device, 1, &frame);
    assert_clean(device, "fragment shading rate");
    found[&1].clone()
}

#[test]
#[ignore = "requires a Vulkan driver"]
fn a_coarse_entry_shades_four_pixels_at_once_where_the_driver_can() {
    let open = |entry| {
        let validation = std::env::var_os("EXACT_VULKAN_VALIDATION").is_some();
        let adapter = VulkanAdapter::configured::<crate::presentation_mode::Plain>(
            validation,
            true,
            Capabilities::default(),
            None,
        )
        .unwrap()
        .with_fragment_rate_2x2(entry)
        .unwrap();
        (
            adapter.supports_fragment_rate_2x2(),
            adapter.open().unwrap(),
        )
    };
    let fine: Vec<u8> = (0..8).flat_map(|i| [i % 4, i / 4, 0, 255]).collect();
    let (_, other) = open("other");
    assert_eq!(positions(other), fine);
    let (coarse, device) = open("positions");
    let picture = positions(device);
    if coarse {
        for x in [0, 8] {
            let quad = [x, x + 4, x + 16, x + 20].map(|at| &picture[at..at + 4]);
            assert!(quad.iter().all(|pixel| *pixel == quad[0]), "{picture:?}");
        }
    } else {
        eprintln!("NOT RUN: the driver has no 2x2 rate; the pipeline kept the full rate");
        assert_eq!(picture, fine);
    }
}
