#![cfg(not(exact_baked_shaders))]
use exact_gpu_bake::*;
use exact_gpu_device::*;
use exact_gpu_primitives::*;

#[test]
fn scatter_applies_the_last_block_offset() {
    for (count, dispatches) in [
        (0, 1),
        (128, 1),
        (129, 3),
        (128 * 128, 3),
        (128 * 128 + 1, 5),
    ] {
        let records = Records::words(count);
        for op in [
            Operation::Exclusive,
            Operation::Inclusive,
            Operation::Compact { count_word: count },
        ] {
            assert_eq!(Plan::new(records, op, 0).unwrap().dispatches(), dispatches);
        }
    }
}

#[test]
fn radix_strategy_costs_and_shapes() {
    use RadixStrategy::*;
    for (count, retained, ancestors) in [
        (0, 1, 1),
        (128, 1, 1),
        (129, 3, 3),
        (16_384, 3, 3),
        (16_385, 5, 4),
        (262_144, 5, 4),
        (1_048_576, 5, 4),
        (2_097_153, 7, 5),
    ] {
        let records = Records::words(count);
        let default = Plan::new(records, Operation::RadixSort { bits: 32 }, 0).unwrap();
        assert_eq!(default.kernel(), Kernel::Scan);
        assert_eq!(default.dispatches(), 32 * retained);
        for (strategy, kernel, per_bit) in [
            (Retained, Kernel::Scan, retained),
            (AncestorReads, Kernel::RadixAncestors, ancestors),
            (DirectKeys, Kernel::RadixDirectKeys, retained),
        ] {
            let plan = Plan::radix_sort(records, 32, 0, strategy).unwrap();
            assert_eq!(plan.kernel(), kernel);
            assert_eq!(plan.dispatches(), 32 * per_bit);
            assert_eq!(plan.scratch_bytes(), default.scratch_bytes());
        }
    }
    let words = Records::words(1);
    for strategy in [Retained, AncestorReads, DirectKeys] {
        for bits in [0, 33] {
            assert!(Plan::radix_sort(words, bits, 0, strategy).is_err());
        }
        assert!(Plan::radix_sort(Records { field: 1, ..words }, 1, 0, strategy).is_err());
        assert!(Plan::radix_sort(words, 1, u32::MAX, strategy).is_err());
    }
    assert!(Plan::radix_sort(Records { stride: 2, ..words }, 1, 0, DirectKeys).is_err());
}

#[test]
fn limits_and_aliases() {
    let plan = Plan::new(Records::words(128 * 128 + 1), Operation::Exclusive, 0).unwrap();
    assert_eq!(plan.dispatches(), 5);
    assert_eq!(plan.scratch_bytes(), 4 * (16385 + 129 + 2 + 1));
    assert!(Plan::new(Records::words(u32::MAX), Operation::Inclusive, 0).is_err());
    assert!(Plan::new(Records::words(1 << 31), Operation::RadixSort { bits: 4 }, 0).is_err());
    for (count, expected) in [
        (65535 * 128, (65535, 1)),
        (65535 * 128 + 1, (32768, 2)),
        (65536 * 128 + 1, (32769, 2)),
    ] {
        let plan = Plan::new(Records::words(count), Operation::Inclusive, 0).unwrap();
        let mut frame = Frame {
            commands: vec![],
            bytes: vec![],
        };
        let prepared = plan
            .prepare(
                &mut frame,
                Handle::new(0, 1),
                2,
                Handle::new(0, 1),
                Handle::new(1, 1),
            )
            .unwrap();
        prepared.dispatch(&mut frame);
        let grid = frame.commands.iter().find_map(|c| match c {
            Command::DispatchWorkgroups(x, y, 1) => Some((*x, *y)),
            _ => None,
        });
        assert_eq!(grid, Some(expected));
    }
    assert!(Plan::new(Records::words(2), Operation::Compact { count_word: 1 }, 0).is_err());
    assert!(Plan::new(Records::words(1), Operation::RadixSort { bits: 33 }, 0).is_err());
    let mut frame = Frame {
        commands: vec![],
        bytes: vec![],
    };
    let input = Handle::new(0, 1);
    assert!(
        plan.prepare(&mut frame, Handle::new(0, 1), 2, input, input)
            .is_err()
    );
    assert!(frame.commands.is_empty() && frame.bytes.is_empty());
}

