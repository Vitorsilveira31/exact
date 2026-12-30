// game/render-core/src/shader.rs and game/2d/src/shader.rs
#include <float.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"

enum { MAX_READS = 4 };

static const char globals[] =
    "struct ExactGlobals {\n"
    "    // The pass's camera: world to clip space.\n"
    "    view_proj: mat4x4f,\n"
    "    // The size of the pass's target, in pixels.\n"
    "    viewport: vec2f,\n"
    "    phase: f32,\n"
    "    instance_base: u32,\n"
    "    // The matrix each texture the pass reads was drawn through, in the order the\n"
    "    // pass names them.\n"
    "    reads: array<mat4x4f, ";

static const char records[] =
    "}\n"
    "struct ExactRecord {\n"
    "    pose: u32,\n"
    "    payload: u32,\n"
    "    word0: u32,\n"
    "    word1: u32,\n"
    "    clip: u32,\n"
    "}\n"
    "struct ExactPose {\n"
    "    translation: vec3f,\n"
    "    rotation: vec4f,\n"
    "    scale: vec3f,\n"
    "}\n"
    "@group(0) @binding(0) var<uniform> exact_globals: ExactGlobals;\n"
    "@group(0) @binding(1) var<storage, read> exact_pose_before: array<f32>;\n"
    "@group(0) @binding(2) var<storage, read> exact_pose_now: array<f32>;\n"
    "@group(0) @binding(3) var<storage, read> exact_records: array<ExactRecord>;\n"
    "@group(0) @binding(4) var<storage, read> exact_order: array<u32>;\n"
    "\n"
    "// The record an instance draws: instances are in draw order.\n"
    "fn exact_record(instance: u32) -> ExactRecord {\n"
    "    return exact_records[exact_order[instance]];\n"
    "}\n"
    "\n"
    "const exact_min_square = ";

static const char units[] =
    "u;\n"
    "\n"
    "// A component's square in units of the least subnormal, capped at the first\n"
    "// normal. Split the significand in halves to round its 48-bit square once.\n"
    "fn exact_square_units(bits: u32) -> u32 {\n"
    "    let e = (bits >> 23u) & 255u;\n"
    "    if (e >= 64u) { return exact_min_square; }\n"
    "    if (e < 52u) { return 0u; }\n"
    "    let a = ((bits >> 12u) & 2047u) + 2048u;\n"
    "    let b = bits & 4095u;\n"
    "    let cross_term = 2u * a * b;\n"
    "    let low = b*b + ((cross_term & 4095u) << 12u);\n"
    "    let high = a*a + (cross_term >> 12u) + (low >> 24u);\n"
    "    let shift = 127u - 2u*e;\n"
    "    let whole = high >> shift;\n"
    "    let half = 1u << (shift - 1u);\n"
    "    let rest = high & (2u*half - 1u);\n"
    "    return whole + u32(rest > half || (rest == half && ((low & 0xffffffu) | (whole & 1u)) != 0u));\n"
    "}\n"
    "\n"
    "fn exact_unit(q: vec4f) -> vec4f {\n"
    "    let squared = dot(q, q);\n"
    "    if (abs(squared - 1.0) <= bitcast<f32>(";

