// gpu/painter/src/blur.wgsl
#include "quad.h"

struct BlurUniform {
    float4 params0, params1, params2, tint;
    float4 weights[9];
};
static_assert(sizeof(BlurUniform) == 208, "Blur uniform size");

struct BlurVertex {
    float4 pos [[position]];
};

inline float4 sample_clamped(texture2d<float, access::read> source, int2 coord, int2 limit) {
    return atlas_read(source, uint2(clamp(coord, int2(0), limit)));
}

inline float4 blur_pass(texture2d<float, access::read> source, constant BlurUniform &u,
                        int2 dst, int2 axis) {
    int2 base = dst + int2(u.params1.zw);
    int2 limit = int2(u.params2.xy);
    int radius = min(32, int(u.params2.z));
    float4 result = sample_clamped(source, base, limit) * u.weights[0].x;
    for (int k = 1; k <= radius; ++k) {
        float weight = u.weights[k >> 2][k & 3];
        result += (sample_clamped(source, base + axis * k, limit)
                   + sample_clamped(source, base - axis * k, limit)) * weight;
    }
    if (axis.y && u.params2.w > 0.5f)
        result = u.tint + result * (1.0f - u.tint.a);
    return result;
}

#if EXACT_ENTRY == 0
vertex BlurVertex vs_blur(uint index [[vertex_id]], constant BlurUniform &u [[buffer(0)]]) {
    return {clip_position(quad_pixel(u.params0, index) * u.params1.xy)};
}
#elif EXACT_ENTRY == 1
fragment float4 fs_blur_h(BlurVertex v [[stage_in]], constant BlurUniform &u [[buffer(0)]],
                          texture2d<float, access::read> src_tex [[texture(0)]]) {
    return blur_pass(src_tex, u, int2(floor(v.pos.xy)), int2(1, 0));
}
#elif EXACT_ENTRY == 2
fragment float4 fs_blur_v(BlurVertex v [[stage_in]], constant BlurUniform &u [[buffer(0)]],
                          texture2d<float, access::read> src_tex [[texture(0)]]) {
    return blur_pass(src_tex, u, int2(floor(v.pos.xy)), int2(0, 1));
}
#elif EXACT_ENTRY == 3
fragment float4 fs_blur_v_masked(BlurVertex v [[stage_in]], constant BlurUniform &u [[buffer(0)]],
                                 texture2d<float, access::read> src_tex [[texture(0)]],
                                 texture2d<float, access::read> orig_tex [[texture(1)]],
                                 texture2d<float, access::read> mask_tex [[texture(2)]]) {
    int2 dst = int2(floor(v.pos.xy));
    float4 blurred = blur_pass(src_tex, u, dst, int2(0, 1));
    float4 original = sample_clamped(orig_tex, dst + int2(u.params1.zw), int2(u.params2.xy));
    int2 local = dst - int2(u.params0.xy);
    // The last three lanes after tap 32 hold the two halves of the mask origin and its row width.
    uint3 mask = uint3(u.weights[8].yzw);
    uint offset = (mask.x | (mask.y << 16)) + uint(local.y) * mask.z + uint(local.x);
    return mix(original, blurred, coverage(mask_tex, offset));
}
#else
#error Unexpected blur entry
#endif
