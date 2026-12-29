use super::{metal::translate, reflect::Shader};
use exact_gpu_device::{BindingKind, VertexLayout, VertexStep};

#[test]
fn size_words_match_the_emitted_msl_struct() {
    let shader = Shader::parse(
        "
@group(0) @binding(7) var<storage,read> last_slot: array<f32>;
@group(0) @binding(1) var<storage,read> first_slot: array<f32>;
@vertex fn v(@builtin(vertex_index) i:u32)->@builtin(position) vec4f {
    return vec4f(last_slot[i]+first_slot[i]);
}",
    )
    .unwrap();
    let layouts = vec![
        VertexLayout {
            stride: 8,
            step: VertexStep::Vertex,
            attributes: vec![]
        };
        2
    ];
    let (sources, stages) = translate(&shader, &layouts).unwrap();
    let [msl] = &sources[..] else {
        panic!("one entry, one source")
    };
    let members = msl
        .split_once("struct _mslBufferSizes {")
        .unwrap()
        .1
        .split_once("};")
        .unwrap()
        .0;
    let fields: Vec<_> = members.split_whitespace().collect();
    assert_eq!(
        fields,
        [
            "uint",
            "size0;",
            "uint",
            "size1;",
            "uint",
            "buffer_size29;",
            "uint",
            "buffer_size28;"
        ]
    );
    assert_eq!(
        stages[0].pack_sizes_buffer(|slot| u64::from(slot) * 16),
        [16, 0, 464, 448]
    );
    assert!(msl.contains("[[buffer(30)]]"));
    assert!(msl.contains("_buffer_sizes.buffer_size29 / 8"));
}

fn sampled(kind: &str) -> String {
    format!(
        "@group(0) @binding(3) var tex: texture_2d<{kind}>;
         @fragment fn f() -> @location(0) vec4f {{
             return vec4f(textureLoad(tex, vec2i(0), 0));
         }}"
    )
}
type Classify = fn(
    naga::AddressSpace,
    &naga::TypeInner,
    u32,
    bool,
) -> Result<(BindingKind, u64), Option<&'static str>>;
/// Whether `classify` distinguishes float, uint, and signed integer sampled textures.
fn classifies_sampled_kinds(classify: Classify) -> bool {
    [
        ("f32", Ok((BindingKind::Texture, 0))),
        ("u32", Ok((BindingKind::TextureUint, 0))),
        ("i32", Err(None)),
    ]
    .into_iter()
    .all(|(kind, expected)| {
        let module = naga::front::wgsl::parse_str(&sampled(kind)).unwrap();
        let (_, var) = module.global_variables.iter().next().unwrap();
        classify(var.space, &module.types[var.ty].inner, 0, true) == expected
    })
}
/// The seed: a reflection that guesses a float texture for every sampled kind.
#[test]
fn seeded_a_reflection_that_guesses_float_for_every_sampled_kind_is_refused() {
    assert!(classifies_sampled_kinds(super::reflect::binding_kind));
    let guess: Classify = |space, ty, size, filtered| match ty {
        naga::TypeInner::Image {
            dim,
            arrayed,
            class: naga::ImageClass::Sampled { multi, .. },
        } => {
            let float = naga::TypeInner::Image {
                dim: *dim,
                arrayed: *arrayed,
                class: naga::ImageClass::Sampled {
                    kind: naga::ScalarKind::Float,
                    multi: *multi,
                },
            };
            super::reflect::binding_kind(space, &float, size, filtered)
        }
        _ => super::reflect::binding_kind(space, ty, size, filtered),
    };
    assert!(!classifies_sampled_kinds(guess));
}
#[test]
fn sampled_uint_texture_is_admitted_and_sint_is_refused() {
    let (_, reflection) = super::reflect::reflect_wgsl(&sampled("u32")).unwrap();
    assert_eq!(
        reflection.entries[0].bindings[0].kind,
        BindingKind::TextureUint
    );
    let err = super::reflect::reflect_wgsl(&sampled("i32")).unwrap_err();
    assert!(err.contains("Sint"), "{err}");
    assert!(
        err.contains("unsupported resource at group 0 binding 3"),
        "{err}"
    );
}

