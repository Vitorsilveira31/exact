use super::*;
use crate::bake_platform;
use exact_gpu_manifest::gles::{Fact, Slot};

/// The one entry point of `wgsl`, through the bake and back from its artifact.
fn baked(wgsl: &str) -> GlesShader {
    let baked = bake_platform(wgsl, &[&[]], &Gles).unwrap();
    let entry = &baked.reflection.entries[0];
    GlesShader::decode(entry.stage, &baked.artifacts[0]).unwrap()
}

fn refused(wgsl: &str) -> String {
    bake_platform(wgsl, &[&[]], &Gles).unwrap_err()
}

fn slots(shader: &GlesShader) -> Vec<Slot> {
    let mut slots = shader.slots.clone();
    slots.sort_unstable();
    slots
}

const JOINTS: &str = "
    struct Weight { joints: u32, x: f32, y: f32, }
    struct Weights { stride: u32, values: array<Weight>, }
    @group(1) @binding(12) var<storage, read> rows: array<mat4x4f>;
    @group(1) @binding(13) var<storage, read> weights: Weights;
    @vertex fn vs(@builtin(vertex_index) v: u32) -> @builtin(position) vec4f {
        let w = weights.values[v];
        return rows[w.joints & 255u] * vec4f(w.x, w.y, 0.0, 1.0);
    }";

#[test]
fn storage_buffers_become_integer_textures() {
    let shader = baked(JOINTS);
    let glsl = &shader.glsl;
    assert!(!glsl.contains("buffer "), "{glsl}");
    assert_eq!(
        glsl.matches("uniform highp usampler2D").count(),
        2,
        "{glsl}"
    );
    // One read for each of the weight's three scalars and the matrix's four columns.
    assert_eq!(glsl.matches("texelFetch(").count(), 7, "{glsl}");
    assert!(shader.facts.is_empty());
    assert_eq!(
        slots(&shader),
        [Slot::Storage(0, (1, 13)), Slot::Storage(1, (1, 12))]
    );
}

/// ES joins a texture to one sampler and does not tell a shader its level count.
#[test]
fn a_texture_read_through_two_samplers_has_two_units_and_a_level_fact() {
    let shader = baked(
        "@group(0) @binding(0) var t: texture_2d_array<f32>;
        @group(0) @binding(1) var a: sampler;
        @group(0) @binding(2) var b: sampler;
        fn pick(t: texture_2d_array<f32>, uv: vec2f) -> vec4f {
            if (uv.x < 0.5) { return textureSampleLevel(t, a, uv, 0, 0.0); }
            return textureSampleLevel(t, b, uv, 0, f32(textureNumLevels(t) - 1u));
        }
        @fragment fn fs(@location(0) uv: vec2f) -> @location(0) vec4f { return pick(t, uv); }",
    );
    let read = |unit, sampler| Slot::Texture(unit, (0, 0), Some((0, sampler)));
    assert_eq!(slots(&shader), [read(16, 1), read(17, 2), Slot::Facts(12)]);
    assert_eq!(shader.facts, [Fact::Levels((0, 0))]);
    assert!(!shader.glsl.contains("textureQueryLevels"));
}

#[test]
fn a_loaded_depth_texture_is_read_as_a_float() {
    let shader = baked(
        "@group(0) @binding(0) var d: texture_depth_2d;
        @group(0) @binding(1) var s: sampler_comparison;
        @fragment fn fs(@builtin(position) p: vec4f) -> @location(0) vec4f {
            return vec4f(textureLoad(d, vec2i(p.xy), 0)) * textureSampleCompareLevel(d, s, p.xy, 0.5);
        }",
    );
    assert!(shader.glsl.contains("highp sampler2D "), "{}", shader.glsl);
    assert!(shader.glsl.contains("highp sampler2DShadow "));
}

#[test]
fn a_runtime_array_s_length_is_a_fact() {
    let shader = baked(
        "struct Rows { first: vec4f, rows: array<vec4f>, }
        @group(2) @binding(4) var<storage, read> r: Rows;
        @fragment fn fs() -> @location(0) vec4f { return vec4f(f32(arrayLength(&r.rows))); }",
    );
    assert_eq!(shader.facts, [Fact::Bytes((2, 4))]);
    assert!(shader.glsl.contains("- 16u) / 16u"), "{}", shader.glsl);
}

