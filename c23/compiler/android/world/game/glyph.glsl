#version 450
#extension GL_EXT_samplerless_texture_functions : require

// gpu/painter/src/glyph.wgsl
#if !defined(EXACT_ENTRY) || EXACT_ENTRY < 0 || EXACT_ENTRY > 2
#error Select vs_glyph (0), fs_glyph_alpha (1) or fs_glyph_color (2)
#endif

#if EXACT_ENTRY == 0
layout(set = 0, binding = 0, std140) uniform View { vec4 viewport; };
layout(location = 0) in vec4 rect;
layout(location = 1) in uint origin;
layout(location = 2) in vec4 color;
layout(location = 0) flat out uvec2 atlasOrigin;
layout(location = 1) flat out ivec2 rectOrigin;
layout(location = 2) flat out vec4 tint;

void main() {
    const vec2 corners[6] = vec2[6](
        vec2(0, 0), vec2(1, 0), vec2(0, 1),
        vec2(0, 1), vec2(1, 0), vec2(1, 1)
    );
    vec2 pixel = rect.xy + rect.zw * corners[min(uint(gl_VertexIndex), 5u)];
    gl_Position = vec4(pixel / viewport.xy * vec2(2, -2) + vec2(-1, 1), 0, 1);
    gl_PointSize = 1.0;
    atlasOrigin = uvec2(origin & 0xffffu, origin >> 16u);
    rectOrigin = ivec2(floor(rect.xy));
    tint = color;
}
#else
layout(set = 0, binding = EXACT_ENTRY) uniform texture2D atlas;
layout(location = 0) flat in uvec2 atlasOrigin;
layout(location = 1) flat in ivec2 rectOrigin;
layout(location = 2) flat in vec4 tint;
layout(location = 0) out vec4 result;

void main() {
    ivec2 local = ivec2(floor(gl_FragCoord.xy)) - rectOrigin;
    // The Vulkan bake restricts image reads with an unsigned minimum.
    uvec2 coord = min(atlasOrigin + uvec2(local), uvec2(textureSize(atlas, 0)) - 1u);
    vec4 texel = texelFetch(atlas, ivec2(coord), 0);
#if EXACT_ENTRY == 1
    result = tint * texel.r;
#else
    result = texel * tint.a;
#endif
}
#endif
