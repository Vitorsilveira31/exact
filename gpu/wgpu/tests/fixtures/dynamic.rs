//! Reuse one group per pass. Draw the dispatch counts from the two slices.
use exact_gpu_device::*;

pub const SOURCE: &str = r#"
@group(0) @binding(1) var<storage, read_write> counter: vec4u;
@group(0) @binding(2) var<uniform> value: vec4u;
@compute @workgroup_size(1) fn count() { counter.x += 1u; }
@vertex fn vertex(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
    return vec4f(f32(i & 1u) * 4.0 - 1.0, f32(i >> 1u) * 4.0 - 1.0, 0.0, 1.0);
}
@fragment fn color() -> @location(0) vec4f {
    return vec4f(f32(value.x) / 255.0, 0.0, 0.0, 1.0);
}"#;

pub fn frame() -> Frame {
    use Command::*;
    fn h<T>(index: u32) -> Handle<T> {
        Handle::new(index, 1)
    }
    let mut bytes = SOURCE.as_bytes().to_vec();
    let mut entry = |name: &str| {
        let range = ByteRange {
            offset: bytes.len() as u32,
            length: name.len() as u32,
        };
        bytes.extend_from_slice(name.as_bytes());
        range
    };
    let mut commands = vec![
        CreateShaderModule(
            h(0),
            ByteRange {
                offset: 0,
                length: SOURCE.len() as u32,
            },
            Capabilities(0),
        ),
        CreateBuffer(
            h(0),
            BufferDesc {
                size: 528,
                usage: BufferUsage::STORAGE | BufferUsage::UNIFORM,
            },
        ),
    ];
    for (i, binding, kind, visibility) in [
        (0, 1, BindingKind::StorageReadWrite, Stages::Compute),
        (1, 2, BindingKind::Uniform, Stages::Fragment),
    ] {
        commands.extend([
            CreateDynamicBindGroupLayout(
                h(i),
                vec![BindingLayout {
                    binding,
                    kind,
                    visibility,
                }],
                vec![binding],
            ),
            CreateBindGroup(
                h(i),
                h(i),
                vec![Binding {
                    binding,
                    resource: BindingResource::Buffer(h(0), 256, 16),
                }],
            ),
            CreatePipelineLayout(h(i), vec![h(i)]),
        ]);
    }
    commands.extend([
        CreateComputePipeline(
            h(0),
            ComputePipelineDesc {
                shader: h(0),
                layout: h(0),
                entry: entry("count"),
            },
        ),
        CreateTexture(
            h(0),
            TextureDesc {
                size: Size {
                    width: 2,
                    height: 1,
                },
                format: Format::Rgba8Unorm,
                layers: 0,
                samples: SampleCount::One,
                usage: TextureUsage::RENDER_ATTACHMENT | TextureUsage::COPY_SRC,
            },
        ),
        CreateTextureView(h(0), h(0)),
        CreateRenderPipeline(
            h(0),
            PipelineDesc {
                layout: h(1),
                shader: h(0),
                vertex_entry: entry("vertex"),
                fragment_entry: Some(entry("color")),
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
        BeginComputePass(ComputePassDesc {
            pass: 0,
            reads: vec![],
            writes: vec![],
        }),
        SetComputePipeline(h(0)),
        // The Vulkan validation layer checks a dynamic binding at its base offset.
        // Use that slice first, so that the layer sees its barrier.
        SetComputeBindGroup(0, h(0)),
        DispatchWorkgroups(1, 1, 1),
        SetComputeBindGroupOffsets(0, h(0), vec![256]),
        DispatchWorkgroups(1, 1, 1),
        SetComputeBindGroup(0, h(0)),
        DispatchWorkgroups(1, 1, 1),
        EndComputePass,
        BeginRenderPass(PassDesc {
            pass: 1,
            colors: vec![ColorAttachment {
                view: h(0),
                resolve: None,
                load: ColorLoad::Clear([Scalar::new(0.); 4]),
                store: Store::Store,
            }],
            depth: None,
            reads: vec![],
        }),
        SetPipeline(h(0)),
        SetBindGroupOffsets(0, h(1), vec![256]),
        SetScissor(Rect {
            x: 0,
            y: 0,
            width: 1,
            height: 1,
        }),
        Draw(Span { start: 0, end: 3 }, Span { start: 0, end: 1 }),
        SetBindGroup(0, h(1)),
        SetScissor(Rect {
            x: 1,
            y: 0,
            width: 1,
            height: 1,
        }),
        Draw(Span { start: 0, end: 3 }, Span { start: 0, end: 1 }),
        EndRenderPass,
        ReadTexture {
            texture: h(0),
            into: 42,
        },
    ]);
    Frame { commands, bytes }
}

pub fn verify(replies: &[Reply]) {
    assert!(
        replies
            .iter()
            .any(|r| matches!(r.body, ReplyBody::Committed))
    );
    let pixels = replies
        .iter()
        .find_map(|r| match &r.body {
            ReplyBody::Readback { bytes, .. } => Some(bytes),
            _ => None,
        })
        .unwrap();
    assert_eq!(pixels.as_slice(), &[1, 0, 0, 255, 2, 0, 0, 255]);
}
