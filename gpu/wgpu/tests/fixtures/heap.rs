//! Draws one pixel from each view of an eight-view heap. Native executors only.
use exact_gpu_device::*;

pub const SOURCE: &str = include_str!("heap.wgsl");

pub fn frame() -> Frame {
    use Command::*;
    let h = |i| Handle::<Texture>::new(i, 1);
    let view = |i| Handle::<TextureView>::new(i, 1);
    let mut bytes = SOURCE.as_bytes().to_vec();
    let mut push = |data: &[u8]| {
        let range = ByteRange {
            offset: bytes.len() as u32,
            length: data.len() as u32,
        };
        bytes.extend_from_slice(data);
        range
    };
    let (vertex, color) = (push(b"vertex"), push(b"color"));
    let texture = |width, layers, usage| TextureDesc {
        size: Size { width, height: 1 },
        format: Format::Rgba8Unorm,
        layers,
        samples: SampleCount::One,
        usage,
    };
    let mut commands = vec![CreateShaderModule(
        Handle::new(0, 1),
        ByteRange {
            offset: 0,
            length: SOURCE.len() as u32,
        },
        Capabilities(0),
    )];
    for i in 0..8 {
        commands.extend([
            CreateTexture(
                h(i),
                texture(1, 1, TextureUsage::TEXTURE_BINDING | TextureUsage::COPY_DST),
            ),
            CreateTextureView(view(i), h(i)),
            WriteTexture(
                h(i),
                Rect {
                    x: 0,
                    y: 0,
                    width: 1,
                    height: 1,
                },
                push(&[i as u8 + 1, 0, 0, 255]),
                4,
                0,
            ),
        ]);
    }
    commands.extend([
        CreateTexture(
            h(8),
            texture(
                8,
                0,
                TextureUsage::RENDER_ATTACHMENT | TextureUsage::COPY_SRC,
            ),
        ),
        CreateTextureView(view(8), h(8)),
        CreateBindGroupLayout(
            Handle::new(0, 1),
            vec![BindingLayout {
                binding: 0,
                kind: BindingKind::TextureHeap8,
                visibility: Stages::Fragment,
            }],
        ),
        CreateBindGroup(
            Handle::new(0, 1),
            Handle::new(0, 1),
            vec![Binding {
                binding: 0,
                resource: BindingResource::TextureHeap8(std::array::from_fn(|i| view(i as u32))),
            }],
        ),
        CreatePipelineLayout(Handle::new(0, 1), vec![Handle::new(0, 1)]),
        CreateRenderPipeline(
            Handle::new(0, 1),
            PipelineDesc {
                layout: Handle::new(0, 1),
                shader: Handle::new(0, 1),
                vertex_entry: vertex,
                fragment_entry: Some(color),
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
        BeginRenderPass(PassDesc {
            pass: 1,
            colors: vec![ColorAttachment {
                view: view(8),
                resolve: None,
                load: ColorLoad::Clear([Scalar::new(0.); 4]),
                store: Store::Store,
            }],
            depth: None,
            reads: (0..8).map(h).collect(),
        }),
        SetPipeline(Handle::new(0, 1)),
        SetBindGroup(0, Handle::new(0, 1)),
        Draw(Span { start: 0, end: 3 }, Span { start: 0, end: 1 }),
        EndRenderPass,
        ReadTexture {
            texture: h(8),
            into: 1,
        },
    ]);
    Frame { commands, bytes }
}

pub fn verify(replies: &[Reply]) {
    let pixels = replies.iter().find_map(|r| match &r.body {
        ReplyBody::Readback { bytes, .. } => Some(bytes.as_slice()),
        _ => None,
    });
    let expected: Vec<u8> = (1..=8).flat_map(|i| [i, 0, 0, 255]).collect();
    assert_eq!(pixels, Some(expected.as_slice()));
}
