use super::*;

const fn program() -> MeshProgram {
    MeshProgram {
        vertex: "portable",
        compute: Some(("produce", "produce_grid")),
        library: &[1],
        object: Some("object"),
        mesh: "mesh",
        fragment: None,
        object_buffers: &[MeshBuffer::Indirect { minimum: 16 }],
        mesh_buffers: &[MeshBuffer::Binding {
            group: 7,
            binding: 2,
            minimum: 8,
        }],
        fragment_buffers: &[],
        object_threads: 32,
        mesh_threads: 32,
        payload_bytes: 16,
        max_mesh_groups: 1,
        grid_offset: 16,
    }
}

#[test]
fn mesh_producer_validates_the_selected_workgroup_and_binding_size() {
    let variant = exact_gpu_bake::bake_metal(
        "@group(0) @binding(0) var<storage,read> data: array<u32, 16>;
         @compute @workgroup_size(1) fn produce() {}
         @compute @workgroup_size(1) fn produce_grid() { let x = data[0]; }
         @compute @workgroup_size(2) fn larger_grid() {}",
        &[],
        crate::target(),
        exact_gpu_manifest::MetalMathMode::Safe,
    )
    .unwrap();
    let key = variant.key;
    let shader = Handle::new(0, 1);
    let group = Handle::new(0, 1);
    let layout = Handle::new(0, 1);
    let frame = Frame {
        bytes: b"produce".to_vec(),
        commands: vec![
            Command::CreateBakedShaderModule(shader, key, Capabilities::default()),
            Command::CreateBindGroupLayout(
                group,
                vec![BindingLayout {
                    binding: 0,
                    visibility: Stages::Compute,
                    kind: BindingKind::StorageRead,
                }],
            ),
            Command::CreatePipelineLayout(layout, vec![group]),
            Command::CreateComputePipeline(
                Handle::new(0, 1),
                ComputePipelineDesc {
                    layout,
                    shader,
                    entry: ByteRange {
                        offset: 0,
                        length: 7,
                    },
                },
            ),
        ],
    };
    let mut device = MetalDevice::new(Capabilities::default()).unwrap();
    device.register_shaders(vec![variant]).unwrap();
    assert!(device.check(&frame).unwrap().2.is_empty());
    const MATCH: &[MeshProgram] = &[program()];
    const MISMATCH: &[MeshProgram] = &[MeshProgram {
        compute: Some(("produce", "larger_grid")),
        ..program()
    }];
    assert!(device.mesh_programs.set(key, key, MISMATCH));
    let refusal = device.check(&frame).expect_err("different workgroup");
    assert_eq!(refusal.command_index, 3);
    assert!(refusal.reason.contains("workgroup size differs"));
    assert!(device.mesh_programs.set(key, key, MATCH));
    assert_eq!(&*device.check(&frame).unwrap().2[&0], &[((0, 0), 64)]);
}

#[test]
fn mesh_lookup_scopes_the_draw_and_its_grid_producer_independently() {
    const FIRST: &[MeshProgram] = &[program()];
    const SECOND: &[MeshProgram] = &[MeshProgram {
        mesh: "mesh2",
        compute: Some(("produce", "produce_grid2")),
        ..program()
    }];
    let a = ShaderKey([1; 32]);
    let b = ShaderKey([2; 32]);
    let mut programs = Programs {
        legacy: FIRST,
        ..Programs::default()
    };
    assert!(programs.draw(b, b"portable").is_some());
    assert_eq!(programs.compute(a, b"produce"), b"produce_grid");
    assert!(programs.set(a, b, FIRST));
    assert!(programs.draw(b, b"portable").is_none());
    assert_eq!(programs.compute(a, b"produce"), b"produce");
    assert!(!programs.set(b, b, SECOND));
    assert!(programs.draw(b, b"portable").is_none());
    assert!(programs.set(b, a, SECOND));
    assert_eq!(programs.draw(a, b"portable").unwrap().mesh, "mesh");
    assert_eq!(programs.draw(b, b"portable").unwrap().mesh, "mesh2");
    assert_eq!(programs.compute(a, b"produce"), b"produce_grid2");
    assert_eq!(programs.compute(b, b"produce"), b"produce_grid");
    assert!(programs.set(b, a, &[]));
    assert_eq!(programs.compute(a, b"produce"), b"produce");
    assert_eq!(programs.compute(b, b"produce"), b"produce_grid");
}