#[test]
fn seeded_what_es_cannot_do_is_refused_by_name() {
    let write = refused(
        "@group(0) @binding(3) var<storage, read_write> out: array<u32>;
        @fragment fn fs() -> @location(0) vec4f { out[0] = 1u; return vec4f(0.0); }",
    );
    assert!(
        write.contains("gles fs: group 0 binding 3 is a writable"),
        "{write}"
    );
    let compute = refused("@compute @workgroup_size(1) fn cull() {}");
    assert!(
        compute.contains("gles cull: the GLES target has no compute"),
        "{compute}"
    );
    let half = refused(
        "enable f16;
        @group(0) @binding(0) var<storage, read> h: array<vec4<f16>>;
        @fragment fn fs() -> @location(0) vec4f { return vec4f(h[0]); }",
    );
    assert!(half.contains("2-byte numbers"), "{half}");
    let length = refused(
        "enable f16;
        @group(0) @binding(0) var<storage, read> h: array<f16>;
        @fragment fn fs() -> @location(0) vec4f { return vec4f(f32(arrayLength(&h))); }",
    );
    assert!(length.contains("2-byte elements"), "{length}");
    // Seventeen textures are one more than ES 3.1 promises a stage.
    let many: String = (0..17)
        .map(|i| format!("@group(0) @binding({i}) var t{i}: texture_2d<f32>;\n"))
        .collect();
    let sum: Vec<_> = (0..17)
        .map(|i| format!("textureLoad(t{i}, vec2i(0), 0)"))
        .collect();
    let sum = sum.join(" + ");
    let many = refused(&format!(
        "{many}@fragment fn fs() -> @location(0) vec4f {{ return {sum}; }}"
    ));
    assert!(many.contains("16 texture units"), "{many}");
}

/// The two stages of a program never share a unit.
#[test]
fn a_fragment_stage_binds_its_own_units() {
    let shader = baked(
        "@group(0) @binding(0) var<storage, read> r: array<vec4f>;
        @group(0) @binding(1) var<uniform> u: vec4f;
        @fragment fn fs() -> @location(0) vec4f { return r[1] + u; }",
    );
    assert!(shader.slots.contains(&Slot::Storage(16, (0, 0))));
    assert!(shader.slots.contains(&Slot::Uniform(12, (0, 1))));
}

/// Twelve uniform blocks are all that ES 3.1 promises, so one that only an unused pointer
/// reads must not take a unit.
#[test]
fn a_resource_that_the_text_does_not_name_has_no_unit() {
    let used: String = (0..12)
        .map(|i| format!("@group(0) @binding({i}) var<uniform> u{i}: vec4f;\n"))
        .collect();
    let sum: Vec<_> = (0..12).map(|i| format!("u{i}")).collect();
    let sum = sum.join(" + ");
    let shader = baked(&format!(
        "{used}
        @group(1) @binding(0) var<uniform> at: vec4u;
        @group(1) @binding(1) var<storage, read> rows: array<vec4f>;
        @fragment fn fs() -> @location(0) vec4f {{
            let row = &rows[at.x + arrayLength(&rows)];
            return {sum};
        }}"
    ));
    let wanted: Vec<_> = (0..12).map(|i| Slot::Uniform(12 + i, (0, i))).collect();
    assert_eq!(slots(&shader), wanted);
    for unit in 12..24 {
        let binding = format!("binding = {unit})");
        assert_eq!(shader.glsl.matches(&binding).count(), 1, "{}", shader.glsl);
    }
    assert!(shader.facts.is_empty());
}

#[test]
fn default_override_is_resolved_before_gles_lowering() {
    let shader = baked(
        "override scale: f32 = 0.75;
         @vertex fn vs() -> @builtin(position) vec4f { return vec4f(scale); }",
    );
    assert!(shader.glsl.contains("0.75"), "{}", shader.glsl);
}

#[test]
fn a_forced_early_depth_test_reaches_the_text() {
    let shader = baked(
        "@fragment @early_depth_test(force) fn fs(@builtin(position) p: vec4f) -> @location(0) vec4f {
            if (p.x < 8.0) { discard; }
            return vec4f(1.0);
        }",
    );
    let glsl = &shader.glsl;
    assert!(glsl.contains("layout(early_fragment_tests) in;"), "{glsl}");
}