static const char poses[] =
    "u)) {\n"
    "        return q;\n"
    "    }\n"
    "    var direction = q;\n"
    "    if (squared < 0x1p-96f) {\n"
    "        direction = q * 0x1p63f;\n"
    "    }\n"
    "    if (squared < 4.0 * bitcast<f32>(exact_min_square)) {\n"
    "        let b = bitcast<vec4u>(q);\n"
    "        let units = exact_square_units(b.x) + exact_square_units(b.y)\n"
    "                  + exact_square_units(b.z) + exact_square_units(b.w);\n"
    "        if (units < exact_min_square) { return vec4f(0.0, 0.0, 0.0, 1.0); }\n"
    "    }\n"
    "    if (bitcast<u32>(squared) < 0x7f800000u) {\n"
    "        return normalize(direction);\n"
    "    }\n"
    "    return vec4f(0.0, 0.0, 0.0, 1.0);\n"
    "}\n"
    "\n"
    "// A slot's pose at the frame's phase between the last two ticks: translation and\n"
    "// scale by the number mix, rotation along the shorter arc.\n"
    "fn exact_pose(slot: u32) -> ExactPose {\n"
    "    var index = slot;\n"
    "    if (slot >= 0x80000000u) {\n"
    "        index = exact_globals.instance_base + (slot & 0x7fffffffu);\n"
    "    }\n"
    "    let i = index * 10u;\n"
    "    let phase = exact_globals.phase;\n"
    "    let t0 = vec3f(exact_pose_before[i], exact_pose_before[i + 1u], exact_pose_before[i + 2u]);\n"
    "    let t1 = vec3f(exact_pose_now[i], exact_pose_now[i + 1u], exact_pose_now[i + 2u]);\n"
    "    let r0 = exact_unit(vec4f(exact_pose_before[i + 3u], exact_pose_before[i + 4u],\n"
    "        exact_pose_before[i + 5u], exact_pose_before[i + 6u]));\n"
    "    var r1 = exact_unit(vec4f(exact_pose_now[i + 3u], exact_pose_now[i + 4u],\n"
    "        exact_pose_now[i + 5u], exact_pose_now[i + 6u]));\n"
    "    if (dot(r0, r1) < 0.0) {\n"
    "        r1 = -r1;\n"
    "    }\n"
    "    let s0 = vec3f(exact_pose_before[i + 7u], exact_pose_before[i + 8u], exact_pose_before[i + 9u]);\n"
    "    let s1 = vec3f(exact_pose_now[i + 7u], exact_pose_now[i + 8u], exact_pose_now[i + 9u]);\n"
    "    var pose: ExactPose;\n"
    "    pose.translation = exact_pose_mixes(t0, t1, phase);\n"
    "    pose.rotation = normalize(r0 + (r1 - r0) * phase);\n"
    "    pose.scale = exact_pose_mixes(s0, s1, phase);\n"
    "    return pose;\n"
    "}\n"
    "\n"
    "fn exact_pose_mixes(a: vec3f, b: vec3f, t: f32) -> vec3f {\n"
    "    return vec3f(exact_pose_mix(a.x, b.x, t), exact_pose_mix(a.y, b.y, t), exact_pose_mix(a.z, b.z, t));\n"
    "}\n"
    "\n"
    "// A point of a pose's space, in the world.\n"
    "fn exact_world(pose: ExactPose, local: vec3f) -> vec3f {\n"
    "    let v = local * pose.scale;\n"
    "    let u = pose.rotation.xyz;\n"
    "    return v + 2.0 * cross(u, cross(u, v) + pose.rotation.w * v) + pose.translation;\n"
    "}\n"
    "\n"
    "// A point of the world, in clip space. Depth is reversed: 1 nearest.\n"
    "fn exact_clip(world: vec3f) -> vec4f {\n"
    "    return exact_globals.view_proj * vec4f(world, 1.0);\n"
    "}\n";

// game/math/src/mix.rs. The shader key includes the spacing of shader_fns!'s typed WGSL.
static const char mix[] =
    "fn exact_pose_mix (a : f32, b : f32, t : f32) -> f32\n"
    "{\n"
    "    let low = (a <= - 1.0e38f) | (b <= - 1.0e38f); let far = low |\n"
    "    (a >= 1.0e38f) | (b >= 1.0e38f); let s = select(1.0f, 0.5f, far);\n"
    "    let mixed = (a * s + (b * s - a * s) * t) * select(1.0f, 2.0f, far);\n"
    "    return select(select(mixed, b, t == 1.0f), a, t == 0.0f);\n"
    "}\n";