#[test]
fn compute_reflection_storage_textures_and_filterability_walk() {
    let wgsl = "
@group(0) @binding(0) var<storage, read_write> buf: array<u32>;
@group(0) @binding(1) var out_f16: texture_storage_2d<rgba16float, write>;
@group(0) @binding(2) var out_r32: texture_storage_2d<r32float, write>;
@group(0) @binding(3) var out_rgba8: texture_storage_2d<rgba8unorm, write>;
@group(0) @binding(4) var load_only: texture_2d<f32>;
@group(0) @binding(5) var filtered_via_helper: texture_2d<f32>;
@group(0) @binding(6) var filtered_via_arg: texture_2d<f32>;
@group(0) @binding(7) var samp: sampler;
@group(0) @binding(8) var uint_tex: texture_2d<u32>;

fn sample_global(uv: vec2f) -> vec4f {
    return textureSampleLevel(filtered_via_helper, samp, uv, 0.0);
}
fn sample_arg_inner(t: texture_2d<f32>, uv: vec2f) -> vec4f {
    return textureSampleLevel(t, samp, uv, 0.0);
}
fn sample_arg(t: texture_2d<f32>, uv: vec2f) -> vec4f {
    return sample_arg_inner(t, uv);
}

@compute @workgroup_size(8, 4, 1)
fn main(@builtin(global_invocation_id) gid: vec3u) {
    let a = textureLoad(load_only, vec2i(gid.xy), 0);
    let b = sample_global(vec2f(gid.xy));
    let c = sample_arg(filtered_via_arg, vec2f(gid.xy));
    let u = textureLoad(uint_tex, vec2i(gid.xy), 0).x;
    buf[gid.x] = u;
    textureStore(out_f16, vec2i(gid.xy), a + b + c);
    textureStore(out_r32, vec2i(gid.xy), vec4f(a.x, 0.0, 0.0, 1.0));
    textureStore(out_rgba8, vec2i(gid.xy), c);
}";
    let shader = Shader::parse(wgsl).unwrap();
    assert_eq!(shader.workgroup_sizes, [[8, 4, 1]]);
    let entry = &shader.reflection.entries[0];
    assert_eq!(entry.stage, exact_gpu_device::Stages::Compute);
    let kinds: Vec<_> = entry.bindings.iter().map(|b| (b.binding, b.kind)).collect();
    assert_eq!(
        kinds,
        vec![
            (0, BindingKind::StorageReadWrite),
            (1, BindingKind::StorageTextureWriteRgba16Float),
            (2, BindingKind::StorageTextureWriteR32Float),
            (3, BindingKind::StorageTextureWriteRgba8Unorm),
            (4, BindingKind::TextureUnfilterable),
            (5, BindingKind::Texture),
            (6, BindingKind::Texture),
            (7, BindingKind::Sampler),
            (8, BindingKind::TextureUint),
        ]
    );
    // Existing load-only float textures (like bloom.wgsl) reflect as TextureUnfilterable and
    // remain compatible with both Texture and TextureUnfilterable layouts.
    assert!(exact_gpu_manifest::binding_kind_compatible(
        BindingKind::Texture,
        BindingKind::TextureUnfilterable
    ));
    assert!(!exact_gpu_manifest::binding_kind_compatible(
        BindingKind::TextureUnfilterable,
        BindingKind::Texture
    ));

    // Read-write storage textures are explicitly refused by name.
    let rw_tex = "
@group(0) @binding(0) var rw: texture_storage_2d<rgba8unorm, read_write>;
@compute @workgroup_size(1)
fn main() {
    let v = textureLoad(rw, vec2i(0));
    textureStore(rw, vec2i(0), v);
}";
    let err = Shader::parse(rw_tex).err().unwrap();
    assert!(
        err.contains("read-write storage texture is unsupported; use write-only storage texture"),
        "{err}"
    );
}

#[test]
fn a_forced_early_depth_test_reaches_metal_and_vulkan() {
    let wgsl = "@fragment @early_depth_test(force)
        fn fs(@builtin(position) p: vec4f) -> @location(0) vec4f {
            if (p.x < 8.0) { discard; }
            return vec4f(1.0);
        }";
    let plain = wgsl.replace("@early_depth_test(force)", "");
    let metal = |wgsl: &str| {
        let source = &super::translate_metal(wgsl, &[]).unwrap().sources[0];
        source.contains("[[early_fragment_tests]]")
    };
    assert_eq!((metal(wgsl), metal(&plain)), (true, false));

    #[cfg(feature = "vulkan")]
    {
        // OpExecutionMode, its entry point, then EarlyFragmentTests.
        let vulkan = |wgsl: &str| {
            let shader = crate::reflect::Shader::parse(wgsl).unwrap();
            let words = &crate::vulkan::translate_modules(&shader).unwrap()[0];
            words.windows(3).any(|w| w[0] == 3 << 16 | 16 && w[2] == 9)
        };
        assert_eq!((vulkan(wgsl), vulkan(&plain)), (true, false));
    }
}

