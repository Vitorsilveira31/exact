#version 450
#extension GL_EXT_samplerless_texture_functions : require

// gpu/painter/src/shaders.rs, PAINTER_WGSL
#if !defined(EXACT_ENTRY) || EXACT_ENTRY < 0 || EXACT_ENTRY > 1
#error Select vs_main (0) or fs_main (1)
#endif

#if EXACT_ENTRY == 0
layout(set = 0, binding = 0, std140) uniform View { vec4 viewport; };
layout(location = 0) in vec4 rect;
layout(location = 1) in uint origin;
layout(location = 2) in vec4 color;
layout(location = 0) flat out uint atlasOrigin;
layout(location = 1) flat out uint left;
layout(location = 2) flat out vec4 tint;

void main() {
    const vec2 corners[6] = vec2[6](
        vec2(0, 0), vec2(1, 0), vec2(0, 1),
        vec2(0, 1), vec2(1, 0), vec2(1, 1)
    );
    vec2 pixel = rect.xy + rect.zw * corners[min(uint(gl_VertexIndex), 5u)];
    gl_Position = vec4(pixel / viewport.xy * vec2(2, -2) + vec2(-1, 1), 0, 1);
    gl_PointSize = 1.0;
    atlasOrigin = origin;
    left = uint(rect.x);
    tint = color;
}
#else
layout(set = 0, binding = 1) uniform texture2D atlas;
layout(location = 0) flat in uint atlasOrigin;
layout(location = 1) flat in uint left;
layout(location = 2) flat in vec4 tint;
layout(location = 0) out vec4 result;

void main() {
    if (atlasOrigin == 0xffffffffu) {
        result = tint;
        return;
    }
    uint offset = atlasOrigin + (uint(gl_FragCoord.x) - left);
    uvec2 size = uvec2(textureSize(atlas, 0));
    uvec2 coord = uvec2(offset % size.x, offset / size.x);
    result = tint * texelFetch(atlas, ivec2(min(coord, size - 1u)), 0).r;
}
#endif
