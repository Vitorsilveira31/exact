//! Nonnegative float bits preserve ordering for integer min reductions.
#![cfg(not(exact_baked_shaders))]

const SOURCE: &str = r#"
@group(0) @binding(0) var depth: texture_storage_2d<r32uint,atomic>;
@group(0) @binding(1) var<storage,read_write> samples: array<u32>;

@group(0) @binding(2) var marker: texture_storage_2d<r32uint,write>;

@compute @workgroup_size(8)
fn reduce(@builtin(local_invocation_index) i: u32) {
    if i == 0u {
        textureStore(marker, vec2i(1, 0), vec4u(bitcast<u32>(0.5)));
    }
    textureAtomicMin(depth, vec2i(0), bitcast<u32>(f32(8u - i) * 0.125));
}
@compute @workgroup_size(1)
fn resolve() {
    samples[0] = textureLoad(depth, vec2i(0)).x;
    samples[1] = textureLoad(depth, vec2i(1, 0)).x;
    samples[2] = textureLoad(depth, vec2i(i32(textureDimensions(depth).x) - 1, 0)).x;
}"#;

fn bake() -> exact_gpu_manifest::vulkan::BakedVulkanShader {
    let validator = exact_gpu_bake::SpirvValidator::open(
        std::env::var_os("EXACT_SPIRV_VAL").unwrap_or_else(|| "spirv-val".into()),
    )
    .unwrap();
    exact_gpu_bake::bake_vulkan(SOURCE, &[&[]], &validator).unwrap()
}

#[test]
#[ignore = "requires SPIRV-Tools 2025.1"]
fn reduction_bakes() {
    assert_eq!(bake().reflection.entries.len(), 2);
}

#[cfg(any(target_os = "windows", target_os = "linux"))]
mod native {
    use exact_gpu_device::*;
    use exact_gpu_vulkan::VulkanDevice;
    use std::time::{Duration, Instant};

    fn h<T>(index: u32) -> Handle<T> {
        Handle::new(index, 1)
    }

    fn check_samples(device: &mut VulkanDevice, id: u64, expected: [f32; 3]) {
        let until = Instant::now() + Duration::from_secs(15);
        let (mut committed, mut read) = (false, false);
        while !committed || !read {
            for r in device.poll() {
                assert_eq!(r.submission, SubmissionId(id));
                match r.body {
                    ReplyBody::Committed => committed = true,
                    ReplyBody::BufferReadback { bytes, .. } => {
                        assert_eq!(
                            bytes.as_slice(),
                            expected.map(f32::to_le_bytes).as_flattened()
                        );
                        read = true;
                    }
                    other => panic!("{other:?}"),
                }
            }
            assert!(Instant::now() < until);
            std::thread::yield_now();
        }
    }