#[test]
fn compute_metal_translation_and_bake_and_vulkan_bake() {
    let wgsl = "
@group(0) @binding(0) var<storage, read_write> data: array<u32>;
@group(0) @binding(1) var out_tex: texture_storage_2d<rgba8unorm, write>;
@compute @workgroup_size(8, 2, 1)
fn cs(@builtin(global_invocation_id) id: vec3u) {
    let i = id.x;
    data[i] = data[i] + 1u;
    textureStore(out_tex, vec2i(id.xy), vec4f(1.0, 0.5, 0.25, 1.0));
}";
    let translation = super::translate_metal(wgsl, &[]).unwrap();
    assert_eq!(translation.stages.len(), 1);
    assert_eq!(translation.stages[0].workgroup_size, [8, 2, 1]);
    assert!(!translation.stages[0].has_vertex_pulling);
    assert!(translation.stages[0].needs_sizes_buffer);
    assert_eq!(translation.stages[0].sizes_buffer_fields, vec![Some(0)]);
    assert!(translation.sources[0].contains("kernel void"));

    #[cfg(target_os = "macos")]
    {
        let baked = super::bake_metal(
            wgsl,
            &[],
            exact_gpu_manifest::MetalTarget::MacOs,
            exact_gpu_manifest::MetalMathMode::DefaultFast,
        )
        .unwrap();
        assert_eq!(baked.stages[0].workgroup_size, [8, 2, 1]);
        let bytes =
            exact_gpu_manifest::encode_metal_manifest(std::slice::from_ref(&baked)).unwrap();
        assert_eq!(
            exact_gpu_manifest::decode_metal_manifest(&bytes).unwrap(),
            [baked]
        );
    }

    #[cfg(feature = "vulkan")]
    if let Ok(validator) = super::SpirvValidator::open(
        std::env::var_os("EXACT_SPIRV_VAL").unwrap_or_else(|| "spirv-val".into()),
    ) {
        let vk = super::bake_vulkan(wgsl, &[], &validator).unwrap();
        assert!(vk.vertex_layouts.is_empty());
        assert_eq!(
            exact_gpu_manifest::vulkan::spirv_compute_local_size(&vk.modules[0]).unwrap(),
            [8, 2, 1]
        );
        let bytes = exact_gpu_manifest::encode_vulkan_manifest(std::slice::from_ref(&vk)).unwrap();
        assert_eq!(
            exact_gpu_manifest::decode_vulkan_manifest(&bytes).unwrap(),
            [vk]
        );
    }
}

#[cfg(feature = "vulkan")]
#[test]
fn a_later_validator_is_taken_and_an_older_one_refused() {
    use crate::vulkan::{OLDEST, version};
    let taken = |line: &str| version(line.as_bytes()) >= Some(OLDEST);
    for line in [
        "SPIRV-Tools v2025.1 v2025.1.rc1-0-gabc\n",
        "SPIRV-Tools v2025.10 x",
        "SPIRV-Tools v2026.5 unknown hash",
        "SPIRV-Tools v2026.6-dev x",
    ] {
        assert!(taken(line), "{line}");
    }
    for line in [
        "SPIRV-Tools v2022.4 ndk-r24",
        "SPIRV-Tools v2024.9 x",
        "v2026.5",
        "",
    ] {
        assert!(!taken(line), "{line}");
    }
}

#[test]
fn filtering_is_specific_to_each_entry_and_helper_argument() {
    let shader = Shader::parse(
        "
@group(0) @binding(0) var a: texture_2d<f32>;
@group(0) @binding(1) var b: texture_2d<f32>;
@group(0) @binding(2) var s: sampler;
fn gather(t: texture_2d<f32>, samp: sampler) -> vec4f {
    return textureGather(0, t, samp, vec2f(0.0));
}
@fragment fn first() -> @location(0) vec4f {
    return gather(a, s) + textureLoad(b, vec2i(0), 0);
}
@fragment fn second() -> @location(0) vec4f {
    return gather(b, s) + textureLoad(a, vec2i(0), 0);
}",
    )
    .unwrap();
    use BindingKind::{Texture, TextureUnfilterable};
    let kinds = |i: usize| {
        shader.reflection.entries[i]
            .bindings
            .iter()
            .take(2)
            .map(|b| b.kind)
            .collect::<Vec<_>>()
    };
    assert_eq!(kinds(0), [Texture, TextureUnfilterable]);
    assert_eq!(kinds(1), [TextureUnfilterable, Texture]);
}