fn validator() -> SpirvValidator {
    SpirvValidator::open(std::env::var_os("EXACT_SPIRV_VAL").unwrap_or_else(|| "spirv-val".into()))
        .unwrap()
}

#[test]
#[ignore = "requires SPIRV-Tools 2025.1"]
fn vulkan_and_metal_bindings() {
    let validator = validator();
    let mut keys = Vec::new();
    for kernel in [
        Kernel::Scan,
        Kernel::RadixAncestors,
        Kernel::RadixDirectKeys,
        Kernel::Tree,
        Kernel::Subgroup,
    ] {
        let key = shader_key(kernel.wgsl()).unwrap();
        assert!(!keys.contains(&key), "duplicate shader for {kernel:?}");
        keys.push(key);
        let metal = translate_metal(kernel.wgsl(), &[]).unwrap();
        assert!(!metal.sources[0].contains("loop_bound"), "{kernel:?}");
        let vk = bake_vulkan(kernel.wgsl(), &[&[]], &validator).unwrap();
        vk.verify().unwrap();
        assert_eq!(metal.reflection, vk.reflection);
        assert_eq!(metal.stages[0].workgroup_size, [128, 1, 1]);
        assert_eq!(metal.reflection.entries[0].bindings.len(), 4);
        assert_eq!(
            exact_gpu_manifest::vulkan::spirv_uses_subgroups(&vk.modules[0]),
            kernel == Kernel::Subgroup
        );
    }
}

#[cfg(any(target_os = "macos", target_os = "linux", target_os = "windows"))]
mod native {
    use super::*;
    use std::time::{Duration, Instant};

    #[cfg(target_os = "macos")]
    fn open(source: &str, caps: Capabilities) -> impl Device {
        let mut device = exact_gpu_metal::MetalDevice::new(caps).unwrap();
        let shader = bake_metal(
            source,
            &[],
            exact_gpu_metal::target(),
            exact_gpu_manifest::MetalMathMode::DefaultFast,
        )
        .unwrap();
        assert_eq!(
            shader.requires_compute_subgroups,
            caps.has(Capability::ComputeSubgroups)
        );
        device.register_shaders(vec![shader]).unwrap();
        device
    }

    #[cfg(any(target_os = "linux", target_os = "windows"))]
    fn open(source: &str, caps: Capabilities) -> impl Device {
        let mut device = exact_gpu_vulkan::VulkanDevice::new(caps).unwrap();
        let shader = bake_vulkan(source, &[&[]], &validator()).unwrap();
        // SAFETY: bake_vulkan just validated these exact words with the pinned validator.
        unsafe { device.register_shaders(vec![shader]) }.unwrap();
        device
    }

