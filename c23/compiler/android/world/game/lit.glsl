#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_samplerless_texture_functions : require
// game/3d/src/producer.rs, Plant Life lighting pass
#include "../../../surface/render-core/lit-shader.h"

#if LIT_VERTEX
layout(location = 0) in vec3 at;
layout(location = 1) in vec3 vertex_normal;
layout(location = 2) in vec4 vertex_colour;
#if EXACT_ENTRY != 0
layout(location = 3) in vec2 vertex_uv;
#endif
layout(location = 0) out vec3 world;
layout(location = 1) out vec3 normal;
layout(location = 2) out vec4 colour;
layout(location = 3) flat out uint material;
layout(location = 4) out vec2 uv;
layout(location = 5) flat out uint over;
void main() {
#if EXACT_ENTRY == 0
    vec2 vertex_uv = vec2(0);
#endif
    LitOut item = transform_solid(at, vertex_normal, vertex_colour, vertex_uv, uint(gl_InstanceIndex));
    gl_Position = item.position;
    gl_PointSize = 1.0;
    world = item.world;
    normal = item.normal;
    colour = item.colour;
    material = item.material;
    uv = item.uv;
    over = item.over;
}
#elif EXACT_ENTRY == 4
layout(location = 0) in vec2 at;
void main() {
    gl_Position = vec4(at, 0, 1);
    gl_PointSize = 1.0;
}
#elif EXACT_ENTRY == 5
layout(location = 0) out vec4 result;
void main() {
    result = sky_fragment(gl_FragCoord.xy);
}
#else
layout(location = 0) in vec3 world;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec4 colour;
layout(location = 3) flat in uint material;
layout(location = 4) in vec2 uv;
layout(location = 5) flat in uint over;
#if !LIT_DEPTH
layout(location = 0) out vec4 result;
#endif
void main() {
    LitOut v = LitOut(gl_FragCoord, world, normal, colour, material, uv, over);
#if LIT_DEPTH
    depth_fragment(v);
#else
    result = shade(v, gl_FrontFacing);
#endif
}
#endif
