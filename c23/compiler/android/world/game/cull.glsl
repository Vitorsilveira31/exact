#version 450

// game/fixtures/vector-swarm/src/cull_swarm.wgsl
#if !defined(EXACT_ENTRY) || EXACT_ENTRY != 0
#error Select cull_main (0)
#endif

struct DroneInput {
    vec4 pos_radius_kind;
    vec4 vel_alive_phase;
};

struct VisibleInstance {
    vec4 pos_radius_angle;
    vec4 color;
};

layout(set = 0, binding = 0, std140) uniform CullParams {
    uint drone_count;
    float aspect;
    float time;
    uint direct_count;
} params;
layout(set = 0, binding = 1, std430) readonly buffer Inputs {
    DroneInput drones[];
};
layout(set = 0, binding = 2, std430) buffer Instances {
    VisibleInstance visible_instances[];
};
layout(set = 0, binding = 3, std430) coherent buffer DrawArgs {
    uint index_count;
    uint instance_count;
    uint rejected[2];
    uint first_instance;
} indirect;

layout(local_size_x = 64) in;
void main() {
    uint idx = gl_LocalInvocationIndex;
    uint capacity = uint(min(drones.length(), visible_instances.length()));
    uint n = min(min(params.drone_count, 64u), capacity);
    uint bit = 1u << (idx % 32u);
    vec4 drone = vec4(0.0);
    bool visible = false;
    if (idx < n) {
        DroneInput d = drones[idx];
        drone = d.pos_radius_kind;
        visible = d.vel_alive_phase.z >= 0.5 && all(lessThanEqual(abs(drone.xy), vec2(0.96)));
        if (!visible)
            atomicOr(indirect.rejected[idx / 32u], bit);
    }
    memoryBarrierBuffer();
    barrier();

    // The masks occupy first_index and base_vertex until every lane has read its prefix.
    uint low = 0u, high = 0u;
    if (visible || idx == 0u) {
        low = indirect.rejected[0];
        if (idx >= 32u || idx == 0u)
            high = indirect.rejected[1];
    }
    memoryBarrierBuffer();
    barrier();
    if (idx == 0u) {
        uint count = n - uint(bitCount(low) + bitCount(high));
        indirect.instance_count = count;
        indirect.rejected[0] = 0u;
        indirect.rejected[1] = 0u;
        for (uint i = count; i < min(params.direct_count, n); ++i)
            visible_instances[i].pos_radius_angle = vec4(0.0);
    }
    if (!visible)
        return;

    uint earlier = bit - 1u;
    uint skipped = uint(idx < 32u ? bitCount(low & earlier) : bitCount(low) + bitCount(high & earlier));
    uint kind = uint(drone.w + 0.5);
    vec4 color = vec4(0.15, 0.95, 1, 1);
    if (kind == 1u)
        color = vec4(1, 0.25, 0.72, 1);
    else if (kind == 2u)
        color = vec4(1, 0.82, 0.22, 1);
    float angle = params.time * (1.5 + float(kind) * 0.7) + float(idx) * 0.45;
    visible_instances[idx - skipped] = VisibleInstance(vec4(drone.xyz, angle), color);
}