    #[test]
    #[cfg_attr(
        any(target_os = "linux", target_os = "windows"),
        ignore = "requires Vulkan and SPIRV-Tools 2025.1"
    )]
    fn portable_table_reads_nonuniform_slots_and_defaults_to_zero() {
        use Command::*;
        let table = TextureTable::new(0, [3, 7, 4, 8, 2]).unwrap();
        let source = table.wgsl()
            + r#"
@group(0) @binding(0) var<storage,read_write> result: array<u32>;
@compute @workgroup_size(6)
fn run(@builtin(local_invocation_index) i: u32) {
    result[i] = u32(round(exact_load_0_3(i, vec2i(0), 0, 0).r * 255.0));
}"#;
        let mut device = open(&source, Capabilities::default());
        let generation = device.generation();
        let h = Handle::new(0, generation);
        let mut frame = Frame {
            commands: vec![],
            bytes: b"run".to_vec(),
        };
        let views = std::array::from_fn(|i| Handle::new(i as u32, generation));
        for (i, view) in views.iter().enumerate() {
            let offset = frame.bytes.len() as u32;
            frame.bytes.extend([i as u8 + 1, 0, 0, 255]);
            let tex = Handle::new(i as u32, generation);
            frame.commands.extend([
                CreateTexture(
                    tex,
                    TextureDesc {
                        size: Size {
                            width: 1,
                            height: 1,
                        },
                        layers: 1,
                        samples: SampleCount::One,
                        format: Format::Rgba8Unorm,
                        usage: TextureUsage::COPY_DST | TextureUsage::TEXTURE_BINDING,
                    },
                ),
                WriteTexture(
                    tex,
                    Rect {
                        x: 0,
                        y: 0,
                        width: 1,
                        height: 1,
                    },
                    ByteRange { offset, length: 4 },
                    4,
                    0,
                ),
                CreateTextureView(*view, tex),
            ]);
        }
        let mut layouts = table.layout(Stages::Compute).to_vec();
        let mut entries = table.bindings(views).to_vec();
        layouts.push(BindingLayout {
            binding: 0,
            kind: BindingKind::StorageReadWrite,
            visibility: Stages::Compute,
        });
        entries.push(Binding {
            binding: 0,
            resource: BindingResource::Buffer(h, 0, 24),
        });
        let shader = Handle::new(0, generation);
        let layout = Handle::new(0, generation);
        let group = Handle::new(0, generation);
        let pipeline = Handle::new(0, generation);
        let pl = Handle::new(0, generation);
        frame.commands.extend([
            CreateBuffer(
                h,
                BufferDesc {
                    size: 24,
                    usage: BufferUsage::STORAGE | BufferUsage::COPY_SRC,
                },
            ),
            CreateBakedShaderModule(
                shader,
                shader_key(&source).unwrap(),
                Capabilities::default(),
            ),
            CreateBindGroupLayout(layout, layouts),
            CreateBindGroup(group, layout, entries),
            CreatePipelineLayout(pl, vec![layout]),
            CreateComputePipeline(
                pipeline,
                ComputePipelineDesc {
                    shader,
                    layout: pl,
                    entry: ByteRange {
                        offset: 0,
                        length: 3,
                    },
                },
            ),
            BeginComputePass(ComputePassDesc {
                pass: 1,
                reads: views.to_vec(),
                writes: vec![],
            }),
            SetComputePipeline(pipeline),
            SetComputeBindGroup(0, group),
            DispatchWorkgroups(1, 1, 1),
            EndComputePass,
            ReadBuffer {
                buffer: h,
                offset: 0,
                size: 24,
                into: 0,
            },
        ]);
        device.submit(SubmissionId(1), &frame);
        await_results(&mut device, vec![Some(vec![1, 2, 3, 4, 5, 0])]);
    }

    fn check(cases: Vec<(Plan, Vec<u32>, Vec<u32>)>, caps: Capabilities) {
        check_at(cases, caps, 0);
    }

    fn check_at(cases: Vec<(Plan, Vec<u32>, Vec<u32>)>, caps: Capabilities, output_word: u32) {
        let source = cases[0].0.kernel().wgsl();
        let mut device = open(source, caps);
        let generation = device.generation();
        let shader = Handle::new(0, generation);
        let mut frame = Frame {
            commands: vec![Command::CreateBakedShaderModule(
                shader,
                shader_key(source).unwrap(),
                caps,
            )],
            bytes: vec![],
        };
        let mut expected = vec![];
        for (n, (plan, data, result)) in cases.into_iter().enumerate() {
            assert_eq!(plan.kernel().wgsl(), source);
            assert_eq!(plan.kernel().requires(), caps);
            let first = n as u32 * 512;
            let input = Handle::new(first, generation);
            let output = Handle::new(first + 1, generation);
            let offset = frame.bytes.len() as u32;
            frame
                .bytes
                .extend(data.iter().flat_map(|x| x.to_le_bytes()));
            frame.commands.extend([
                Command::CreateBuffer(
                    input,
                    BufferDesc {
                        size: plan.input_bytes(),
                        usage: BufferUsage::STORAGE | BufferUsage::COPY_DST,
                    },
                ),
                Command::CreateBuffer(
                    output,
                    BufferDesc {
                        size: plan.output_bytes(),
                        usage: BufferUsage::STORAGE | BufferUsage::COPY_SRC,
                    },
                ),
                Command::WriteBuffer {
                    buffer: input,
                    offset: 0,
                    bytes: ByteRange {
                        offset,
                        length: data.len() as u32 * 4,
                    },
                },
            ]);
            let prepared = plan
                .prepare(&mut frame, shader, first + 2, input, output)
                .unwrap();
            frame
                .commands
                .push(Command::BeginComputePass(ComputePassDesc {
                    reads: vec![],
                    writes: vec![],
                    pass: n as u32,
                }));
            prepared.dispatch(&mut frame);
            frame.commands.extend([
                Command::EndComputePass,
                Command::ReadBuffer {
                    buffer: output,
                    offset: u64::from(output_word) * 4,
                    size: result.len() as u64 * 4,
                    into: n as u64,
                },
            ]);
            expected.push(Some(result));
        }
        device.submit(SubmissionId(1), &frame);
        await_results(&mut device, expected);
    }

    fn await_results(device: &mut impl Device, mut expected: Vec<Option<Vec<u32>>>) {
        let deadline = Instant::now() + Duration::from_secs(15);
        let mut committed = false;
        while !committed || expected.iter().any(Option::is_some) {
            for reply in device.poll() {
                match reply.body {
                    ReplyBody::Committed => committed = true,
                    ReplyBody::BufferReadback { id, bytes } => {
                        let want = expected[id as usize].take().unwrap();
                        assert_eq!(bytes.len(), want.len() * 4);
                        for (i, (word, value)) in
                            bytes.as_chunks::<4>().0.iter().zip(want).enumerate()
                        {
                            assert_eq!(u32::from_le_bytes(*word), value, "case {id} word {i}");
                        }
                    }
                    other => panic!("{other:?}"),
                }
            }
            assert!(Instant::now() < deadline, "readback timed out");
            std::thread::yield_now();
        }
    }

    #[test]
    #[cfg_attr(
        any(target_os = "linux", target_os = "windows"),
        ignore = "requires Vulkan and SPIRV-Tools 2025.1"
    )]
    fn prefixes_and_stable_records() {
        let mut cases = vec![];
        for (count, op) in [
            (1, Operation::Exclusive),
            (128, Operation::Inclusive),
            (129, Operation::Exclusive),
            (16385, Operation::Inclusive),
        ] {
            let data: Vec<_> = (0..count).map(|i| u32::MAX - i).collect();
            let mut sum = 0u32;
            let result = data
                .iter()
                .map(|&x| {
                    let old = sum;
                    sum = sum.wrapping_add(x);
                    if matches!(op, Operation::Inclusive) {
                        sum
                    } else {
                        old
                    }
                })
                .collect();
            cases.push((
                Plan::new(Records::words(count), op, 0).unwrap(),
                data,
                result,
            ));
        }
        for count in [0, 1, 127, 128, 257] {
            let records = Records {
                start: 1,
                stride: 2,
                field: 1,
                count,
            };
            let mut data = vec![123];
            let mut result = vec![0];
            for i in 0..count {
                let pair = [i, i % 3];
                data.extend(pair);
                if pair[1] != 0 {
                    result[0] += 1;
                    result.extend(pair);
                }
            }
            cases.push((
                Plan::new(records, Operation::Compact { count_word: 0 }, 1).unwrap(),
                data,
                result,
            ));
        }
        check(cases, Capabilities(0));
    }

    #[test]
    #[cfg_attr(
        any(target_os = "linux", target_os = "windows"),
        ignore = "requires Vulkan and SPIRV-Tools 2025.1"
    )]
    fn stable_radix_partitions() {
        use RadixStrategy::*;
        for strategy in [Retained, AncestorReads, DirectKeys] {
            let mut cases = vec![];
            for (bits, count) in [
                (1, 389),
                (5, 389),
                (32, 389),
                (5, 77),
                (7, 127),
                (32, 128),
                (9, 129),
                (13, 16_385),
            ]
            .into_iter()
            .chain((strategy == AncestorReads).then_some((1, 2_097_153)))
            {
                let keys: Vec<_> = (0..count)
                    .map(|i: u32| i.wrapping_mul(0x9e3779b9))
                    .collect();
                let mask = u32::MAX >> (32 - bits);
                let words = Records {
                    start: 1,
                    ..Records::words(count)
                };
                let mut input = vec![123];
                input.extend(&keys);
                let mut sorted = keys;
                sorted.sort_by_key(|key| key & mask);
                cases.push((
                    Plan::radix_sort(words, bits, 2, strategy).unwrap(),
                    input,
                    sorted,
                ));

                if strategy != DirectKeys && count <= 16_385 {
                    let records = Records {
                        stride: 2,
                        field: 1,
                        ..words
                    };
                    let mut pairs: Vec<_> = (0..count)
                        .map(|i| [i, (i % 19).wrapping_mul(0x9e3779b9)])
                        .collect();
                    let mut input = vec![123];
                    input.extend(pairs.iter().flatten());
                    pairs.sort_by_key(|pair| pair[1] & mask);
                    let plan = Plan::radix_sort(records, bits, 2, strategy).unwrap();
                    cases.push((plan, input, pairs.into_iter().flatten().collect()));
                }
            }
            check_at(cases, Capabilities(0), 2);
        }
    }

    #[test]
    #[cfg_attr(
        any(target_os = "linux", target_os = "windows"),
        ignore = "requires Vulkan and SPIRV-Tools 2025.1"
    )]
    fn reduction_across_rows_with_one_padded_group() {
        let count = 65_536 * 128 + 1;
        let granted = Capabilities::default();
        let plan = Plan::new(
            Records::words(count),
            Operation::Reduce {
                reduction: Reduction::Sum,
                granted,
            },
            0,
        )
        .unwrap();
        let mut input = vec![0; count as usize];
        input[0] = 1;
        input[32769 * 128] = 3;
        *input.last_mut().unwrap() = 7;
        check(vec![(plan, input, vec![11])], granted);
    }

    #[test]
    #[cfg_attr(
        any(target_os = "linux", target_os = "windows"),
        ignore = "requires Vulkan and SPIRV-Tools 2025.1"
    )]
    fn reductions_with_and_without_subgroups() {
        for granted in [Capabilities(0), Capabilities::COMPUTE_SUBGROUPS] {
            let mut cases = vec![];
            for count in [0, 127, 16385] {
                let records = Records {
                    start: 1,
                    stride: 2,
                    field: 1,
                    count,
                };
                let values: Vec<_> = (0..count)
                    .map(|i| (i + 1).wrapping_mul(0x9e3779b9))
                    .collect();
                let mut input = vec![0];
                for &value in &values {
                    input.extend([0, value]);
                }
                for (reduction, result) in [
                    (
                        Reduction::Sum,
                        values.iter().copied().fold(0u32, u32::wrapping_add),
                    ),
                    (
                        Reduction::Min,
                        values.iter().copied().min().unwrap_or(u32::MAX),
                    ),
                    (Reduction::Max, values.iter().copied().max().unwrap_or(0)),
                ] {
                    let plan =
                        Plan::new(records, Operation::Reduce { reduction, granted }, 0).unwrap();
                    cases.push((plan, input.clone(), vec![result]));
                }
            }
            check(cases, granted);
        }
    }
}

