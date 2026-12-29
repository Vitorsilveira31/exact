//! Bakes the parity fixtures' shaders when the test executable is compiled.
#[path = "device_frames.rs"]
mod device_frames;
#[path = "draw_states.rs"]
mod draw_states;
#[allow(dead_code)] // The build uses only the shader source.
#[path = "../../../wgpu/tests/fixtures/dynamic.rs"]
mod dynamic;
#[path = "fixtures.rs"]
mod fixtures;
#[path = "generated_frames.rs"]
mod generated_frames;

pub fn main() {
    use exact_gpu_bake::{Specialization, SpecializedShader, SpirvValidator, bake_vulkan};
    use exact_gpu_device::*;
    use exact_gpu_painter::{DESTINATION_WGSL, PAINTER_WGSL, vertex_layout};
    use std::{collections::BTreeMap, fmt::Write, path::PathBuf};

    for path in [
        "tests/support/fixtures.rs",
        "tests/support/generated_frames.rs",
        "tests/support/bake_corpus.rs",
        "tests/support/device_frames.rs",
        "tests/support/draw_states.rs",
        "../wgpu/tests/fixtures/heap.wgsl",
        "../wgpu/tests/fixtures/arrays.rs",
        "../wgpu/tests/fixtures/dynamic.rs",
        "../wgpu/tests/fixtures/render_modes.rs",
        "../wgpu/tests/fixtures/packed_upload.rs",
        "../wgpu/tests/fixtures/blend_constant.rs",
        "../wgpu/tests/fixtures/copy_texture.rs",
    ] {
        println!("cargo:rerun-if-changed={path}");
    }
    println!("cargo:rerun-if-env-changed=EXACT_SPIRV_VAL");
    let validator_path = std::env::var_os("EXACT_SPIRV_VAL").unwrap_or_else(|| "spirv-val".into());
    let validator_path = std::fs::canonicalize(&validator_path).unwrap_or_else(|_| {
        std::env::split_paths(&std::env::var_os("PATH").unwrap_or_default())
            .map(|p| p.join(&validator_path))
            .find(|p| p.is_file())
            .unwrap_or_else(|| panic!("provide the pinned validator with EXACT_SPIRV_VAL"))
    });
    println!("cargo:rerun-if-changed={}", validator_path.display());
    let tool = SpirvValidator::open(validator_path).unwrap();

    let mut shaders = BTreeMap::<String, Vec<Vec<VertexLayout>>>::new();
    shaders.insert(PAINTER_WGSL.into(), vec![vec![vertex_layout()]]);
    shaders.insert(DESTINATION_WGSL.into(), vec![vec![vertex_layout()]]);
    let generated = fixtures::Case {
        name: "generated",
        bytes: 0,
        direct: None,
        capabilities: Capabilities::default(),
        frames: generated_frames::sequence(1),
    };
    let device = fixtures::Case {
        name: "device",
        bytes: 0,
        direct: None,
        capabilities: Capabilities::default(),
        frames: device_frames::frames()
            .into_iter()
            .map(|g| g.frame)
            .collect(),
    };
    let draws = fixtures::Case {
        name: "draw states",
        bytes: 0,
        direct: None,
        capabilities: Capabilities::default(),
        frames: vec![draw_states::changes(true)],
    };
    // The build reads the valid frame alone; the tests read the invalid passes.
    let _ = (
        draw_states::invalid,
        draw_states::indirect,
        draw_states::WIDTH,
        draw_states::SMALL,
        draw_states::launch,
    );
    for fixture in fixtures::cases()
        .into_iter()
        .chain([generated, device, draws])
    {
        // Build and replay use the same fixtures. The runtime opens only this baked index.
        let _ = (
            fixture.name,
            fixture.bytes,
            fixture.capabilities,
            fixture.direct,
        );
        let mut handles = BTreeMap::new();
        for frame in &fixture.frames {
            for command in &frame.commands {
                match command {
                    Command::CreateShaderModule(handle, source, _) => {
                        let text = std::str::from_utf8(arena(frame, *source).unwrap()).unwrap();
                        handles.insert(*handle, text);
                    }
                    Command::CreateComputePipeline(_, desc) => {
                        shaders.entry(handles[&desc.shader].into()).or_default();
                    }
                    Command::CreateRenderPipeline(_, desc) => {
                        let text = handles[&desc.shader];
                        shaders
                            .entry(text.into())
                            .or_default()
                            .push(desc.vertices.clone());
                    }
                    _ => {}
                }
            }
        }
    }
    let emit_shader = |generated: &mut String,
                       wgsl: &str,
                       layouts: &[&[VertexLayout]],
                       mode: Specialization| {
        let shader = match mode {
            Specialization::Baked => bake_vulkan(wgsl, layouts, &tool),
            Specialization::Native => SpecializedShader::new(wgsl, &[], mode)
                .and_then(|shader| shader.bake_vulkan(layouts, &tool)),
        }
        .unwrap_or_else(|error| panic!("cannot bake parity fixture: {error}\n{wgsl}"));
        writeln!(generated, "({wgsl:?}, BakedVulkanShader {{").unwrap();
        generated.push_str("modules: vec![\n");
        for words in &shader.modules {
            writeln!(generated, "vec!{words:?},").unwrap();
        }
        generated.push_str("],\n");
        writeln!(generated, "manifest_sha256: {:?},", shader.manifest_sha256).unwrap();
        writeln!(
            generated,
            "vertex_layouts: vec!{:?},",
            shader.vertex_layouts
        )
        .unwrap();
        writeln!(
            generated,
            "reflection: ShaderReflection {{ key: {:?}, entries: vec![",
            shader.reflection.key
        )
        .unwrap();
        for entry in &shader.reflection.entries {
            writeln!(
                generated,
                "ShaderEntryReflection {{ name: {:?}.into(), stage: Stages::{:?}, vertex_inputs: vec![",
                entry.name, entry.stage
            )
            .unwrap();
            for input in &entry.vertex_inputs {
                writeln!(
                    generated,
                    "VertexInput::new({}, ScalarKind::{:?}),",
                    input.location, input.kind
                )
                .unwrap();
            }
            generated.push_str("], bindings: vec![");
            for b in &entry.bindings {
                writeln!(
                    generated,
                    "ShaderBindingReflection {{ group: {}, binding: {}, visibility: Stages::{:?}, kind: BindingKind::{:?}, min_binding_size: {} }},",
                    b.group, b.binding, b.visibility, b.kind, b.min_binding_size
                )
                .unwrap();
            }
            generated.push_str("] },\n");
        }
        generated.push_str("] },\ninterfaces: vec![\n");
        for interface in &shader.interfaces {
            generated.push_str("StageInterface {");
            for (name, list) in [
                ("inputs", &interface.inputs),
                ("outputs", &interface.outputs),
            ] {
                write!(generated, "{name}: vec![").unwrap();
                for v in list {
                    write!(
                        generated,
                        "Varying {{ location: {}, kind: ScalarKind::{:?}, components: {} }},",
                        v.location, v.kind, v.components
                    )
                    .unwrap();
                }
                generated.push_str("],");
            }
            generated.push_str("},\n");
        }
        generated.push_str("] }),\n");
    };
    let mut generated =
        String::from("pub(super) fn baked() -> Vec<(&'static str, BakedVulkanShader)> { vec![\n");
    for (wgsl, layouts) in shaders {
        let layout_refs: Vec<_> = layouts.iter().map(Vec::as_slice).collect();
        emit_shader(&mut generated, &wgsl, &layout_refs, Specialization::Baked);
    }
    generated.push_str(
        "] }\npub(super) fn baked_bindings() -> Vec<(&'static str, BakedVulkanShader)> { vec![\n",
    );
    for wgsl in [
        dynamic::SOURCE,
        include_str!("../../../wgpu/tests/fixtures/heap.wgsl"),
    ] {
        emit_shader(&mut generated, wgsl, &[&[]], Specialization::Baked);
    }
    generated.push_str("] }\n");

    let compute_wgsl = r#"
@group(0) @binding(0) var<storage, read_write> data: array<u32>;
@group(0) @binding(1) var src_mip: texture_2d<f32>;
@group(0) @binding(2) var dst_mip: texture_storage_2d<r32float, write>;

@compute @workgroup_size(64, 1, 1)
fn main(@builtin(global_invocation_id) gid: vec3<u32>) {
    if (gid.x < 4u) {
        data[gid.x] = data[gid.x] * 3u + gid.x;
    } else {
        var acc: u32 = gid.x + 1u;
        for (var i: u32 = 0u; i < 64u; i = i + 1u) {
            acc = (acc * 1664525u + 1013904223u) ^ i;
        }
        data[gid.x] = acc;
    }
    if (gid.x == 0u) {
        let d00 = textureLoad(src_mip, vec2<i32>(0, 0), 0).r;
        let d10 = textureLoad(src_mip, vec2<i32>(1, 0), 0).r;
        let d01 = textureLoad(src_mip, vec2<i32>(0, 1), 0).r;
        let d11 = textureLoad(src_mip, vec2<i32>(1, 1), 0).r;
        let m = min(min(d00, d10), min(d01, d11));
        textureStore(dst_mip, vec2<i32>(0, 0), vec4<f32>(m, 0.0, 0.0, 1.0));
    }
}

@group(1) @binding(0) var other_mip: texture_storage_2d<r32float, write>;

@compute @workgroup_size(1)
fn write_pair() {
    textureStore(dst_mip, vec2i(0, 0), vec4f(1.0));
    textureStore(other_mip, vec2i(1, 0), vec4f(2.0));
}

@compute @workgroup_size(1, 1, 1)
fn read_mip1(@builtin(global_invocation_id) gid: vec3<u32>) {
    if (gid.x == 0u) {
        data[4] = bitcast<u32>(textureLoad(src_mip, vec2<i32>(0, 0), 0).r);
    }
}
"#;
    let atomic_wgsl = r#"
@group(0) @binding(0) var depth: texture_storage_2d<r32uint, atomic>;
@group(0) @binding(1) var<storage, read_write> result: array<u32>;

@compute @workgroup_size(1)
fn clear() {
    textureStore(depth, vec2i(0), vec4u(0xffffffffu));
}

@compute @workgroup_size(64)
fn reduce(@builtin(global_invocation_id) id: vec3u) {
    textureAtomicMin(depth, vec2i(0), 300u - id.x);
}

@compute @workgroup_size(1)
fn resolve() {
    result[0] = textureLoad(depth, vec2i(0)).x;
}
"#;
    let reduction_wgsl = r#"
@group(0) @binding(0) var keys: texture_storage_2d<r64uint, atomic>;

@compute @workgroup_size(8)
fn reduce(@builtin(local_invocation_index) i: u32) {
    textureAtomicMax(keys, vec2i(0), (u64(i) << 32u) | u64(7u - i));
}
"#;
    let buffer_reduction_wgsl = r#"
@group(0) @binding(0) var<storage, read_write> keys: array<atomic<u64>, 2>;

@compute @workgroup_size(64)
fn reduce(@builtin(local_invocation_index) i: u32) {
    atomicMax(&keys[i & 1u], (u64(i >> 3u) << 32u) | u64(63u - i));
}
"#;
    let texels_wgsl = r#"
@group(0) @binding(0) var<storage, read_write> data: array<u32, 64>;
@group(0) @binding(1) var blocks: texture_2d<f32>;

@compute @workgroup_size(8, 8)
fn texels(@builtin(global_invocation_id) id: vec3u) {
    data[id.y * 8u + id.x] = u32(textureLoad(blocks, id.xy, 1).r);
}
"#;
    let constants_wgsl = r#"
enable f16;
@id(2) override flag: bool = false;
@id(3) override half: f16 = 0.5h;
@id(5) override offset: i32 = 1;
@id(7) override scale: f32 = 2.0;
@id(9) override count: u32 = 4u;
@group(0) @binding(0) var<storage, read_write> data: array<u32, 5>;

@compute @workgroup_size(1)
fn constants() {
    data[0] = u32(flag);
    data[1] = bitcast<u32>(f32(half));
    data[2] = bitcast<u32>(offset);
    data[3] = bitcast<u32>(scale);
    data[4] = count;
}
"#;
    let positions_wgsl = r#"
@vertex
fn cover(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
    return vec4f(f32(i & 1u) * 4.0 - 1.0, f32(i >> 1u) * 4.0 - 1.0, 0.0, 1.0);
}

@fragment
fn positions(@builtin(position) at: vec4f) -> @location(0) vec4f {
    return vec4f(floor(at.xy) / 255.0, 0.0, 1.0);
}
"#;
    let heap_wgsl = r#"enable wgpu_binding_array;
@group(0) @binding(0) var heap: binding_array<texture_2d_array<f32>, 4>;
@group(0) @binding(1) var<storage, read_write> points: array<vec4<u32>>;

// Replaces each point (heap index, x, y, layer) by the texel there.
@compute @workgroup_size(64)
fn main(@builtin(global_invocation_id) id: vec3<u32>) {
    if (id.x >= arrayLength(&points)) { return; }
    let p = points[id.x];
    points[id.x] = bitcast<vec4<u32>>(textureLoad(heap[p.x], p.yz, p.w, 0));
}
"#;
    let volume_wgsl = r#"
@group(0) @binding(0) var volume: texture_3d<f32>;
@group(0) @binding(1) var<storage, read_write> points: array<vec4<u32>>;

// Replaces each point (x, y, z, level) by the texel there.
@compute @workgroup_size(64)
fn main(@builtin(global_invocation_id) id: vec3<u32>) {
    if (id.x >= arrayLength(&points)) { return; }
    let p = points[id.x];
    points[id.x] = bitcast<vec4<u32>>(textureLoad(volume, p.xyz, p.w));
}
"#;
    let extended_wgsl = r#"
@group(0) @binding(0) var target_view: texture_storage_2d<rg16float, write>;

@compute @workgroup_size(1)
fn main() { textureStore(target_view, vec2(0, 0), vec4(1.)); }
"#;
    let triangles_wgsl = r#"
struct Vertex {
    @builtin(position) position: vec4<f32>,
    @location(0) color: vec4<f32>,
}

@vertex
fn mesh_triangles(@builtin(vertex_index) i: u32) -> Vertex {
    let t = f32(i / 3u);
    var corners = array(vec2(-1., -1.), vec2(0., -1.), vec2(-1., 0.5));
    let p = corners[i % 3u];
    return Vertex(vec4(p.x + t, p.y, 0., 1.), vec4(1. - t, t, 0., 1.));
}

@fragment
fn fs(v: Vertex) -> @location(0) vec4<f32> { return v.color; }
"#;
    use Specialization::{Baked, Native};
    for (name, wgsl, layouts, mode) in [
        ("baked_compute", compute_wgsl, &[][..], Baked),
        ("baked_atomic", atomic_wgsl, &[], Baked),
        ("baked_reduction", reduction_wgsl, &[], Baked),
        ("baked_buffer_reduction", buffer_reduction_wgsl, &[], Baked),
        ("baked_texels", texels_wgsl, &[], Baked),
        ("baked_constants", constants_wgsl, &[], Native),
        ("baked_heap", heap_wgsl, &[], Baked),
        ("baked_volume", volume_wgsl, &[], Baked),
        ("baked_extended", extended_wgsl, &[], Baked),
        ("baked_triangles", triangles_wgsl, &[&[][..]], Baked),
        ("baked_positions", positions_wgsl, &[&[][..]], Baked),
    ] {
        writeln!(
            generated,
            "pub(super) fn {name}() -> (&'static str, BakedVulkanShader) {{"
        )
        .unwrap();
        emit_shader(&mut generated, wgsl, layouts, mode);
        // Remove trailing comma after tuple so it returns a value expression.
        let trimmed = generated.trim_end_matches(",\n").len();
        generated.truncate(trimmed);
        generated.push_str("\n}\n");
    }
    let output = PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("baked.rs");
    std::fs::write(output, generated).unwrap();
}
