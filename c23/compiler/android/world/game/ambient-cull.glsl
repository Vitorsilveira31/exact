#version 450
// game/fixtures/plant-life/src/cull_ambient.wgsl
#if !defined(EXACT_ENTRY) || EXACT_ENTRY != 0
#error Select cull_ambient_main (0)
#endif

struct MoteSeed {
    vec4 base_pos_size;
    vec4 drift_speed_hue;
};
struct VisibleMote {
    vec4 pos_radius_alpha;
    vec4 color;
};

layout(set = 0, binding = 0, std140) uniform CullParams {
    uint mote_count;
    float time_s;
    float twilight;
    float aspect;
} params;
layout(set = 0, binding = 1, std430) readonly buffer Seeds {
    MoteSeed seeds[];
};
layout(set = 0, binding = 2, std430) buffer Visible {
    VisibleMote visible_motes[];
};
layout(set = 0, binding = 3, std430) buffer Indirect {
    uint args[5];
};

layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;
void main() {
    uint idx = gl_GlobalInvocationID.x;
    if (idx >= params.mote_count || idx >= uint(seeds.length()))
        return;
    MoteSeed s = seeds[idx];
    float t = params.time_s;
    float phase = s.base_pos_size.w;
    float raw_x = s.base_pos_size.x + t * s.drift_speed_hue.x + sin(t * 0.65 + phase) * 0.06;
    float raw_y = s.base_pos_size.y + t * s.drift_speed_hue.y + cos(t * 0.52 + phase * 1.3) * 0.05;
    vec2 pos = fract(vec2(raw_x, raw_y) * 0.5 + 0.5) * 2.0 - 1.0;
    if (abs(pos.x) > 0.94 || pos.y < -0.78 || pos.y > 0.80)
        return;
    float twinkle = 0.5 + 0.5 * sin(t * s.drift_speed_hue.z + phase * 2.1);
    float alpha = mix(0.26 + 0.30 * twinkle, 0.38 + 0.56 * twinkle * twinkle, params.twilight);
    if (alpha < 0.14)
        return;
    uint slot = atomicAdd(args[1], 1u);
    if (slot >= uint(visible_motes.length()))
        return;
    float warm = s.drift_speed_hue.w;
    vec3 day = mix(vec3(1.0, 0.90, 0.52), vec3(1.0, 0.96, 0.78), warm);
    vec3 night = mix(vec3(0.84, 1.0, 0.36), vec3(1.0, 0.80, 0.28), warm);
    vec3 rgb = mix(day, night, params.twilight);
    float radius = s.base_pos_size.z * mix(0.85, 1.30, params.twilight) * (0.82 + 0.34 * twinkle);
    visible_motes[slot] = VisibleMote(vec4(pos, radius, alpha), vec4(rgb, alpha));
}