#[test]
fn mesh_registration_rejects_ambiguous_entries_and_invalid_slots() {
    assert!(valid(&[program()]));
    assert!(valid(&[MeshProgram {
        compute: None,
        object: None,
        object_buffers: &[],
        payload_bytes: 0,
        fragment: Some("frag"),
        ..program()
    }]));
    assert!(!valid(&[program(), program()]));
    type Edit = fn(&mut MeshProgram);
    let edits: [(&str, Edit); 14] = [
        ("unaligned grid", |p| p.grid_offset = 3),
        ("object buffers without an object", |p| p.object = None),
        ("group out of range", |p| {
            p.mesh_buffers = &[MeshBuffer::Binding {
                group: 8,
                binding: 0,
                minimum: 4,
            }]
        }),
        ("vertex NUL", |p| p.vertex = "bad\0vs"),
        ("mesh NUL", |p| p.mesh = "bad\0mesh"),
        ("empty object", |p| p.object = Some("")),
        ("object NUL", |p| p.object = Some("bad\0obj")),
        ("empty fragment", |p| p.fragment = Some("")),
        ("fragment NUL", |p| p.fragment = Some("bad\0frag")),
        ("empty producer", |p| p.compute = Some(("", "grid"))),
        ("empty replacement", |p| p.compute = Some(("produce", ""))),
        ("producer NUL", |p| p.compute = Some(("a\0b", "grid"))),
        ("replacement NUL", |p| p.compute = Some(("produce", "a\0b"))),
        ("producer replaces itself", |p| {
            p.compute = Some(("produce", "produce"))
        }),
    ];
    for (label, edit) in edits {
        let mut invalid = program();
        edit(&mut invalid);
        assert!(!valid(&[invalid]), "{label}");
    }
    let shared_producer = MeshProgram {
        vertex: "other",
        ..program()
    };
    assert!(!valid(&[program(), shared_producer]));
}

#[test]
fn mesh_grid_holds_three_words_without_overflow() {
    let p = program();
    assert_eq!(p.grid(4, 32), Some(20));
    assert_eq!(p.grid(4, 31), None);
    let overflowing = MeshProgram {
        grid_offset: u64::MAX - 3,
        ..program()
    };
    for offset in [0, 4] {
        assert_eq!(overflowing.grid(offset, u64::MAX), None);
    }
}

/// Replaces `vs_mesh`. Its grid ends 28 bytes past the draw arguments.
const NATIVE: MeshProgram = MeshProgram {
    vertex: "vs_mesh",
    compute: None,
    library: &[],
    object: Some("mesh_obj"),
    mesh: "mesh_main",
    fragment: Some("mesh_frag"),
    object_buffers: &[MeshBuffer::Indirect { minimum: 32 }],
    mesh_buffers: &[MeshBuffer::Binding {
        group: 1,
        binding: 0,
        minimum: 64,
    }],
    payload_bytes: 0,
    ..program()
};

#[path = "../metal_tool.rs"]
mod metal_tool;

// Mesh stages require Metal 3.0, beyond the portable shader bake's dialect.
// Compile only when running the mesh tests, once per process.
fn native_programs() -> &'static [MeshProgram] {
    static LIBRARY: std::sync::OnceLock<Vec<u8>> = std::sync::OnceLock::new();
    static PROGRAMS: std::sync::OnceLock<[MeshProgram; 1]> = std::sync::OnceLock::new();
    PROGRAMS.get_or_init(|| {
        let tmp = archive::Scratch::create(&std::env::temp_dir()).unwrap();
        let out = tmp.0.join("mesh.metallib");
        metal_tool::run(
            "macosx",
            &[
                "metal",
                "-std=metal3.0",
                "-mmacosx-version-min=13.0",
                concat!(env!("CARGO_MANIFEST_DIR"), "/src/fixtures/mesh.metal"),
                "-o",
                out.to_str().unwrap(),
            ],
            |key| std::env::var_os(key),
        )
        .unwrap();
        [MeshProgram {
            library: LIBRARY.get_or_init(|| std::fs::read(out).unwrap()),
            ..NATIVE
        }]
    })
}