#[test]
fn replay_and_retire_bindings_across_frames() {
    let plan = Plan::new(Records::words(257), Operation::RadixSort { bits: 32 }, 0).unwrap();
    let mut table = ResourceTable::new(1, Capabilities(0));
    let input = Handle::new(0, 1);
    let output = Handle::new(1, 1);
    let shader = Handle::new(0, 1);
    let bytes = plan.kernel().wgsl().as_bytes().to_vec();
    let mut setup = Frame {
        commands: vec![
            Command::CreateShaderModule(
                shader,
                ByteRange {
                    offset: 0,
                    length: bytes.len() as u32,
                },
                plan.kernel().requires(),
            ),
            Command::CreateBuffer(
                input,
                BufferDesc {
                    size: plan.input_bytes(),
                    usage: BufferUsage::STORAGE,
                },
            ),
            Command::CreateBuffer(
                output,
                BufferDesc {
                    size: plan.output_bytes(),
                    usage: BufferUsage::STORAGE,
                },
            ),
        ],
        bytes,
    };
    let prepared = plan.prepare(&mut setup, shader, 2, input, output).unwrap();
    table.commit(validate(&setup, &table).unwrap());
    let mut run = Frame {
        commands: vec![Command::BeginComputePass(ComputePassDesc {
            reads: vec![],
            writes: vec![],
            pass: 0,
        })],
        bytes: vec![],
    };
    prepared.dispatch(&mut run);
    run.commands.push(Command::EndComputePass);
    for _ in 0..2 {
        table.commit(validate(&run, &table).unwrap());
    }
    let mut retire = Frame {
        commands: vec![],
        bytes: vec![],
    };
    prepared.destroy(&mut retire);
    table.commit(validate(&retire, &table).unwrap());
    assert!(validate(&run, &table).is_err());
    let mut replacement = Frame {
        commands: vec![],
        bytes: vec![],
    };
    plan.prepare(&mut replacement, shader, 512, input, output)
        .unwrap();
    validate(&replacement, &table).unwrap();
}
