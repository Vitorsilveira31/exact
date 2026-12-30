#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_samplerless_texture_functions : require

// game/post/src/post.wgsl and game/render-core/src/shader.rs
#if !defined(EXACT_ENTRY) || EXACT_ENTRY < 0 || EXACT_ENTRY > 17
#error Select a post shader entry from 0 through 17
#endif

#if EXACT_ENTRY == 0 || EXACT_ENTRY == 12
struct Record {
    uint pose, payload, word0, word1, clip;
};
layout(set = 0, binding = 3, std430) readonly buffer Records { Record records[]; };
layout(set = 0, binding = 4, std430) readonly buffer Order { uint order[]; };
layout(location = 0) flat out uint payload_index;
#if EXACT_ENTRY == 12
layout(location = 1) out vec2 bloom_uv;
#endif

void main() {
    const vec2 corners[3] = vec2[3](vec2(-1, -1), vec2(3, -1), vec2(-1, 3));
    vec2 p = corners[min(uint(gl_VertexIndex), 2u)];
    gl_Position = vec4(p, 1, 1);
    gl_PointSize = 1.0;
    uint index = order[min(uint(gl_InstanceIndex), uint(order.length()) - 1u)];
    payload_index = records[min(index, uint(records.length()) - 1u)].payload;
#if EXACT_ENTRY == 12
    bloom_uv = p * vec2(0.5, -0.5) + 0.5;
#endif
}
#else
layout(location = 0) flat in uint payload_index;
#if EXACT_ENTRY >= 13
layout(location = 1) in vec2 bloom_uv;
#endif
layout(location = 0) out vec4 color_out;

#if EXACT_ENTRY != 14
layout(set = 0, binding = 0, std140) uniform Globals {
    mat4 view_proj;
    vec2 viewport;
    float phase;
    uint instance_base;
    mat4 reads[4];
} globals;
#endif
#if EXACT_ENTRY != 10 && EXACT_ENTRY != 14
struct PostPayload {
    vec4 before[8];
    vec4 now[8];
    uvec4 stepped;
};
layout(set = 1, binding = 0, std430) readonly buffer Payloads { PostPayload payloads[]; };
#endif
#if EXACT_ENTRY != 9
layout(set = 2, binding = 0) uniform texture2D post_colour;
#endif
#if EXACT_ENTRY <= 4 || EXACT_ENTRY == 8 || EXACT_ENTRY == 9 || EXACT_ENTRY == 11
layout(set = 2, binding = 1) uniform texture2D post_depth;
#endif
#if EXACT_ENTRY == 11 || EXACT_ENTRY == 17
layout(set = 2, binding = 2) uniform texture2D post_extra;
#endif
#if EXACT_ENTRY == 14 || EXACT_ENTRY == 15 || EXACT_ENTRY == 17
layout(set = 2, binding = 6) uniform sampler bloom_filter;
#endif

#define POST_SIZE(tex) textureSize(tex, 0)
#define POST_LOAD(tex, px) texelFetch(tex, px, 0)
#define POST_DEPTH(px) texelFetch(post_depth, px, 0).r
#define POST_SAMPLE(tex, uv) textureLod(sampler2D(tex, bloom_filter), uv, 0.0).rgb
#define POST_ATTRIBUTE
#define POST_BODY vec4 post_pixel(vec2 position)
#define POST_PAYLOAD uint id = min(payload_index, uint(payloads.length()) - 1u)
#define POST_DATA payloads[id]
#include "../../../surface/render-core/post-shader.h"

void main() {
    color_out = post_pixel(gl_FragCoord.xy);
}
#endif
