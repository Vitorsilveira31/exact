#version 450

// game/fixtures/vector-swarm/src/swarm_mesh.wgsl
#if !defined(EXACT_ENTRY) || EXACT_ENTRY < 0 || EXACT_ENTRY > 1
#error Select vs_drone (0) or fs_drone (1)
#endif

#if EXACT_ENTRY == 0
struct VisibleInstance {
    vec4 pos_radius_angle;
    vec4 color;
};

layout(set = 0, binding = 0, std140) uniform ViewParams {
    float aspect;
    float pulse_r;
    float pulse_alpha;
    float time;
} view;
layout(set = 0, binding = 1, std430) readonly buffer Instances {
    VisibleInstance visible_instances[];
};
layout(location = 0) in vec2 local_pos;
layout(location = 1) in float radial;
layout(location = 0) out vec4 tint;
layout(location = 1) out float distance_from_center;

void main() {
    if (uint(gl_InstanceIndex) >= uint(visible_instances.length())) {
        gl_Position = vec4(0.0);
        gl_PointSize = 1.0;
        tint = vec4(0.0);
        distance_from_center = 0.0;
        return;
    }
    VisibleInstance item = visible_instances[gl_InstanceIndex];
    float c = cos(item.pos_radius_angle.w);
    float s = sin(item.pos_radius_angle.w);
    vec2 rot = vec2(local_pos.x * c - local_pos.y * s, local_pos.x * s + local_pos.y * c);
    vec2 world = item.pos_radius_angle.xy + rot * item.pos_radius_angle.z;
    if (view.aspect > 1.0)
        world.x /= view.aspect;
    else
        world.y *= view.aspect;
    gl_Position = vec4(world.x, -world.y, 0, 1);
    gl_PointSize = 1.0;
    tint = item.color;
    distance_from_center = radial;
}
#else
layout(location = 0) in vec4 tint;
layout(location = 1) in float distance_from_center;
layout(location = 0) out vec4 result;

void main() {
    float core = smoothstep(0.0, 0.55, 0.55 - distance_from_center);
    result = vec4(mix(tint.rgb, vec3(1.0), core * 0.65), 1.0);
}
#endif