fn variant(mode: MetalMathMode) -> BakedMetalVariant {
    use std::sync::OnceLock;
    static SAFE: OnceLock<BakedMetalVariant> = OnceLock::new();
    static FAST: OnceLock<BakedMetalVariant> = OnceLock::new();
    let baked = match mode {
        MetalMathMode::Safe => &SAFE,
        MetalMathMode::DefaultFast => &FAST,
    };
    baked
        .get_or_init(|| {
            exact_gpu_bake::bake_metal(
                "@group(0) @binding(0) var<uniform> params: array<vec4f, 4>;
                 @vertex fn vs_mesh(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
                     return params[i & 3u];
                 }
                 @vertex fn vs_portable(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
                     return params[i & 3u];
                 }
                 @fragment fn fs() -> @location(0) vec4f { return vec4f(1.0); }
                 @fragment fn fs_varying(@location(0) c: vec4f) -> @location(0) vec4f { return c; }",
                &[],
                crate::target(),
                mode,
            )
            .unwrap()
        })
        .clone()
}

/// A device with `programs` registered, or `None` where Metal has no mesh stages.
fn mesh_device(programs: impl FnOnce() -> &'static [MeshProgram]) -> Option<MetalDevice> {
    mesh_device_with_math(programs, MetalMathMode::Safe)
}

fn mesh_device_with_math(
    programs: impl FnOnce() -> &'static [MeshProgram],
    mode: MetalMathMode,
) -> Option<MetalDevice> {
    let optional = Capabilities::INDIRECT_FIRST_INSTANCE | Capabilities::MULTI_DRAW_INDIRECT_COUNT;
    let supported = MetalDevice::supported_capabilities().unwrap();
    let mut device = MetalDevice::new(Capabilities(supported.0 & optional.0)).unwrap();
    if !device.supports_mesh() {
        return None;
    }
    let variant = variant(mode);
    let key = variant.key;
    device.register_shaders(vec![variant]).unwrap();
    // SAFETY: a library Metal accepts holds the functions and bindings NATIVE names.
    assert!(unsafe { device.set_mesh_programs_for_shader(key, key, programs()) });
    Some(device)
}

fn h<T>(index: u32) -> Handle<T> {
    Handle::new(index, 1)
}

fn pipeline(bytes: &mut Vec<u8>, vertex: &str, fragment: &str) -> PipelineDesc {
    let mut entry = |text: &str| {
        let offset = bytes.len() as u32;
        bytes.extend_from_slice(text.as_bytes());
        ByteRange {
            offset,
            length: text.len() as u32,
        }
    };
    PipelineDesc {
        layout: h(0),
        shader: h(0),
        vertex_entry: entry(vertex),
        fragment_entry: Some(entry(fragment)),
        vertices: vec![],
        targets: vec![ColorTarget {
            format: Format::Rgba8Unorm,
            blend: None,
            write_mask: 15,
        }],
        depth: Some(DepthState {
            format: Format::Depth32Float,
            write: true,
            compare: Compare::Less,
            stencil: StencilState::default(),
            bias_constant: 0,
            bias_slope: Scalar(0),
        }),
        topology: Topology::TriangleList,
        strip_index: None,
        samples: SampleCount::One,
        cull: Cull::None,
        front: FrontFace::Ccw,
    }
}

/// A frame that creates one render pipeline.
fn create(id: u32, edit: impl FnOnce(&mut PipelineDesc), vertex: &str) -> Frame {
    let mut bytes = Vec::new();
    let mut desc = pipeline(&mut bytes, vertex, "fs");
    edit(&mut desc);
    Frame {
        commands: vec![Command::CreateRenderPipeline(h(id), desc)],
        bytes,
    }
}

/// Every resource the passes below name, then a render pipeline for each pair of entries.
fn setup(pipelines: &[(&str, &str)]) -> Frame {
    setup_with_math(pipelines, MetalMathMode::Safe)
}

