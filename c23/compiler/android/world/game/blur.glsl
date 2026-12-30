#version 450
#extension GL_EXT_samplerless_texture_functions : require

// gpu/painter/src/blur.wgsl
#if !defined(EXACT_ENTRY) || EXACT_ENTRY < 0 || EXACT_ENTRY > 3
#error Select vs_blur (0), fs_blur_h (1), fs_blur_v (2) or fs_blur_v_masked (3)
#endif

layout(set = 0, binding = 0, std140) uniform Blur {
    vec4 destination;
    vec4 inverseSizeAndOffset;
    vec4 limitRadiusTint;
    vec4 tint;
    vec4 weights[9];
} u;

#if EXACT_ENTRY == 0
void main() {
    const vec2 corners[6] = vec2[6](
        vec2(0, 0), vec2(1, 0), vec2(0, 1),
        vec2(0, 1), vec2(1, 0), vec2(1, 1)
    );
    vec2 pixel = u.destination.xy + u.destination.zw * corners[min(uint(gl_VertexIndex), 5u)];
    gl_Position = vec4(pixel * u.inverseSizeAndOffset.xy * vec2(2, -2) + vec2(-1, 1), 0, 1);
    gl_PointSize = 1.0;
}
#else
layout(set = 0, binding = 1) uniform texture2D source;
#if EXACT_ENTRY == 3
layout(set = 0, binding = 2) uniform texture2D original;
layout(set = 0, binding = 3) uniform texture2D mask;
#endif
layout(location = 0) out vec4 result;

float weight(int k) {
    return u.weights[k >> 2][k & 3];
}

vec4 sampleClamped(ivec2 coord, ivec2 limit) {
    return texelFetch(source, clamp(coord, ivec2(0), limit), 0);
}

void main() {
    ivec2 dst = ivec2(floor(gl_FragCoord.xy));
    ivec2 base = dst + ivec2(u.inverseSizeAndOffset.zw);
    ivec2 limit = min(ivec2(u.limitRadiusTint.xy), textureSize(source, 0) - 1);
    int radius = min(int(u.limitRadiusTint.z), 32);
    vec4 acc = sampleClamped(base, limit) * weight(0);
    for (int k = 1; k <= radius; ++k) {
#if EXACT_ENTRY == 1
        ivec2 shift = ivec2(k, 0);
#else
        ivec2 shift = ivec2(0, k);
#endif
        acc += (sampleClamped(base + shift, limit) + sampleClamped(base - shift, limit)) * weight(k);
    }
#if EXACT_ENTRY >= 2
    if (u.limitRadiusTint.w > 0.5)
        acc = u.tint + acc * (1.0 - u.tint.a);
#endif
#if EXACT_ENTRY == 3
    ivec2 originalLimit = min(ivec2(u.limitRadiusTint.xy), textureSize(original, 0) - 1);
    vec4 unblurred = texelFetch(original, clamp(base, ivec2(0), originalLimit), 0);
    uvec2 local = uvec2(dst - ivec2(u.destination.xy));
    // The last three weight components hold the low and high mask address and the tile width.
    uint origin = uint(u.weights[8].y) | (uint(u.weights[8].z) << 16u);
    uint offset = origin + local.y * uint(u.weights[8].w) + local.x;
    uvec2 size = uvec2(textureSize(mask, 0));
    uvec2 coord = uvec2(offset % size.x, offset / size.x);
    float coverage = texelFetch(mask, ivec2(min(coord, size - 1u)), 0).r;
    result = mix(unblurred, acc, coverage);
#else
    result = acc;
#endif
}
#endif