#[test]
fn workgroup_arrays_are_static_kernel_storage() {
    let translation = crate::translate_metal(
        "var<workgroup> tile: array<u32, 64>;
         @compute @workgroup_size(64) fn reduce(@builtin(local_invocation_index) i: u32) {
             tile[i] = i;
             workgroupBarrier();
         }",
        &[],
    )
    .unwrap();
    let source = &translation.sources[0];
    let (signature, body) = source
        .split_once("kernel void ")
        .unwrap()
        .1
        .split_once(") {")
        .unwrap();
    assert!(!signature.contains("threadgroup "), "{source}");
    assert!(body.contains("threadgroup ") && body.contains("threadgroup_barrier"));
}

#[test]
fn atomic_scratch_used_by_a_helper_is_local_to_its_entry() {
    let translation = crate::translate_metal(
        "var<workgroup> keys: array<atomic<u32>, 128>;
         fn claim(i:u32) { atomicExchange(&keys[i], 1u); }
         @compute @workgroup_size(8,8) fn mark(@builtin(local_invocation_index) i:u32) { claim(i); }
         @compute @workgroup_size(1) fn other() {}",
        &[],
    )
    .unwrap();
    let kernel = translation.sources[0].split_once("kernel void ").unwrap().1;
    let (args, body) = kernel.split_once(") {").unwrap();
    assert!(!args.contains("threadgroup "), "{kernel}");
    assert!(
        body.contains("threadgroup ") && body.contains("threadgroup_barrier"),
        "{kernel}"
    );
    assert!(
        !translation.sources[1]
            .split_once("kernel void ")
            .unwrap()
            .1
            .contains("threadgroup ")
    );
}

#[test]
fn volume_and_array_bakes_preserve_dimensions() {
    let wgsl = "
@group(0) @binding(0) var src: texture_3d<f32>;
@group(0) @binding(1) var s: sampler;
@group(0) @binding(2) var volume: texture_storage_3d<rgba16float, write>;
@group(0) @binding(3) var layers: texture_storage_2d_array<rgba8unorm, write>;
@group(0) @binding(4) var values: texture_2d_array<f32>;
@compute @workgroup_size(1)
fn copy_texel(@builtin(global_invocation_id) p: vec3u) {
    let c = textureSampleLevel(src, s, vec3f(0.5), 0.0);
    textureStore(volume, p, c);
    textureStore(layers, p.xy, p.z, c + textureLoad(values, vec2i(p.xy), i32(p.z), 0));
}";
    let translated = super::translate_metal(wgsl, &[]).unwrap();
    use BindingKind::{TextureArray, TextureArrayUnfilterable};
    use exact_gpu_manifest::binding_kind_compatible;
    let kind = translated.reflection.entries[0].bindings[4].kind;
    assert_eq!(kind, TextureArrayUnfilterable);
    assert!(binding_kind_compatible(TextureArray, kind));
    assert!(!binding_kind_compatible(kind, TextureArray));
    assert!(!binding_kind_compatible(
        BindingKind::TextureUnfilterable,
        kind
    ));
    assert!(translated.sources[0].contains("texture3d<"));
    assert!(translated.sources[0].contains("texture2d_array<"));
    #[cfg(target_os = "macos")]
    {
        let shader = super::bake_metal(
            wgsl,
            &[],
            exact_gpu_manifest::MetalTarget::MacOs,
            exact_gpu_manifest::MetalMathMode::DefaultFast,
        )
        .unwrap();
        let bytes =
            exact_gpu_manifest::encode_metal_manifest(std::slice::from_ref(&shader)).unwrap();
        assert_eq!(
            exact_gpu_manifest::decode_metal_manifest(&bytes).unwrap(),
            [shader]
        );
    }
    #[cfg(feature = "vulkan")]
    if let Some(path) = std::env::var_os("EXACT_SPIRV_VAL") {
        let shader =
            super::bake_vulkan(wgsl, &[], &super::SpirvValidator::open(path).unwrap()).unwrap();
        let bytes =
            exact_gpu_manifest::encode_vulkan_manifest(std::slice::from_ref(&shader)).unwrap();
        assert_eq!(
            exact_gpu_manifest::decode_vulkan_manifest(&bytes).unwrap(),
            [shader]
        );
    }
}