fn setup_with_math(pipelines: &[(&str, &str)], mode: MetalMathMode) -> Frame {
    use Command::*;
    let mut commands = vec![CreateBakedShaderModule(
        h(0),
        variant(mode).key,
        Capabilities::default(),
    )];
    for (i, (binding, visibility, kind)) in [
        (0, Stages::Vertex, BindingKind::Uniform),
        (0, Stages::Vertex, BindingKind::StorageRead),
        (1, Stages::Vertex, BindingKind::StorageRead),
        (0, Stages::Fragment, BindingKind::Sampler),
    ]
    .into_iter()
    .enumerate()
    {
        let entry = BindingLayout {
            binding,
            visibility,
            kind,
        };
        commands.push(CreateBindGroupLayout(h(i as u32), vec![entry]));
    }
    commands.push(CreatePipelineLayout(h(0), vec![h(0)]));
    commands.push(CreatePipelineLayout(h(1), vec![h(1)]));
    for (i, format) in [Format::Rgba8Unorm, Format::Depth32Float]
        .into_iter()
        .enumerate()
    {
        let desc = TextureDesc {
            size: Size {
                width: 4,
                height: 4,
            },
            format,
            usage: TextureUsage::RENDER_ATTACHMENT,
            samples: SampleCount::One,
            layers: 0,
        };
        commands.push(CreateTexture(h(i as u32), desc));
        commands.push(CreateTextureView(h(i as u32), h(i as u32)));
    }
    let data = BufferUsage::UNIFORM | BufferUsage::STORAGE | BufferUsage::INDEX;
    for (i, (size, usage)) in [
        (64, data),
        (24, BufferUsage::INDIRECT), // Holds the draw arguments, not the grid.
        (28, BufferUsage::INDIRECT), // Holds the grid, not the declared minimum.
        (32, BufferUsage::INDIRECT),
        (4, BufferUsage::INDIRECT),
    ]
    .into_iter()
    .enumerate()
    {
        commands.push(CreateBuffer(h(i as u32), BufferDesc { size, usage }));
    }
    commands.push(CreateSampler(
        h(0),
        SamplerDesc {
            address: AddressMode::ClampToEdge,
            min: Filter::Nearest,
            mag: Filter::Nearest,
            mipmap: Filter::Nearest,
            compare: None,
        },
    ));
    for (i, (layout, binding, resource)) in [
        (0, 0, BindingResource::Buffer(h(0), 0, 64)),
        (1, 0, BindingResource::Buffer(h(0), 0, 64)),
        (1, 0, BindingResource::Buffer(h(0), 0, 32)),
        (2, 1, BindingResource::Buffer(h(0), 0, 64)),
        (3, 0, BindingResource::Sampler(h(0))),
        (0, 0, BindingResource::Buffer(h(0), 0, 32)),
    ]
    .into_iter()
    .enumerate()
    {
        let entry = Binding { binding, resource };
        commands.push(CreateBindGroup(h(i as u32), h(layout), vec![entry]));
    }
    let mut bytes = Vec::new();
    for (i, (vertex, fragment)) in pipelines.iter().enumerate() {
        let desc = pipeline(&mut bytes, vertex, fragment);
        commands.push(CreateRenderPipeline(h(i as u32), desc));
    }
    Frame { commands, bytes }
}

/// A pass over pipeline 0 with bind groups 0 and `mesh_group`, then `body`.
fn pass(index: u32, mesh_group: Option<u32>, body: Vec<Command>) -> Vec<Command> {
    use Command::*;
    let mut commands = vec![
        BeginRenderPass(PassDesc {
            pass: index,
            colors: vec![ColorAttachment {
                view: h(0),
                resolve: None,
                load: ColorLoad::Clear([Scalar(0); 4]),
                store: Store::Discard,
            }],
            depth: Some(DepthAttachment {
                view: h(1),
                load: DepthLoad::Clear(Scalar(0)),
                store: Store::Discard,
            }),
            reads: vec![],
        }),
        SetPipeline(h(0)),
        SetBindGroup(0, h(0)),
    ];
    commands.extend(mesh_group.map(|group| SetBindGroup(1, h(group))));
    commands.extend(body);
    commands.push(EndRenderPass);
    commands
}

fn draws(commands: Vec<Command>) -> Frame {
    Frame {
        commands,
        bytes: vec![],
    }
}

fn submit(device: &mut MetalDevice, id: u64, frame: &Frame) -> Result<(), Refusal> {
    device.submit(SubmissionId(id), frame);
    outcome(device.poll())
}

fn outcome(replies: Vec<Reply>) -> Result<(), Refusal> {
    let mut committed = false;
    for reply in replies {
        match reply.body {
            ReplyBody::Refused(refusal) => return Err(refusal),
            ReplyBody::Fault { .. } => panic!("{reply:?}"),
            ReplyBody::Committed => committed = true,
            _ => {}
        }
    }
    assert!(committed, "the frame has no outcome");
    Ok(())
}

