#![cfg(not(exact_baked_shaders))]
use exact_gpu_bake::{SpirvValidator, bake_vulkan, translate_metal};
use exact_gpu_device::*;
use exact_gpu_primitives::TextureTable;

fn source() -> String {
    TextureTable::new(1, [3, 7, 4, 8, 2]).unwrap().wgsl()
        + r#"
@group(1) @binding(6) var filtering: sampler;
@group(1) @binding(0) var<storage,read_write> result: array<vec4f>;
@compute @workgroup_size(8)
fn run(@builtin(global_invocation_id) id: vec3u) {
    let a = exact_load_1_3(id.x, vec2i(0), 0, 0);
    let b = exact_sample_1_3(id.x, filtering, vec2f(0.5), 0, 0.0);
    result[id.x] = a + b;
}"#
}

#[test]
fn ordinary_bindings_preserve_order_and_shape() {
    assert!(TextureTable::new(0, []).is_err());
    assert!(TextureTable::new(1, [3, 7, 3]).is_err());
    let table = TextureTable::new(1, [3, 7, 4, 8, 2]).unwrap();
    let bindings = table.bindings(std::array::from_fn(|i| Handle::new(i as u32, 1)));
    let metal = translate_metal(&source(), &[]).unwrap();
    let reflected = &metal.reflection.entries[0].bindings;
    assert_eq!(reflected.len(), 7);
    for (i, layout) in table.layout(Stages::Compute).iter().enumerate() {
        assert_eq!(layout.binding, bindings[i].binding);
        assert_eq!(
            bindings[i].resource,
            BindingResource::Texture(Handle::new(i as u32, 1))
        );
        assert!(reflected.iter().any(|b| b.group == table.group()
            && b.binding == layout.binding
            && b.kind == layout.kind
            && b.visibility == layout.visibility));
    }
}

#[test]
#[ignore = "requires SPIRV-Tools 2025.1"]
fn portable_table_reflects_the_same_on_vulkan() {
    let validator = SpirvValidator::open(
        std::env::var_os("EXACT_SPIRV_VAL").unwrap_or_else(|| "spirv-val".into()),
    )
    .unwrap();
    let vk = bake_vulkan(&source(), &[&[]], &validator).unwrap();
    vk.verify().unwrap();
    assert_eq!(
        vk.reflection,
        translate_metal(&source(), &[]).unwrap().reflection
    );
}
