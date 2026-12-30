// game/render-core/src/shader.rs, game/math/src/mix.rs and game/2d/src/shader.rs
#ifndef EXACT_SPRITE_SHADER_H
#define EXACT_SPRITE_SHADER_H

#ifdef __METAL_VERSION__
typedef float2 vec2;
typedef float3 vec3;
typedef float4 vec4;
typedef uint4 uvec4;
typedef float4x4 mat4;
float uintBitsToFloat(uint bits) {
    return as_type<float>(bits);
}
uvec4 floatBitsToUint(vec4 value) {
    return as_type<uint4>(value);
}
uint floatBitsToUint(float value) {
    return as_type<uint>(value);
}
#endif

struct SpriteRecord {
    uint pose;
    uint payload;
    uint word0;
    uint word1;
    uint clip;
};

struct SpritePayload {
    vec4 a;
    vec4 b;
    vec2 c;
    uint aux;
    uint extra;
};

struct SpritePose {
    vec3 translation;
    vec4 rotation;
    vec3 scale;
};

// Round the square once in subnormal units, even on a GPU that flushes subnormals.
uint square_units(uint bits) {
    uint e = (bits >> 23u) & 255u;
    if (e >= 64u)
        return 0x800000u;
    if (e < 52u)
        return 0u;
    uint a = ((bits >> 12u) & 2047u) + 2048u;
    uint b = bits & 4095u;
    uint product = 2u * a * b;
    uint low = b * b + ((product & 4095u) << 12u);
    uint high = a * a + (product >> 12u) + (low >> 24u);
    uint shift = 127u - 2u * e;
    uint whole = high >> shift;
    uint midpoint = 1u << (shift - 1u);
    uint rest = high & (2u * midpoint - 1u);
    return whole + uint(rest > midpoint || (rest == midpoint && ((low & 0xffffffu) | (whole & 1u)) != 0u));
}

vec4 unit_rotation(vec4 q) {
    float squared = dot(q, q);
    if (abs(squared - 1.0f) <= 1e-5f)
        return q;
    if (squared < 4.0f * uintBitsToFloat(0x00800000u)) {
        uvec4 bits = floatBitsToUint(q);
        uint units =
            square_units(bits.x) + square_units(bits.y) + square_units(bits.z) + square_units(bits.w);
        if (units < 0x00800000u)
            return vec4(0, 0, 0, 1);
    }
    if (floatBitsToUint(squared) >= 0x7f800000u)
        return vec4(0, 0, 0, 1);
    // Below 2^-96, scale by 2^63 before normalizing.
    return normalize(squared < uintBitsToFloat(0x0f800000u) ? q * uintBitsToFloat(0x5f000000u) : q);
}

float pose_mix(float a, float b, float t) {
    if (t == 0.0f)
        return a;
    if (t == 1.0f)
        return b;
    bool far_end = abs(a) >= 1.0e38f || abs(b) >= 1.0e38f;
    float s = far_end ? 0.5f : 1.0f;
    return (a * s + (b * s - a * s) * t) * (far_end ? 2.0f : 1.0f);
}

vec3 pose_mix(vec3 a, vec3 b, float t) {
    return vec3(pose_mix(a.x, b.x, t), pose_mix(a.y, b.y, t), pose_mix(a.z, b.z, t));
}

uint pose_start(uint slot, uint instance_base) {
    uint index = slot >= 0x80000000u ? instance_base + (slot & 0x7fffffffu) : slot;
    return index * 10u;
}

vec4 sprite_position(mat4 view_proj, float phase, SpritePose before, SpritePose now, vec2 corner,
                     SpritePayload p, uint word) {
    vec2 local = (corner + vec2(0.5f) - p.a.zw) * p.a.xy + p.c;
    vec3 translation = pose_mix(before.translation, now.translation, phase);
    vec3 scale = pose_mix(before.scale, now.scale, phase);
    vec4 a = unit_rotation(before.rotation);
    vec4 b = unit_rotation(now.rotation);
    if (dot(a, b) < 0.0f)
        b = -b;
    vec4 rotation = normalize(a + (b - a) * phase);
    vec3 v = vec3(local, 0.0f) * scale;
    vec3 u = rotation.xyz;
    vec3 world = v + 2.0f * cross(u, cross(u, v) + rotation.w * v) + translation;
    vec4 clip = view_proj * vec4(world, 1.0f);

    // Each layer shifts reversed depth by 2^-22. Keep points inside the near plane there.
    float layer = float(clamp(int(word) >> 16, -127, 127));
    float z = clip.z * (1.0f + layer * (1.0f / 4194304.0f));
    clip.z = clip.z <= clip.w ? min(z, clip.w) : z;
    return clip;
}

vec2 sprite_uv(vec2 corner, SpritePayload p) {
    return mix(p.b.xy, p.b.zw, vec2(corner.x + 0.5f, 0.5f - corner.y));
}
#endif