#[test]
fn mesh_preflight_refuses_invalid_draws_before_staging() {
    use Command::*;
    let Some(mut device) = mesh_device(native_programs) else {
        return;
    };
    let indirect = |buffer| DrawIndirect(h(buffer), 0);
    let span = |end| Span { start: 0, end };
    let index = || SetIndexBuffer(h(0), IndexFormat::Uint16, 0, 16);
    let undersized_grid = pass(0, Some(1), vec![indirect(1)]);

    // A refused frame creates nothing, though its pipeline and buffers are its own.
    let mut fresh = setup(&[("vs_mesh", "fs")]);
    fresh.commands.extend(undersized_grid.iter().cloned());
    #[cfg(debug_assertions)]
    device.reset_counters();
    let refusal = submit(&mut device, 1, &fresh).unwrap_err();
    assert_eq!(refusal.command_index as usize, fresh.commands.len() - 2);
    assert_eq!(refusal.reason, "mesh grid outside indirect buffer");
    #[cfg(debug_assertions)]
    {
        assert_eq!(device.counters().allocations, 0);
        assert_eq!(device.counters().pipelines_created, 0);
    }

    submit(&mut device, 2, &setup(&[("vs_mesh", "fs")])).unwrap();
    const DRAW: &str = "mesh pipeline requires DrawIndirect";
    const GRID: &str = "mesh grid outside indirect buffer";
    const MISSING: &str = "missing mesh buffer";
    const BINDING: &str = "mesh binding truncated";
    const BUFFER: &str = "mesh buffer truncated";
    let bound = |body| pass(0, Some(1), body);
    let mut unbound_later = bound(vec![indirect(3)]);
    unbound_later.extend(pass(1, None, vec![indirect(3)]));
    // The last draw of each frame is the one refused.
    let mut invalid = vec![
        ("direct", bound(vec![Draw(span(3), span(1))]), DRAW),
        ("empty direct", bound(vec![Draw(span(0), span(0))]), DRAW),
        (
            "indexed",
            bound(vec![index(), DrawIndexed(span(3), 0, span(1))]),
            DRAW,
        ),
        (
            "indexed indirect",
            bound(vec![index(), DrawIndexedIndirect(h(3), 0)]),
            DRAW,
        ),
        ("grid past the buffer", undersized_grid, GRID),
        (
            "draw offset moves the grid past the buffer",
            bound(vec![DrawIndirect(h(3), 8)]),
            GRID,
        ),
        ("short indirect buffer", bound(vec![indirect(2)]), BUFFER),
        (
            "second draw's indirect buffer is short",
            bound(vec![indirect(3), indirect(2)]),
            BUFFER,
        ),
        ("unbound group", pass(0, None, vec![indirect(3)]), MISSING),
        ("group bound in an earlier pass", unbound_later, MISSING),
        (
            "group without the binding",
            pass(0, Some(3), vec![indirect(3)]),
            MISSING,
        ),
        (
            "sampler at the binding",
            pass(0, Some(4), vec![indirect(3)]),
            MISSING,
        ),
        (
            "short binding",
            pass(0, Some(2), vec![indirect(3)]),
            BINDING,
        ),
        (
            "rebound to a short binding",
            bound(vec![indirect(3), SetBindGroup(1, h(2)), indirect(3)]),
            BINDING,
        ),
        (
            "binding below the portable shader's minimum",
            bound(vec![SetBindGroup(0, h(5)), indirect(3)]),
            "shader binding too small; fix: bind the reflected minimum byte size",
        ),
    ];
    if device
        .capabilities()
        .contains(Capabilities::MULTI_DRAW_INDIRECT_COUNT)
    {
        invalid.push((
            "counted",
            bound(vec![MultiDrawIndirectCount(h(3), 0, h(4), 0, 1)]),
            DRAW,
        ));
        invalid.push((
            "counted indexed",
            bound(vec![
                index(),
                MultiDrawIndexedIndirectCount(h(3), 0, h(4), 0, 1),
            ]),
            DRAW,
        ));
    }
    for (label, commands, reason) in invalid {
        let draw = commands.len() - 2;
        let refusal = device.check(&draws(commands)).expect_err(label);
        assert_eq!(refusal.command_index as usize, draw, "{label}: {refusal:?}");
        assert_eq!(refusal.reason, reason, "{label}");
    }

    // A live pipeline keeps its program, and its checks, once the registration is gone.
    let key = variant(MetalMathMode::Safe).key;
    // SAFETY: an empty registration names no functions.
    assert!(unsafe { device.set_mesh_programs_for_shader(key, key, &[]) });
    let direct = draws(pass(0, Some(1), vec![Draw(span(3), span(1))]));
    let refusal = device
        .prepare(direct)
        .err()
        .expect("prepared a direct draw");
    assert_eq!((refusal.command_index, &*refusal.reason), (4, DRAW));

    let valid = draws(pass(0, Some(1), vec![indirect(3)]));
    let mut prepared = device.prepare(valid).unwrap();
    prepared.replay(SubmissionId(3));
    outcome(prepared.poll()).unwrap();
}

