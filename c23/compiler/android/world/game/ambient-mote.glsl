#version 450
// game/fixtures/plant-life/src/ambient_mote.wgsl
#if !defined(EXACT_ENTRY)
#error Select vs_ambient_mote (0) or fs_ambient_mote (1)
#elif EXACT_ENTRY == 0
struct VisibleMote {
    vec4 pos_radius_alpha;
    vec4 color;
};
layout(set = 0, binding = 0, std140) uniform View {
    float aspect;
    float twilight;
    float time_s;
    float padding;
} view;
layout(set = 0, binding = 1, std430) readonly buffer Visible {
    VisibleMote visible_motes[];
};
layout(location = 0) in vec2 corner;
layout(location = 0) out vec4 color;
layout(location = 1) out vec2 uv;

void main() {
    uint inst = min(uint(gl_InstanceIndex), uint(visible_motes.length()) - 1u);
    VisibleMote mote = visible_motes[inst];
    vec2 offset = corner * mote.pos_radius_alpha.z;
    if (view.aspect > 1.0)
        offset.x /= view.aspect;
    else
        offset.y *= view.aspect;
    gl_Position = vec4(mote.pos_radius_alpha.xy + offset, 0.0, 1.0);
    gl_PointSize = 1.0;
    color = mote.color;
    uv = corner;
}
#elif EXACT_ENTRY == 1
layout(location = 0) in vec4 color;
layout(location = 1) in vec2 uv;
layout(location = 0) out vec4 target;

void main() {
    float dist = length(uv);
    float glow = smoothstep(0.0, 1.0, 1.0 - dist);
    float core = smoothstep(0.0, 0.45, 0.45 - dist);
    vec3 rgb = mix(color.rgb, vec3(1, 0.99, 0.92), core * 0.7);
    target = vec4(rgb, color.a * glow * glow);
}
#else
#error Unexpected ambient mote entry
#endif
