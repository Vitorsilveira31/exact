#version 450
#extension GL_GOOGLE_include_directive : require
// game/3d/src/particles.wgsl
#include "../../../surface/render-core/particle-shader.h"

#if EXACT_ENTRY == 0
layout(set = 0, binding = 0, std140) uniform Pass { ParticleGlobals globals; };
layout(set = 0, binding = 1, std430) readonly buffer Before { float before[]; };
layout(set = 0, binding = 2, std430) readonly buffer Now { float now[]; };
layout(set = 0, binding = 3, std430) readonly buffer Records { SpriteRecord records[]; };
layout(set = 0, binding = 4, std430) readonly buffer Order { uint order[]; };
layout(set = 1, binding = 0, std430) readonly buffer Particles { ParticlePayload payloads[]; };
layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 colour;
layout(location = 2) flat out uint shape;

void main() {
    uint i = order[min(uint(gl_InstanceIndex), uint(order.length()) - 1u)];
    SpriteRecord record = records[min(i, uint(records.length()) - 1u)];
    uint start = pose_start(record.pose, globals.instance_base);
    vec3 a, b;
    for (uint j = 0u; j < 3u; ++j) {
        a[j] = before[min(start + j, uint(before.length()) - 1u)];
        b[j] = now[min(start + j, uint(now.length()) - 1u)];
    }
    vec3 translation = pose_mix(a, b, globals.phase);
    ParticleOut item = particle_vertex(uint(gl_VertexIndex), globals.view_proj, globals.clock_tick, translation,
                                       payloads[min(record.payload, uint(payloads.length()) - 1u)]);
    gl_Position = item.position;
    gl_PointSize = 1.0;
    uv = item.uv;
    colour = item.colour;
    shape = item.shape;
}
#else
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 colour;
layout(location = 2) flat in uint shape;
layout(location = 0) out vec4 result;
void main() {
    result = particle_fragment(uv, colour, shape);
}
#endif