#[test]
fn mesh_pipeline_reflects_but_does_not_build_its_portable_functions() {
    let Some(mut device) = mesh_device(native_programs) else {
        return;
    };
    #[cfg(debug_assertions)]
    device.reset_counters();
    submit(
        &mut device,
        1,
        &setup(&[("vs_mesh", "fs"), ("vs_portable", "fs"), ("vs_mesh", "fs")]),
    )
    .unwrap();
    #[cfg(debug_assertions)]
    assert_eq!(device.counters().libraries_loaded, 1);
    let built = |id| {
        let Object::Pipeline(p) = &device.resources[&(Kind::RenderPipeline as u32, id)] else {
            unreachable!()
        };
        (p.mesh.is_some(), p.stages.len(), p.counted.is_some())
    };
    let counted = device
        .capabilities()
        .contains(Capabilities::MULTI_DRAW_INDIRECT_COUNT);
    assert_eq!(built(0), (true, 0, false));
    assert_eq!(built(1), (false, 2, counted));

    let refusal = device
        .check(&create(3, |d| d.layout = h(1), "vs_mesh"))
        .unwrap_err();
    assert!(
        refusal.reason.starts_with("baked shader binding"),
        "{refusal:?}"
    );

    let (stored, _) = device.shaders.values_mut().next().unwrap();
    for stage in &mut stored.stages {
        stage.entry_msl = "absent".into();
    }
    let refusal = submit(&mut device, 2, &create(3, |_| (), "vs_portable")).unwrap_err();
    assert_eq!(refusal.reason, "missing function in Metal library");
    submit(&mut device, 3, &create(3, |_| (), "vs_mesh")).unwrap();
}

#[test]
fn archive_holds_portable_pipelines_and_loads_beside_mesh_pipelines() {
    check_archive(MetalMathMode::Safe);
}

#[test]
fn fast_math_archive_loads_beside_mesh_pipelines() {
    check_archive(MetalMathMode::DefaultFast);
}

fn check_archive(mode: MetalMathMode) {
    let Some(mut device) = mesh_device_with_math(native_programs, mode) else {
        return;
    };
    if !device.raw.supportsFamily(MTLGPUFamily::Metal3) {
        return;
    }
    let frame = setup_with_math(&[("vs_mesh", "fs"), ("vs_portable", "fs")], mode);
    device.install_binary_archive(None).unwrap();
    submit(&mut device, 1, &frame).unwrap();
    let mut warm = mesh_device_with_math(native_programs, mode).unwrap();
    assert_eq!(device.hand_archive_to(&mut warm), 1);
    submit(&mut warm, 1, &frame).unwrap();
    // The archive refuses a pipeline it lacks, so the frame above hit it.
    let absent = create(
        2,
        |d| d.targets[0].format = Format::Bgra8Unorm,
        "vs_portable",
    );
    submit(&mut warm, 2, &absent).unwrap_err();
}

#[test]
fn earliest_refusal_wins_between_portable_and_mesh_pipelines() {
    const BROKEN: &[MeshProgram] = &[MeshProgram {
        library: &[1],
        ..NATIVE
    }];
    let Some(mut device) = mesh_device(|| BROKEN) else {
        return;
    };
    // Metal refuses the portable pipeline in its completion: nothing writes the fragment's input.
    let portable = ("vs_portable", "fs_varying");
    let mesh = ("vs_mesh", "fs");
    let alone = submit(&mut device, 1, &setup(&[portable])).unwrap_err();
    for (id, pipelines) in [(2, [portable, mesh]), (3, [mesh, portable])] {
        let frame = setup(&pipelines);
        let refusal = submit(&mut device, id, &frame).unwrap_err();
        assert_eq!(
            refusal.command_index as usize,
            frame.commands.len() - 2,
            "{pipelines:?}: {refusal:?}"
        );
        assert_eq!(refusal.reason == alone.reason, pipelines[0] == portable);
    }
}