// Both backdrops use Parts::default() with no extra layers, shape code or cutout.
static const char sprite[] =
    "struct Payload2d {\n"
    "    a: vec4f,\n"
    "    b: vec4f,\n"
    "    c: vec2f,\n"
    "    aux: u32,\n"
    "    extra: u32,\n"
    "}\n"
    "@group(1) @binding(0) var<storage, read> payloads_2d: array<Payload2d>;\n"
    "@group(1) @binding(1) var sprite_atlas: texture_2d<f32>;\n"
    "@group(1) @binding(2) var sprite_sampler: sampler;\n"
    "\n"
    "\n"
    "struct VertexOut {\n"
    "    @builtin(position) position: vec4f,\n"
    "    @location(0) uv_or_local: vec2f,\n"
    "    @location(1) colour: vec4f,\n"
    "    @location(2) @interpolate(flat) payload_index: u32,\n"
    "    @location(3) @interpolate(flat) meta_word: u32,\n"
    "}\n"
    "\n"
    "fn depth_2d(p: vec4f, word: u32) -> vec4f {\n"
    "    let z = p.z * (1.0 + f32(clamp(bitcast<i32>(word) >> 16u, -127, 127)) * 0x1p-22f);\n"
    "    return vec4f(p.xy, select(z, min(z, p.w), p.z <= p.w), p.w);\n"
    "}\n"
    "\n"
    "@vertex\n"
    "fn sprite_vertex(@location(0) corner: vec2f, @builtin(instance_index) instance: u32) -> VertexOut {\n"
    "    let record = exact_record(instance);\n"
    "    let p = payloads_2d[record.payload];\n"
    "    let pose = exact_pose(record.pose);\n"
    "    let kind = record.word1 & 0xfu;\n"
    "    var out: VertexOut;\n"
    "    if (kind <= 1u) {\n"
    "        let local = (vec2f(corner.x + 0.5, corner.y + 0.5) - p.a.zw) * p.a.xy + p.c;\n"
    "        out.position = exact_clip(exact_world(pose, vec3f(local, 0.0)));\n"
    "        out.uv_or_local = mix(p.b.xy, p.b.zw, vec2f(corner.x + 0.5, 0.5 - corner.y));\n"
    "    } \n"
    "    out.position = depth_2d(out.position, record.word1);\n"
    "    out.colour = unpack4x8unorm(record.word0);\n"
    "    out.payload_index = record.payload;\n"
    "    out.meta_word = record.word1;\n"
    "    return out;\n"
    "}\n"
    "\n"
    "\n"
    "@fragment\n"
    "fn sprite_fragment(in: VertexOut) -> @location(0) vec4f {\n"
    "    let kind = in.meta_word & 0xfu;\n"
    "    let blend = (in.meta_word >> 4u) & 0x3u;\n"
    "    \n"
    "    if (kind == 0u) {\n"
    "        let s = textureSampleLevel(sprite_atlas, sprite_sampler, in.uv_or_local, 0.0) * in.colour;\n"
    "        return select(s, vec4f(s.rgb, 1.0), blend == 0u);\n"
    "    }\n"
    "\n"
    "return vec4f(0.0);\n"
    "}\n";

static unsigned bits(float value) {
    return (union { float value; uint32_t bits; }){.value = value}.bits;
}

char *game_assemble_wgsl(const char *body, bool with_time) {
    static const char clock[] = "    time: vec4u,\n";
    // Each unsigned decimal takes at most ten bytes.
    size_t capacity = sizeof globals + sizeof records + sizeof units + sizeof poses + sizeof mix +
                      sizeof clock + strlen(body) + 30;
    char *source = malloc(capacity);
    if (!source)
        return nullptr;
    int count = snprintf(source, capacity, "%s%u>,\n%s%s%u%s%u%s%s\n%s", globals, (unsigned)MAX_READS,
                         with_time ? clock : "", records, bits(FLT_MIN), units, bits(1e-5f), poses, mix, body);
    if (count < 0 || (size_t)count >= capacity) {
        free(source);
        return nullptr;
    }
    return source;
}

char *backdrop_wgsl(const char *repo_root) {
    (void)repo_root;
    return game_assemble_wgsl(sprite, false);
}
