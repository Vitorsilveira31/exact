// Shared fragment math for game/post. Each entry declares only the textures
// read in its pass, including the half-resolution depth and bloom intermediates.
#ifdef __METAL_VERSION__
#define POST_POSITION v.position.xy
#define POST_UV v.uv
#else
#define POST_POSITION position
#define POST_UV bloom_uv
#endif

#if EXACT_ENTRY != 10 && EXACT_ENTRY != 14
// Keep slot reads at constant indices so the payload stays in device memory.
#define PARAM(i) post_value(POST_DATA.before[i], POST_DATA.now[i], POST_DATA.stepped.x, i, globals.phase)
POST_ATTRIBUTE vec4 post_value(vec4 prior, vec4 current, uint flags, uint slot, float phase) {
    return (flags & (1u << slot)) != 0u && phase < 1.0f ? prior : mix(prior, current, phase);
}

POST_ATTRIBUTE vec3 post_srgb_to_linear(vec3 x) {
    vec3 a = x / 12.92f;
    vec3 b = pow((x + vec3(0.055f)) / 1.055f, vec3(2.4f));
    return vec3(x.r > 0.04045f ? b.r : a.r, x.g > 0.04045f ? b.g : a.g, x.b > 0.04045f ? b.b : a.b);
}

POST_ATTRIBUTE vec3 post_linear_to_srgb(vec3 x) {
    vec3 a = x * 12.92f;
    vec3 b = 1.055f * pow(max(x, vec3(0.0f)), vec3(1.0f / 2.4f)) - vec3(0.055f);
    return vec3(x.r > 0.0031308f ? b.r : a.r, x.g > 0.0031308f ? b.g : a.g, x.b > 0.0031308f ? b.b : a.b);
}
#endif

#if EXACT_ENTRY <= 7
// game/post/src/builtins.rs. The lit scene can omit the depth attachment
// on the second set of vignette, grade and tone mapping pipelines.
POST_BODY {
    POST_PAYLOAD;
    ivec2 pixel = ivec2(POST_POSITION);
    uvec4 flags = POST_DATA.stepped;
    vec4 source = POST_LOAD(post_colour, pixel);
    vec3 c = flags.y != 0u ? post_srgb_to_linear(source.rgb) : source.rgb;
#if EXACT_ENTRY == 1 || EXACT_ENTRY == 5
    vec2 size = globals.viewport;
    vec2 q = (POST_POSITION / size - vec2(0.5f)) * vec2(size.x / size.y, 1.0f);
    float edge = smoothstep(PARAM(1u).x - PARAM(2u).x, PARAM(1u).x, length(q));
    c = mix(c, PARAM(3u).rgb, edge * clamp(PARAM(0u).x, 0.0f, 1.0f));
#elif EXACT_ENTRY == 2 || EXACT_ENTRY == 6
    c = clamp(c, vec3(-65504.0f), vec3(65504.0f)) * exp2(PARAM(0u).x);
    c = (c - vec3(0.5f)) * PARAM(1u).x + vec3(0.5f);
    float luma = dot(c, vec3(0.2126f, 0.7152f, 0.0722f));
    c = mix(vec3(luma), c, PARAM(2u).x);
    c = (c + vec3(PARAM(3u).x)) * PARAM(4u).x;
#elif EXACT_ENTRY == 3 || EXACT_ENTRY == 7
    uint mode = uint(PARAM(0u).x);
    if (mode == 1u) {
        c = c / (vec3(1.0f) + c);
    } else if (mode == 2u) {
        vec3 mapped = (c * (2.51f * c + vec3(0.03f))) / (c * (2.43f * c + vec3(0.59f)) + vec3(0.14f));
        c = clamp(mapped, vec3(0.0f), vec3(1.0f));
    }
#elif EXACT_ENTRY == 4
    ivec2 limit = ivec2(globals.viewport) - ivec2(1);
    float width = PARAM(0u).x;
    ivec2 shift = ivec2(int(max(width, 1.0f)), 0);
    float centre = POST_DEPTH(clamp(pixel, ivec2(0), limit));
    float left = POST_DEPTH(clamp(pixel - shift, ivec2(0), limit));
    float right = POST_DEPTH(clamp(pixel + shift, ivec2(0), limit));
    float up = POST_DEPTH(clamp(pixel - shift.yx, ivec2(0), limit));
    float down = POST_DEPTH(clamp(pixel + shift.yx, ivec2(0), limit));
    float edge = max(max(abs(centre - left), abs(centre - right)), max(abs(centre - up), abs(centre - down)));
    if (edge > PARAM(2u).x && width > 0.0f)
        c = PARAM(1u).rgb;
#endif
    return vec4(flags.z != 0u ? post_linear_to_srgb(c) : c, source.a);
}

