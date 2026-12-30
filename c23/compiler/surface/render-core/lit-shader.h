// game/3d/src/{lit,model,model_sampling,shadow,clusters,effects,dither_depth,pane}.wgsl
#ifndef EXACT_LIT_SHADER_H
#define EXACT_LIT_SHADER_H
#include "sprite-shader.h"

#if !defined(EXACT_ENTRY) || EXACT_ENTRY < 0 || EXACT_ENTRY > 13
#error Select a Plant Life solid entry
#endif

#define LIT_VERTEX (EXACT_ENTRY == 0 || EXACT_ENTRY == 12 || EXACT_ENTRY == 13)
#define LIT_SUN (EXACT_ENTRY == 6 || EXACT_ENTRY == 7 || EXACT_ENTRY == 9)
#define LIT_BLEND (EXACT_ENTRY == 8 || EXACT_ENTRY == 9)
#define LIT_CUTOUT (EXACT_ENTRY == 2 || EXACT_ENTRY == 3 || EXACT_ENTRY == 7 || EXACT_ENTRY == 11)
#define LIT_DEPTH (EXACT_ENTRY == 3 || EXACT_ENTRY == 10 || EXACT_ENTRY == 11)
#define LIT_SHADE (!LIT_VERTEX && !LIT_DEPTH && EXACT_ENTRY != 4 && EXACT_ENTRY != 5)
#define LIT_PICTURES (LIT_SHADE || LIT_CUTOUT)
#define LIT_PAYLOADS (EXACT_ENTRY != 4 && EXACT_ENTRY != 13)
#define LIT_ATMO 236u
#define LIT_PI 3.14159265f

#ifdef __METAL_VERSION__
typedef uint2 uvec2;
#define dFdx dfdx
#define dFdy dfdy
#define inversesqrt rsqrt
#define LIT_POSITION [[position]]
#define LIT_LOC(x) [[user(locn##x)]]
#define LIT_FLAT(x) [[user(locn##x), flat]]
#else
#define LIT_POSITION
#define LIT_LOC(x)
#define LIT_FLAT(x)
#endif

struct LitOut {
    vec4 position LIT_POSITION;
    vec3 world LIT_LOC(0);
    vec3 normal LIT_LOC(1);
    vec4 colour LIT_LOC(2);
    uint material LIT_FLAT(3);
    vec2 uv LIT_LOC(4);
    uint over LIT_FLAT(5);
};

struct Globals {
    mat4 view_proj;
    vec2 viewport;
    float phase;
    uint instance_base;
    mat4 reads[4];
    uvec4 clock_tick;
};
struct LitPayload { vec4 v[8]; };
struct LitLamp { vec4 position, colour, direction, cone; };
struct LitGrid {
    vec4 eye, forward, lens, splits;
    vec4 ends[6];
};

#ifdef __METAL_VERSION__
struct LitSizes {
    uint before, now, records, order, payloads, grid_bytes, lamps, vertices;
};
static_assert(sizeof(Globals) == 352, "Lit pass uniform");
static_assert(sizeof(LitPayload) == 128 && sizeof(LitLamp) == 64 && sizeof(LitGrid) == 160, "Lit buffers");
#define LIT_TEXTURE texture2d_array<float>
#define CLIP(mask) if (mask) discard_fragment()
#else
#if EXACT_ENTRY != 3 && EXACT_ENTRY != 4
layout(set = 0, binding = 0, std140) uniform Pass { Globals globals; };
#endif
#if LIT_VERTEX
layout(set = 0, binding = 1, std430) readonly buffer Before { float before[]; };
layout(set = 0, binding = 2, std430) readonly buffer Now { float now[]; };
layout(set = 0, binding = 3, std430) readonly buffer Records { SpriteRecord records[]; };
layout(set = 0, binding = 4, std430) readonly buffer Order { uint order[]; };
#endif
#if LIT_PAYLOADS
layout(set = 1, binding = 0, std430) readonly buffer Materials { LitPayload payloads[]; };
#endif
#if LIT_PICTURES
layout(set = 1, binding = 2) uniform texture2DArray pic0;
layout(set = 1, binding = 3) uniform texture2DArray pic1;
layout(set = 1, binding = 4) uniform texture2DArray pic2;
layout(set = 1, binding = 5) uniform texture2DArray pic3;
layout(set = 1, binding = 6) uniform texture2DArray pic4;
layout(set = 1, binding = 7) uniform texture2DArray pic5;
layout(set = 1, binding = 8) uniform sampler wrap_sampler;
layout(set = 1, binding = 9) uniform sampler edge_sampler;
#endif
#if LIT_SHADE
layout(set = 1, binding = 10, std430) readonly buffer Grid { LitGrid grid; uvec4 cells[]; };
layout(set = 1, binding = 11, std430) readonly buffer Lamps { LitLamp lamps[]; };
#endif
#if LIT_SUN
layout(set = 1, binding = 1) uniform samplerShadow light_sampler;
layout(set = 2, binding = 0) uniform texture2D sun0;
layout(set = 2, binding = 1) uniform texture2D sun1;
#endif
#define LIT_TEXTURE texture2DArray
#define CLIP(mask) if (mask) discard
#endif