    #[test]
    #[ignore = "requires Vulkan and SPIRV-Tools 2025.1"]
    fn atomic_depth_and_recycled_tiles() {
        use Command::*;
        let shader = super::bake();
        let key = shader.reflection.key;
        let strict = std::env::var("EXACT_VULKAN_REQUIRE_SPARSE").as_deref() == Ok("1");
        let mut d = if std::env::var_os("EXACT_VULKAN_VALIDATION").is_some() {
            VulkanDevice::with_validation(Capabilities::default())
        } else {
            VulkanDevice::new(Capabilities::default())
        }
        .unwrap();
        if !d.supports_image_atomic32() {
            assert!(!strict, "required R32Uint image atomics unavailable");
            eprintln!("R32Uint image atomics unavailable");
            let messages = d.close_with_validation_messages().unwrap();
            assert!(messages.is_empty(), "{}", messages.join("\n"));
            return;
        }
        // SAFETY: The pinned validator checked the exact words produced above.
        unsafe { d.register_shaders(vec![shader]) }.unwrap();
        let usage = TextureUsage::STORAGE_BINDING | TextureUsage::TEXTURE_BINDING;
        let tile = d.atlas_tile_size(Format::R32Uint, usage).unwrap_or(Size {
            width: 128,
            height: 128,
        });
        let size = Size {
            width: tile.width * 4,
            height: tile.height * 4,
        };
        let desc = AtlasDesc {
            texture: TextureDesc {
                format: Format::R32Uint,
                usage,
                ..atlas_texture(size)
            },
            init: AtlasInit::Word(1.0f32.to_bits()),
        };
        let backing = d.create_texture_atlas(h(0), desc, 1).unwrap();
        eprintln!("atomic depth backing {backing:?}");
        let a = AtlasTile { x: 0, y: 0 };
        let b = AtlasTile { x: 3, y: 0 };
        let sparse = backing.tile_size().is_some();
        assert!(
            !strict || sparse,
            "required sparse atomic R32Uint backing: {backing:?}"
        );
        if sparse {
            d.set_atlas_tiles(h(0), &[a]).unwrap();
        }
        // Exercise shader writes into a sparse buffer independently of image support.
        let mut samples = BufferDesc {
            size: 12,
            usage: BufferUsage::STORAGE | BufferUsage::COPY_SRC,
        };
        if let Some(stride) = d.sparse_buffer_page_size(&samples).unwrap() {
            samples.size = stride * 2;
            assert_eq!(
                d.create_sparse_buffer(h(0), samples, 1).unwrap(),
                Some(stride)
            );
            let range = 0..1;
            d.enqueue_buffer_pages(
                h(0),
                exact_gpu_vulkan::BufferPageUpdate::Replace(std::slice::from_ref(&range)),
            )
            .unwrap();
        } else {
            assert!(!strict, "required sparse readback buffer unavailable");
            assert_eq!(d.create_sparse_buffer(h(0), samples, 0).unwrap(), None);
        }
        let mut commands = vec![
            CreateTextureView(h(0), h(0)),
            CreateBakedShaderModule(h(0), key, Capabilities::default()),
            CreateBindGroupLayout(
                h(0),
                vec![
                    BindingLayout {
                        binding: 0,
                        kind: BindingKind::StorageTextureAtomicR32Uint,
                        visibility: Stages::Compute,
                    },
                    BindingLayout {
                        binding: 1,
                        kind: BindingKind::StorageReadWrite,
                        visibility: Stages::Compute,
                    },
                    BindingLayout {
                        binding: 2,
                        kind: BindingKind::StorageTextureWriteR32Uint,
                        visibility: Stages::Compute,
                    },
                ],
            ),
            CreatePipelineLayout(h(0), vec![h(0)]),
        ];
        // The first storage alias determines the transition. Exercise both
        // orders with the same mip and disjoint texels in each dispatch.
        let mut entries = vec![
            Binding {
                binding: 0,
                resource: BindingResource::Texture(h(0)),
            },
            Binding {
                binding: 1,
                resource: BindingResource::Buffer(h(0), 0, 12),
            },
            Binding {
                binding: 2,
                resource: BindingResource::Texture(h(0)),
            },
        ];
        for group in 0..2 {
            commands.push(CreateBindGroup(h(group), h(0), entries.clone()));
            entries.reverse();
        }
        for (id, offset, length) in [(0, 0, 6), (1, 6, 7)] {
            commands.push(CreateComputePipeline(
                h(id),
                ComputePipelineDesc {
                    shader: h(0),
                    layout: h(0),
                    entry: ByteRange { offset, length },
                },
            ));
        }
        let begin = BeginComputePass(ComputePassDesc {
            pass: 0,
            reads: vec![],
            writes: vec![h(0)],
        });
        let resolve = [
            SetComputePipeline(h(1)),
            SetComputeBindGroup(0, h(0)),
            DispatchWorkgroups(1, 1, 1),
            EndComputePass,
            ReadBuffer {
                buffer: h(0),
                offset: 0,
                size: 12,
                into: 0,
            },
        ];
        commands.extend([
            begin.clone(),
            SetComputePipeline(h(0)),
            SetComputeBindGroup(0, h(1)),
            DispatchWorkgroups(1, 1, 1),
            SetComputeBindGroup(0, h(0)),
            DispatchWorkgroups(1, 1, 1),
        ]);
        commands.extend(resolve.clone());
        d.submit(
            SubmissionId(1),
            &Frame {
                commands,
                bytes: b"reduceresolve".to_vec(),
            },
        );
        check_samples(&mut d, 1, [0.125, 0.5, if sparse { 0. } else { 1. }]);
        if sparse {
            let mut commands = vec![begin];
            commands.extend(resolve);
            let frame = Frame {
                commands,
                bytes: vec![],
            };
            let mut prepared = d.prepare_detached(&frame).unwrap();
            for (id, page, expected) in [(2, b, [0., 0., 1.]), (3, a, [1., 1., 0.])] {
                d.enqueue_atlas_tiles(h(0), AtlasUpdate::Replace(&[page]))
                    .unwrap();
                prepared.replay(&mut d, SubmissionId(id));
                check_samples(&mut d, id, expected);
            }
        }
        let messages = d.close_with_validation_messages().unwrap();
        assert!(messages.is_empty(), "{}", messages.join("\n"));
    }
}