#elif EXACT_ENTRY >= 13
// game/post/src/bloom.wgsl
#define BLOOM_PARAM(i) mix(POST_DATA.before[i].x, POST_DATA.now[i].x, globals.phase)
POST_ATTRIBUTE vec3 bloom_bright(vec3 c, float threshold) {
    float peak = max(max(c.r, c.g), c.b);
    return c * smoothstep(threshold, threshold + max(threshold, 0.00001f), peak);
}

#if EXACT_ENTRY == 14 || EXACT_ENTRY == 15 || EXACT_ENTRY == 17
#ifdef __METAL_VERSION__
#define TENT_ARGS texture2d<float> tex, sampler bloom_filter,
#define TENT(tex, offset) bloom_tent(tex, bloom_filter, POST_UV, offset)
#else
#define TENT_ARGS texture2D tex,
#define TENT(tex, offset) bloom_tent(tex, POST_UV, offset)
#endif
POST_ATTRIBUTE vec3 bloom_tent(TENT_ARGS vec2 uv, float offset) {
    vec2 d = offset / vec2(POST_SIZE(tex));
    return 0.25f * (POST_SAMPLE(tex, uv + d) + POST_SAMPLE(tex, uv - d)
                    + POST_SAMPLE(tex, uv + vec2(d.x, -d.y)) + POST_SAMPLE(tex, uv + vec2(-d.x, d.y)));
}
#endif

POST_BODY {
#if EXACT_ENTRY != 14
    POST_PAYLOAD;
#endif
#if EXACT_ENTRY == 13
    vec2 size = vec2(POST_SIZE(post_colour));
    vec2 scale = size / floor(size * 0.5f);
    vec2 lo = floor(POST_POSITION) * scale;
    vec2 hi = lo + scale;
    float threshold = BLOOM_PARAM(0);
    vec3 sum = vec3(0.0f);
    ivec2 end = min(ivec2(ceil(hi)), ivec2(size));
    for (int y = int(lo.y); y < end.y; ++y) {
        for (int x = int(lo.x); x < end.x; ++x) {
            vec2 corner = vec2(float(x), float(y));
            vec2 weight = min(hi, corner + vec2(1.0f)) - max(lo, corner);
            vec3 c = POST_LOAD(post_colour, ivec2(x, y)).rgb;
            sum += bloom_bright(c, threshold) * (weight.x * weight.y);
        }
    }
    return vec4(sum / (scale.x * scale.y), 1.0f);
#elif EXACT_ENTRY == 14
    return vec4(TENT(post_colour, 0.5f), 1.0f);
#elif EXACT_ENTRY == 15
    float radius = BLOOM_PARAM(2) * 0.01f * float(POST_SIZE(post_colour).y);
    return vec4(TENT(post_colour, 0.5f / max(1.0f, radius)), smoothstep(0.25f, 1.0f, radius));
#else
    vec4 source = POST_LOAD(post_colour, ivec2(POST_POSITION));
    vec3 glow = bloom_bright(source.rgb, BLOOM_PARAM(0));
#if EXACT_ENTRY == 17
    float radius = BLOOM_PARAM(2) * 0.01f * float(POST_SIZE(post_extra).y);
    vec3 spread = TENT(post_extra, 0.5f / max(1.0f, radius));
    glow = mix(glow, spread, clamp(2.0f * radius, 0.0f, 1.0f));
#endif
    vec3 c = source.rgb + glow * BLOOM_PARAM(1);
    uvec4 flags = POST_DATA.stepped;
    if (flags.y != flags.z)
        c = flags.z != 0u ? post_linear_to_srgb(c) : post_srgb_to_linear(c);
    return vec4(c, source.a);
#endif
}
#else
#include "post-ao.h"
#endif