// MSL passes a stage's resources as parameters. GLSL binds them by set and slot.
#ifdef __METAL_VERSION__
struct LitStage {
#if EXACT_ENTRY != 3 && EXACT_ENTRY != 4
    constant Globals *pass;
#define globals (*pass)
#endif
    constant LitSizes *sizes;
#if LIT_VERTEX
    device const float *before;
    device const float *now;
    device const SpriteRecord *records;
    device const uint *order;
#endif
#if LIT_PAYLOADS
    device const LitPayload *payloads;
#endif
#if LIT_PICTURES
    LIT_TEXTURE pic0, pic1, pic2, pic3, pic4, pic5;
    sampler wrap_sampler, edge_sampler;
#endif
#if LIT_SHADE
    device const LitGrid *light_grid;
    device const uint4 *cells;
    device const LitLamp *lamps;
#define grid (*light_grid)
#endif
#if LIT_SUN
    sampler light_sampler;
    depth2d<float> sun0, sun1;
#endif
#endif

#if LIT_PAYLOADS
LitPayload payload(uint i) {
#ifdef __METAL_VERSION__
    return payloads[min(i, sizes->payloads / 128u - 1u)];
#else
    return payloads[min(i, uint(payloads.length()) - 1u)];
#endif
}
#endif

#if EXACT_ENTRY != 4 && EXACT_ENTRY != 3
float lit_det(vec3 a, vec3 b, vec3 c) {
    return dot(a, cross(b, c));
}

vec4 lit_cross4(vec4 a, vec4 b, vec4 c) {
    return vec4(lit_det(a.yzw, b.yzw, c.yzw), -lit_det(a.xzw, b.xzw, c.xzw),
                lit_det(a.xyw, b.xyw, c.xyw), -lit_det(a.xyz, b.xyz, c.xyz));
}

vec4 lit_eye() {
    mat4 m = transpose(globals.view_proj);
    vec4 e = lit_cross4(m[0], m[1], m[3]);
    return dot(m[2], e) < 0.0f ? -e : e;
}

vec4 lit_point(mat4 m, float x, float y, float z) {
    vec4 p = lit_cross4(m[0] - x * m[3], m[1] - y * m[3], m[2] - z * m[3]);
    return dot(m[3], p) < 0.0f ? -p : p;
}

#if LIT_PAYLOADS
float seconds() {
    uvec4 k = globals.clock_tick;
    return (float(k.x) + float(k.z) / 256.0f) / max(payload(LIT_ATMO).v[2].w, 1.0f);
}
#endif
#endif

#if LIT_VERTEX
SpritePose pose(uint start, bool previous) {
#ifdef __METAL_VERSION__
    uint last = (previous ? sizes->before : sizes->now) / 4u - 1u;
#else
    uint last = uint(previous ? before.length() : now.length()) - 1u;
#endif
    SpritePose p;
    for (uint i = 0u; i < 3u; ++i) {
        uint t = min(start + i, last);
        uint s = min(start + 7u + i, last);
        p.translation[i] = previous ? before[t] : now[t];
        p.scale[i] = previous ? before[s] : now[s];
    }
    for (uint i = 0u; i < 4u; ++i) {
        uint q = min(start + 3u + i, last);
        p.rotation[i] = previous ? before[q] : now[q];
    }
    return p;
}

bool mirrors(vec3 s) {
    return (s.x < 0.0f) != ((s.y < 0.0f) != (s.z < 0.0f));
}

vec3 rotated(vec4 q, vec3 v) {
    return v + 2.0f * cross(q.xyz, cross(q.xyz, v) + q.w * v);
}

#if LIT_PAYLOADS
vec3 wind_offset(vec3 origin, float y, float amplitude) {
    vec4 wind = payload(LIT_ATMO).v[0];
    if (amplitude <= 0.0f || wind.z <= 0.0f || y <= 0.0f)
        return vec3(0);
    float phase = seconds() * max(wind.w, 0.1f) + origin.x * 0.47f + origin.z * 0.63f;
    float wave = sin(phase) + 0.35f * sin(phase * 2.31f + 1.17f);
    float bend = amplitude * wind.z * y * sqrt(y) * wave;
    return vec3(wind.x * bend, -abs(bend) * 0.12f, wind.y * bend);
}

float elapsed_ticks(uint start_lo, uint start_hi) {
    uvec4 k = globals.clock_tick;
    uint lo = k.x - start_lo;
    uint hi = k.y - start_hi - uint(k.x < start_lo);
    return hi >= 0x80000000u ? 0.0f : float(lo) + float(hi) * 4294967296.0f + float(k.z) / 256.0f;
}
#endif

LitOut transform_solid(vec3 at, vec3 normal, vec4 colour, vec2 uv, uint instance) {
#ifdef __METAL_VERSION__
    uint index = order[min(instance, sizes->order / 4u - 1u)];
    SpriteRecord rec = records[min(index, sizes->records / 20u - 1u)];
#else
    uint index = order[min(instance, uint(order.length()) - 1u)];
    SpriteRecord rec = records[min(index, uint(records.length()) - 1u)];
#endif
    uint start = pose_start(rec.pose, globals.instance_base);
    SpritePose a = pose(start, true), b = pose(start, false);
    vec4 q0 = unit_rotation(a.rotation), q1 = unit_rotation(b.rotation);
    if (dot(q0, q1) < 0.0f)
        q1 = -q1;
    vec4 q = normalize(q0 + (q1 - q0) * globals.phase);
    vec3 t = pose_mix(a.translation, b.translation, globals.phase);
    vec3 s = mirrors(a.scale) != mirrors(b.scale) ? b.scale : pose_mix(a.scale, b.scale, globals.phase);
    LitOut result;
    result.colour = colour;
    result.uv = uv;
    result.over = 0u;
    bool culled = false;
    vec3 displacement = vec3(0);
#if EXACT_ENTRY == 0
    result.material = rec.payload;
    displacement = wind_offset(t, at.y, payload(rec.payload).v[7].x);
#elif EXACT_ENTRY == 12
    result.material = rec.word0;
    if ((rec.word1 & 0x80000000u) != 0u)
        result.over = rec.payload;
    if (result.over != 0u) {
        LitPayload o = payload(result.over);
        uint flags = uint(o.v[3].x);
        if ((flags & 16u) != 0u) {
            float elapsed = elapsed_ticks(floatBitsToUint(o.v[5].x), floatBitsToUint(o.v[5].y));
            float growth = clamp(elapsed / max(o.v[5].z, 1.0f), 0.0f, 1.0f);
            at *= mix(o.v[5].w, o.v[6].x, growth);
        }
        if ((flags & 32u) != 0u)
            displacement = wind_offset(t, at.y, o.v[4].y);
        vec4 eye = lit_eye();
        if (eye.w > 0.0f) {
            float d = distance(t, eye.xyz / eye.w);
            culled = (o.v[6].y > 0.0f && d > o.v[6].y) || (o.v[6].z > 0.0f && d < o.v[6].z * 0.85f);
        }
    }
#else
    result.material = 1u;
#endif
    result.world = rotated(q, at * s) + t + displacement;
    result.position = culled ? vec4(0, 0, 0, 1) : globals.view_proj * vec4(result.world, 1);
    result.normal = rotated(q, normal * vec3(s.y * s.z, s.x * s.z, s.x * s.y) * (mirrors(s) ? -1.0f : 1.0f));
    return result;
}
#endif

#if LIT_PICTURES
float model_axis(float value, uint mode, float size) {
    if (mode == 1u)
        return fract(value);
    float folded = mode == 2u ? 1.0f - abs(fract(value * 0.5f) * 2.0f - 1.0f) : value;
    return clamp(folded, 0.5f / size, 1.0f - 0.5f / size);
}

vec4 model_pixel(LIT_TEXTURE t, vec2 pixel, uint address, uint layer, float mip, float size) {
    vec2 uv = vec2(model_axis(pixel.x / size, address & 3u, size), model_axis(pixel.y / size, address >> 2u, size));
#ifdef __METAL_VERSION__
    return t.sample(edge_sampler, uv, layer, level(mip));
#else
    return textureLod(sampler2DArray(t, edge_sampler), vec3(uv, layer), mip);
#endif
}

vec4 model_level(LIT_TEXTURE t, vec2 uv, uint address, uint layer, float mip) {
#ifdef __METAL_VERSION__
    float size = float(t.get_width(uint(mip)));
#else
    float size = float(textureSize(t, int(mip)).x);
#endif
    vec2 pixel = uv * size - 0.5f;
    vec2 base = floor(pixel) + 0.5f;
    vec2 f = fract(pixel);
    vec4 a = model_pixel(t, base, address, layer, mip, size);
    vec4 b = model_pixel(t, base + vec2(1, 0), address, layer, mip, size);
    vec4 c = model_pixel(t, base + vec2(0, 1), address, layer, mip, size);
    vec4 d = model_pixel(t, base + 1.0f, address, layer, mip, size);
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

vec4 model_sample(LIT_TEXTURE t, vec2 uv, uint word, vec2 dx, vec2 dy) {
    uint layer = (word >> 4u) & 255u;
    uint address = word & 15u;
#ifdef __METAL_VERSION__
    if (address == 0u)
        return t.sample(edge_sampler, uv, layer, gradient2d(dx, dy));
    if (address == 5u)
        return t.sample(wrap_sampler, uv, layer, gradient2d(dx, dy));
    float size = float(t.get_width());
    float top = float(t.get_num_mip_levels() - 1u);
#else
    if (address == 0u)
        return textureGrad(sampler2DArray(t, edge_sampler), vec3(uv, layer), dx, dy);
    if (address == 5u)
        return textureGrad(sampler2DArray(t, wrap_sampler), vec3(uv, layer), dx, dy);
    float size = float(textureSize(t, 0).x);
    float top = float(textureQueryLevels(t) - 1);
#endif
    float footprint = max(dot(dx * size, dx * size), dot(dy * size, dy * size));
    float lod = clamp(0.5f * log2(max(footprint, 1.0f)), 0.0f, top);
    float low = floor(lod);
    return mix(model_level(t, uv, address, layer, low),
               model_level(t, uv, address, layer, min(low + 1.0f, top)), fract(lod));
}

vec4 model_texel(vec2 uv, float slot, vec2 dx, vec2 dy) {
    uint word = uint(slot);
    switch (word >> 12u) {
    case 1u: return model_sample(pic0, uv, word, dx, dy);
    case 2u: return model_sample(pic1, uv, word, dx, dy);
    case 3u: return model_sample(pic2, uv, word, dx, dy);
    case 4u: return model_sample(pic3, uv, word, dx, dy);
    case 5u: return model_sample(pic4, uv, word, dx, dy);
    case 6u: return model_sample(pic5, uv, word, dx, dy);
    default: return vec4(1);
    }
}

LitPayload model_material(LitOut item) {
    LitPayload m = payload(item.material);
    if (item.over != 0u) {
        LitPayload o = payload(item.over);
        if (o.v[2].w < 0.0f || m.v[2].w == o.v[2].w) {
            uint flags = uint(o.v[3].x);
            if ((flags & 1u) != 0u)
                m.v[0] = o.v[0];
            if ((flags & 2u) != 0u)
                m.v[1].rgb = o.v[1].rgb;
            if ((flags & 4u) != 0u)
                m.v[1].w = o.v[1].w;
            if ((flags & 8u) != 0u)
                m.v[2].x = o.v[2].x;
        }
    }
    return m;
}

vec4 model_picture(LitOut item) {
    vec4 p = payload(item.material).v[3];
    return model_texel(item.uv, p.x * 4096.0f + p.y * 16.0f + p.z, dFdx(item.uv), dFdy(item.uv));
}

bool kept(LitOut item) {
    float opacity = model_material(item).v[0].a * model_picture(item).a * item.colour.a;
    return opacity >= payload(item.material).v[2].y;
}
#endif

#if LIT_SHADE || EXACT_ENTRY == 10 || EXACT_ENTRY == 11
bool masked(LitOut item) {
    float opacity = 1.0f + payload(item.material).v[7].z;
    if (item.over != 0u) {
        LitPayload o = payload(item.over);
        if ((uint(o.v[3].x) & 128u) != 0u)
            opacity = min(opacity, o.v[3].w);
        float max_d = o.v[6].y, min_d = o.v[6].z;
        if (max_d > 0.0f || min_d > 0.0f) {
            vec4 e = lit_eye();
            if (e.w > 0.0f) {
                float d = distance(item.world, e.xyz / e.w);
                if (max_d > 0.0f && d > max_d * 0.85f)
                    opacity *= clamp((max_d - d) / max(max_d * 0.15f, 0.001f), 0.0f, 1.0f);
                if (min_d > 0.0f && d < min_d)
                    opacity *= clamp((d - min_d * 0.85f) / max(min_d * 0.15f, 0.001f), 0.0f, 1.0f);
            }
        }
    }
    if (opacity >= 0.999f)
        return false;
    uvec2 px = uvec2(item.position.xy) & uvec2(3u);
    // Four rows of the 4x4 ordered threshold matrix, in sixteenths.
    uvec4 table = uvec4(0x0b030901u, 0x070f050du, 0x0a020c04u, 0x060e0810u);
    uint threshold = (table[px.y] >> (8u * px.x)) & 255u;
    return opacity <= float(threshold) / 16.0f;
}
#endif

#if LIT_DEPTH
void depth_fragment(LitOut item) {
#if LIT_CUTOUT
    CLIP(!kept(item));
#endif
#if EXACT_ENTRY != 3
    CLIP(masked(item));
#endif
}
#endif

#if LIT_SHADE || EXACT_ENTRY == 5
vec3 lit_sky(vec3 d) {
    LitPayload l = payload(0u);
    return mix(l.v[5].rgb, d.y >= 0.0f ? l.v[4].rgb : l.v[6].rgb, sqrt(abs(d.y)));
}

float hash2(vec2 p) {
    return fract(sin(dot(p, vec2(127.1f, 311.7f))) * 43758.5453123f);
}

float fbm2(vec2 p) {
    float sum = 0.0f, amplitude = 0.5f;
    for (int j = 0; j < 3; ++j) {
        vec2 i = floor(p), f = fract(p);
        vec2 u = f * f * (3.0f - 2.0f * f);
        float a = mix(hash2(i), hash2(i + vec2(1, 0)), u.x);
        float b = mix(hash2(i + vec2(0, 1)), hash2(i + vec2(1, 1)), u.x);
        sum += amplitude * mix(a, b, u.y);
        p = vec2(p.x * 1.62f - p.y * 1.24f, p.x * 1.24f + p.y * 1.62f) + vec2(17.3f, 9.7f);
        amplitude *= 0.5f;
    }
    return sum;
}

vec3 clouds(vec3 d) {
    LitPayload a = payload(LIT_ATMO);
    float coverage = a.v[4].x;
    if (coverage <= 0.001f || d.y <= 0.008f)
        return vec3(0);
    vec2 wind = normalize(a.v[0].xy + vec2(1e-4f, 0));
    float scale = max(a.v[4].w, 0.05f);
    vec2 uv = d.xz / (d.y + 0.15f) * (scale * 1.35f) + wind * (seconds() * a.v[4].z);
    float density = fbm2(uv);
    float threshold = mix(0.66f, 0.30f, clamp(coverage, 0.0f, 1.0f));
    float band = max(max(a.v[4].y, 0.08f) * 0.34f, 0.04f);
    float mask = smoothstep(threshold, threshold + band, density) * smoothstep(0.01f, 0.11f, d.y);
    if (mask <= 0.001f)
        return vec3(0);
    LitPayload l = payload(0u);
    vec2 sun_h = normalize(l.v[0].xz + vec2(1e-4f, 0));
    float toward = fbm2(uv + sun_h * 0.18f);
    float lit = clamp(0.48f + (density - toward) * 2.2f, 0.08f, 1.0f);
    float forward = pow(max(dot(d, l.v[0].xyz), 0.0f), 5.0f);
    vec3 sky = max(l.v[4].rgb, l.v[5].rgb);
    float lum = max(sky.r, max(sky.g, sky.b));
    vec3 bright = l.v[1].rgb * (lum * (1.85f + 0.90f * forward));
    vec3 shadow = mix(l.v[4].rgb, l.v[5].rgb, 0.45f) * 0.72f;
    return (mix(shadow, bright, lit) - lit_sky(d)) * (mask * 0.85f);
}
#endif

#if EXACT_ENTRY == 5
vec4 sky_fragment(vec2 position) {
    float x = position.x / globals.viewport.x * 2.0f - 1.0f;
    float y = 1.0f - position.y / globals.viewport.y * 2.0f;
    mat4 m = transpose(globals.view_proj);
    vec4 p = lit_point(m, x, y, 0.0f);
    vec4 q = lit_point(m, x, y, 1.0f);
    vec3 d = normalize(p.xyz * q.w - q.xyz * p.w);
    LitPayload l = payload(0u);
    vec4 dusk = payload(LIT_ATMO).v[1];
    vec3 c = lit_sky(d);
    if (dusk.w > 0.001f) {
        float band = exp(-abs(d.y) * 7.5f);
        vec3 sun_h = normalize(vec3(l.v[0].x + 1e-5f, 0, l.v[0].z));
        vec3 dir_h = normalize(vec3(d.x + 1e-5f, 0, d.z));
        float alignment = pow(max(dot(dir_h, sun_h), 0.0f), 2.5f);
        c += dusk.rgb * (dusk.w * band * (0.28f + 0.72f * alignment));
    }
    c += clouds(d);
    if (l.v[0].w > 0.0f && l.v[1].w > 0.0f && dot(d, l.v[0].xyz) > cos(l.v[1].w))
        c += l.v[1].rgb * l.v[0].w / (LIT_PI * l.v[1].w * l.v[1].w);
    return vec4(min(c, vec3(60000)), 1);
}
#endif

#if LIT_SUN
float light_sample(uint i, vec2 uv, float z) {
#ifdef __METAL_VERSION__
    if (i == 0u)
        return sun0.sample_compare(light_sampler, uv, z, level(0.0f));
    return sun1.sample_compare(light_sampler, uv, z, level(0.0f));
#else
    if (i == 0u)
        return textureLod(sampler2DShadow(sun0, light_sampler), vec3(uv, z), 0.0f);
    return textureLod(sampler2DShadow(sun1, light_sampler), vec3(uv, z), 0.0f);
#endif
}

float lit_shadow(LitOut item, vec3 n) {
    if (payload(item.material).v[2].z != 0.0f)
        return 1.0f;
#ifdef __METAL_VERSION__
    float size = float(sun0.get_width());
#else
    float size = float(textureSize(sun0, 0).x);
#endif
    float cosine = clamp(dot(n, payload(0u).v[0].xyz), 0.0f, 1.0f);
    float lean = 1.5f + sqrt(1.0f - cosine * cosine);
    float margin = 2.0f / size;
    for (uint i = 0u; i < 2u; ++i) {
        mat4 m = globals.reads[i];
        float texel = 2.0f / (length(vec3(m[0].x, m[1].x, m[2].x)) * size);
        vec4 clip_pos = m * vec4(item.world + n * texel * lean, 1);
        vec2 uv = clip_pos.xy * vec2(0.5f, -0.5f) + 0.5f;
        if (min(uv.x, uv.y) >= margin && max(uv.x, uv.y) <= 1.0f - margin
            && clip_pos.z >= 0.0f && clip_pos.z <= 1.0f) {
            float d = 0.5f / size;
            float lo = light_sample(i, uv + vec2(-d, -d), clip_pos.z) + light_sample(i, uv + vec2(d, -d), clip_pos.z);
            float hi = light_sample(i, uv + vec2(-d, d), clip_pos.z) + light_sample(i, uv + vec2(d, d), clip_pos.z);
            return 0.25f * (lo + hi);
        }
    }
    return 1.0f;
}
#endif

#if LIT_SHADE
vec3 lit_hemisphere(float y) {
    LitPayload l = payload(0u);
    return mix(l.v[6].rgb, (l.v[4].rgb + l.v[5].rgb) * 0.5f, 0.5f + 0.5f * y);
}

vec2 lit_env(float rough, float nv) {
    mat4 energy = mat4(vec4(1.01113f, -0.05792f, 0.05971f, -0.01792f),
                       vec4(-0.63757f, 3.07180f, -5.74946f, 0.67214f),
                       vec4(1.07564f, -7.99081f, 13.19774f, -2.37705f),
                       vec4(-0.41998f, 4.57494f, -4.48335f, -2.54397f));
    mat4 bias = mat4(vec4(1.10273f, -3.00517f, 2.79416f, -0.83250f),
                     vec4(-0.58102f, 4.84396f, -9.30897f, 5.02069f),
                     vec4(0.50836f, -3.63988f, 3.88739f, 0.19293f),
                     vec4(-0.02915f, 2.77407f, -1.70233f, 0.31068f));
    float t = nv / (nv + rough * rough);
    vec4 r = vec4(1, rough, rough * rough, rough * rough * rough);
    vec4 p = vec4(1, t, t * t, t * t * t);
    float k = 1.0f - nv;
    float e = clamp(dot(r, energy * p), 0.0f, 1.0f);
    float b = clamp(k * k * k * k * k * dot(r, bias * p), 0.0f, e);
    return vec2(e - b, b);
}

float fresnel(float x) {
    float k = 1.0f - x;
    float k2 = k * k;
    return 0.04f + 0.96f * k2 * k2 * k;
}

vec3 direct(vec3 n, vec3 v, vec3 l, vec3 lux, vec3 base, float metallic, float alpha) {
    float nl = dot(n, l);
    if (nl <= 0.0f)
        return vec3(0);
    vec3 h = normalize(l + v);
    float nv = max(dot(n, v), 1e-4f);
    float nh = max(dot(n, h), 0.0f);
    float k = 1.0f - max(dot(v, h), 0.0f);
    float a2 = alpha * alpha;
    float dd = nh * nh * (a2 - 1.0f) + 1.0f;
    float distribution = a2 / (LIT_PI * dd * dd);
    float visibility = 0.5f / (nl * sqrt(nv * nv * (1.0f - a2) + a2) + nv * sqrt(nl * nl * (1.0f - a2) + a2));
    vec3 f0 = mix(vec3(0.04f), base, metallic);
    vec3 f = f0 + (vec3(1) - f0) * (k * k * k * k * k);
    float into = (1.0f - fresnel(nl)) * (1.0f - fresnel(nv));
    vec3 diffuse = (1.0f - metallic) * into * base / LIT_PI;
    return (diffuse + distribution * visibility * f) * lux * nl;
}

float boundary(uint i) {
    return grid.ends[i / 4u][i % 4u];
}

vec3 local_light(LitOut item, vec3 n, vec3 v, vec3 base, float metallic, float alpha) {
    uvec2 xy = min(uvec2(item.position.xy / globals.viewport * vec2(16, 9)), uvec2(15, 8));
    float depth = dot(item.world - grid.eye.xyz, grid.forward.xyz);
    uint start = depth >= boundary(11u) ? 12u : 0u;
    start += depth >= boundary(start + 5u) ? 6u : 0u;
    start += depth >= boundary(start + 2u) ? 3u : 0u;
    uint z = start + uint(depth >= boundary(start)) + uint(depth >= boundary(start + 1u));
    uint index = (z * 9u + xy.y) * 16u + xy.x;
#ifdef __METAL_VERSION__
    uint count = (sizes->grid_bytes - 160u) / 16u;
    uint lights = sizes->lamps / 64u;
#else
    uint count = uint(cells.length());
    uint lights = uint(lamps.length());
#endif
    uvec4 cell = cells[min(index, count - 1u)];
    vec3 c = vec3(0);
    for (uint i = 1u; i <= min(cell.x & 255u, 15u); ++i) {
        uint lamp = (cell[i / 4u] >> ((i % 4u) * 8u)) & 255u;
        LitLamp l = lamps[min(lamp, lights - 1u)];
        vec3 delta = l.position.xyz - item.world;
        float d2 = dot(delta, delta);
        if (d2 == 0.0f)
            continue;
        vec3 toward = delta * inversesqrt(d2);
        float ratio = d2 / (l.position.w * l.position.w);
        float window = max(1.0f - ratio * ratio, 0.0f);
        float weight = window * window / max(d2, 0.0001f);
        if (l.direction.w >= 0.0f)
            weight *= smoothstep(l.direction.w, l.cone.x, dot(l.direction.xyz, -toward));
        c += direct(n, v, toward, l.colour.rgb * l.colour.w * weight, base, metallic, alpha);
    }
    return c;
}

vec3 model_normal(LitOut item, bool front, vec3 face, float slot, float scale) {
    vec2 dx = dFdx(item.uv), dy = dFdy(item.uv);
    vec3 px = dFdx(item.world), py = dFdy(item.world);
    float det = dx.x * dy.y - dy.x * dx.y;
    if (slot == 0.0f || abs(det) <= 1e-6f * length(dx) * length(dy))
        return face;
    vec3 n = front ? face : -face;
    vec3 du = (px * dy.y - py * dx.y) * sign(det);
    vec3 dv = (py * dx.x - px * dy.x) * sign(det);
    vec3 t = du - n * dot(n, du);
    vec3 b = cross(n, t);
    float handed = dot(b, dv);
    if (dot(t, t) < 1e-30f || handed == 0.0f)
        return face;
    vec3 mapped = model_texel(item.uv, slot, dx, dy).rgb * 2.0f - 1.0f;
    vec3 world = normalize(t) * (scale * mapped.x) + normalize(b) * (sign(handed) * scale * mapped.y) + n * mapped.z;
    if (dot(world, world) < 1e-30f)
        return face;
    return normalize(world) * (front ? 1.0f : -1.0f);
}
#endif

#if LIT_SHADE
float grid_factor(vec3 world, vec3 params) {
    vec2 footprint = fwidth(world.xz);
    if (params.x <= 0.0f || params.z <= 0.0f)
        return 1.0f;
    vec2 fw = max(footprint / params.x, vec2(1e-4f));
    float width = 0.5f * (params.y / params.x);
    vec2 g = abs(fract(world.xz / params.x - 0.5f) - 0.5f);
    vec2 edge = vec2(1) - smoothstep(max(width - fw, vec2(0)), width + fw, g);
    return 1.0f - max(edge.x, edge.y) * params.z;
}

struct Surface {
    vec3 base;
    vec3 emissive;
    float metallic;
    float roughness;
    float coat;
    float rim;
};

Surface surface(LitOut item, LitPayload m, vec3 base) {
    Surface s;
    s.base = base * grid_factor(item.world, m.v[6].xyz);
    s.emissive = m.v[1].rgb;
    s.metallic = m.v[1].w;
    s.roughness = clamp(m.v[2].x, 0.045f, 1.0f);
    s.coat = m.v[6].w;
    s.rim = m.v[7].w;
    uint mode = uint(max(m.v[7].y, 0.0f)) & 7u;
    float strength = 1.0f;
    if (item.over != 0u) {
        LitPayload o = payload(item.over);
        uint flags = uint(o.v[3].x);
        if ((flags & 256u) != 0u)
            s.coat = o.v[3].y;
        if ((flags & 512u) != 0u)
            s.rim = o.v[3].z;
        if ((flags & 64u) != 0u && (o.v[2].w < 0.0f || m.v[2].w == o.v[2].w)) {
            mode = uint(o.v[4].z);
            strength = o.v[4].w;
        }
    }
    if (mode == 0u || strength <= 0.0f)
        return s;
    vec3 world = item.world;
    float t = seconds();
    LitPayload l = payload(0u);
    float emission = max(l.v[0].w * 0.10f + l.v[2].w * 0.25f, 0.75f);
    if (mode == 1u) {
        float hue = fract(t * 0.42f + dot(world, vec3(0.22f, 0.35f, 0.17f)));
        vec3 k = fract(vec3(hue) + vec3(0, 2.0f / 3.0f, 1.0f / 3.0f));
        vec3 p = abs(k * 6.0f - vec3(3)) - vec3(1);
        vec3 rgb = mix(vec3(1), clamp(p, vec3(0), vec3(1)), 0.85f);
        vec3 linear_rgb = rgb * rgb;
        s.base = mix(s.base, linear_rgb, clamp(0.75f * strength, 0.0f, 1.0f));
        s.roughness = min(s.roughness, 0.28f);
        s.coat = max(s.coat, 0.65f * strength);
        s.emissive += linear_rgb * (0.45f * emission * strength);
    } else if (mode == 2u) {
        s.base = mix(s.base, vec3(1, 0.72f, 0.14f), clamp(0.72f * strength, 0.0f, 1.0f));
        s.metallic = max(s.metallic, 0.72f * strength);
        s.roughness = min(s.roughness, 0.24f);
        float glint = pow(max(sin(t * 2.8f + world.x * 2.4f + world.y * 3.5f + world.z * 1.9f), 0.0f), 6.0f);
        s.emissive += vec3(1, 0.82f, 0.28f) * ((0.22f + 0.95f * glint) * emission * strength);
    } else if (mode == 3u) {
        float arc = pow(max(sin(t * 14.5f + world.y * 9.5f) * cos(t * 11.7f + world.x * 7.3f - world.z * 6.1f),
                            0.0f), 3.0f);
        vec3 electric = vec3(0.28f, 0.82f, 1);
        s.base = mix(s.base, electric, clamp(0.48f * strength, 0.0f, 1.0f));
        s.emissive += mix(electric, vec3(0.85f, 0.96f, 1), arc) * ((0.35f + 1.15f * arc) * emission * strength);
    }
    return s;
}

vec3 clearcoat(vec3 n, vec3 v, float nv, float sun, Surface s) {
    vec3 extra = vec3(0);
    LitPayload l = payload(0u);
    if (s.coat > 0.001f) {
        float nl = dot(n, l.v[0].xyz);
        if (nl > 0.0f) {
            vec3 h = normalize(l.v[0].xyz + v);
            float nh = max(dot(n, h), 0.0f);
            float dd = nh * nh * (0.0064f - 1.0f) + 1.0f;
            float dist = 0.0064f / (LIT_PI * dd * dd);
            float f = fresnel(max(dot(v, h), 0.0f));
            extra += l.v[1].rgb * (l.v[0].w * sun * nl * dist * 0.25f * f * s.coat);
        }
        vec3 r = reflect(-v, n);
        extra += (lit_sky(r) + clouds(r)) * (fresnel(nv) * l.v[4].w * 0.45f * s.coat);
    }
    vec4 a = payload(LIT_ATMO).v[3];
    float rim = max(s.rim, a.w);
    if (rim > 0.001f) {
        float f = pow(1.0f - nv, 3.0f);
        float up = 0.3f + 0.7f * max(n.y, 0.0f);
        vec3 tint = dot(a.rgb, a.rgb) < 1e-4f ? vec3(1) : a.rgb;
        extra += tint * (f * up * rim);
    }
    return extra;
}

float fog(vec4 e, vec3 world) {
    vec3 eye;
    if (e.w > 0.0f) {
        eye = e.xyz / e.w;
    } else {
        vec4 clip_pos = globals.view_proj * vec4(world, 1);
        vec4 p = lit_point(transpose(globals.view_proj), clip_pos.x / clip_pos.w, clip_pos.y / clip_pos.w, 0.5f);
        eye = p.xyz / p.w;
    }
    LitPayload l = payload(0u);
    float dist = distance(world, eye);
    float optical = l.v[5].w * dist;
    if (l.v[6].w > 0.0f) {
        float k = max(l.v[6].w * (world.y - eye.y), -80.0f);
        float spread = abs(k) > 0.0001f ? (1.0f - exp(-k)) / k : 1.0f;
        optical = l.v[5].w * exp(-l.v[6].w * (eye.y - l.v[7].x)) * dist * spread;
    }
    float amount = 1.0f - exp(-optical);
    vec4 lf = payload(LIT_ATMO).v[2];
    if (lf.y > lf.x && lf.z > 0.0f)
        amount = max(amount, clamp((dist - lf.x) / (lf.y - lf.x), 0.0f, 1.0f) * lf.z);
    return amount;
}

vec4 shade(LitOut item, bool front) {
    vec4 picture = model_picture(item);
    LitPayload m = model_material(item);
    float opacity = m.v[0].a * picture.a * item.colour.a;
#if LIT_CUTOUT
    CLIP(opacity < m.v[2].y);
#endif
    vec4 e = lit_eye();
    vec3 v = normalize(e.xyz - item.world * e.w);
    vec3 face = dot(item.normal, item.normal) < 1e-30f ? v : normalize(item.normal) * (front ? 1.0f : -1.0f);
    float sun = 1.0f;
#if LIT_SUN
    sun = lit_shadow(item, face);
#endif
    vec2 dx = dFdx(item.uv), dy = dFdy(item.uv);
    vec4 mr = model_texel(item.uv, m.v[5].y, dx, dy);
    m.v[1].w *= mr.b;
    m.v[2].x *= mr.g;
    m.v[1].rgb *= model_texel(item.uv, m.v[5].z, dx, dy).rgb;
    float occlusion = mix(1.0f, model_texel(item.uv, m.v[5].w, dx, dy).r, m.v[6].y);
    vec3 n = model_normal(item, front, face, m.v[5].x, m.v[6].x);
    CLIP(masked(item));
    Surface s = surface(item, m, m.v[0].rgb * item.colour.rgb * picture.rgb);
    float rough = clamp(s.roughness, 0.045f, 1.0f);
    float alpha = rough * rough;
    LitPayload l = payload(0u);
    vec3 c = m.v[1].rgb + local_light(item, n, v, s.base, s.metallic, alpha);
    c += direct(n, v, l.v[0].xyz, l.v[1].rgb * l.v[0].w, s.base, s.metallic, alpha) * sun;
    c += direct(n, v, l.v[2].xyz, l.v[3].rgb * l.v[2].w, s.base, s.metallic, alpha);
    float nv = max(dot(n, v), 0.0001f);
    vec3 r = reflect(-v, n);
    vec3 glossy = mix(lit_sky(r), lit_hemisphere(r.y), rough) + clouds(r) * (1.0f - rough);
    vec2 ab = lit_env(rough, nv);
    vec3 f0 = mix(vec3(0.04f), s.base, s.metallic);
    float ed = 0.04f * ab.x + ab.y;
    vec3 diffuse = (1.0f - s.metallic) * (1.0f - ed) * s.base * lit_hemisphere(n.y);
    c += (diffuse + glossy * (f0 * ab.x + ab.y)) * l.v[4].w * occlusion;
    c += (s.emissive - m.v[1].rgb) + clearcoat(n, v, nv, sun, s);
    c = mix(c, l.v[5].rgb, fog(e, item.world));
    return vec4(min(c, vec3(60000)), LIT_BLEND ? opacity : 1.0f);
}
#endif

#ifdef __METAL_VERSION__
};
#undef globals
#undef grid
#endif
#endif
