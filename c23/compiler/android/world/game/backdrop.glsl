#version 450
// game/2d/src/shader.rs, sprites [1, 1, 0]
#if !defined(EXACT_ENTRY) || EXACT_ENTRY < 0 || EXACT_ENTRY > 1
#error Select sprite_vertex (0) or sprite_fragment (1)
#endif

#if EXACT_ENTRY == 0
#extension GL_GOOGLE_include_directive : require
#include "../../../surface/render-core/sprite-shader.h"

layout(set = 0, binding = 0, std140) uniform Globals {
    mat4 view_proj;
    vec2 viewport;
    float phase;
    uint instance_base;
    mat4 reads[4];
};
layout(set = 0, binding = 1, std430) readonly buffer Before { float before[]; };
layout(set = 0, binding = 2, std430) readonly buffer Now { float now[]; };
layout(set = 0, binding = 3, std430) readonly buffer Records { SpriteRecord records[]; };
layout(set = 0, binding = 4, std430) readonly buffer Order { uint order[]; };
layout(set = 1, binding = 0, std430) readonly buffer Payloads { SpritePayload payloads[]; };

layout(location = 0) in vec2 corner;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 colour;
layout(location = 2) flat out uint payload_index;
layout(location = 3) flat out uint meta_word;

SpritePose pose(uint start, bool previous) {
    uint last = uint(previous ? before.length() : now.length()) - 1u;
    SpritePose p;
    for (uint i = 0; i < 3; ++i) {
        uint t = min(start + i, last);
        uint s = min(start + 7u + i, last);
        p.translation[i] = previous ? before[t] : now[t];
        p.scale[i] = previous ? before[s] : now[s];
    }
    for (uint i = 0; i < 4; ++i) {
        uint r = min(start + 3u + i, last);
        p.rotation[i] = previous ? before[r] : now[r];
    }
    return p;
}

void main() {
    uint record_index = order[min(uint(gl_InstanceIndex), uint(order.length()) - 1u)];
    SpriteRecord record = records[min(record_index, uint(records.length()) - 1u)];
    gl_PointSize = 1.0;
    gl_Position = vec4(0);
    uv = vec2(0);
    if ((record.word1 & 15u) <= 1u) {
        SpritePayload p = payloads[min(record.payload, uint(payloads.length()) - 1u)];
        uint start = pose_start(record.pose, instance_base);
        gl_Position = sprite_position(view_proj, phase, pose(start, true), pose(start, false),
                                      corner, p, record.word1);
        uv = sprite_uv(corner, p);
    }
    colour = unpackUnorm4x8(record.word0);
    payload_index = record.payload;
    meta_word = record.word1;
}
#else
layout(set = 1, binding = 1) uniform texture2D sprite_atlas;
layout(set = 1, binding = 2) uniform sampler sprite_sampler;
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 colour;
layout(location = 2) flat in uint payload_index;
layout(location = 3) flat in uint meta_word;
layout(location = 0) out vec4 color;

void main() {
    color = vec4(0);
    if ((meta_word & 15u) == 0u) {
        color = textureLod(sampler2D(sprite_atlas, sprite_sampler), uv, 0.0) * colour;
        if (((meta_word >> 4u) & 3u) == 0u)
            color.a = 1.0;
    }
}
#endif
