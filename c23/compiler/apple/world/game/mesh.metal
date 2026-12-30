// game/fixtures/vector-swarm/src/swarm_mesh.wgsl
#include "quad.h"

struct DroneVertex {
    float4 pos [[position]];
    float4 color [[user(locn0)]];
    float radial [[user(locn1)]];
};

#if !defined(EXACT_ENTRY)
#error Select vs_drone (0) or fs_drone (1)
#elif EXACT_ENTRY == 0
struct VisibleInstance {
    float4 pos_radius_angle;
    float4 color;
};

struct MeshVertex {
    packed_float2 local_pos;
    float radial;
};
static_assert(sizeof(MeshVertex) == 12, "Drone vertex stride");

vertex DroneVertex vs_drone(uint index [[vertex_id]], uint instance [[instance_id]],
                            constant float4 &view [[buffer(0)]],
                            device const VisibleInstance *visible_instances [[buffer(1)]],
                            device const MeshVertex *vertices [[buffer(METAL_INSTANCES)]],
                            constant uint2 &lengths [[buffer(METAL_SIZES)]]) {
    if (instance >= lengths.x / sizeof(VisibleInstance) || index >= lengths.y / sizeof(MeshVertex))
        return {};
    VisibleInstance item = visible_instances[instance];
    MeshVertex point = vertices[index];
    float2 local = point.local_pos;
    float c = cos(item.pos_radius_angle.w);
    float s = sin(item.pos_radius_angle.w);
    float2 rot = float2(local.x * c - local.y * s, local.x * s + local.y * c);
    float2 world = item.pos_radius_angle.xy + rot * item.pos_radius_angle.z;
    if (view.x > 1)
        world.x /= view.x;
    else
        world.y *= view.x;
    return {float4(world.x, -world.y, 0, 1), item.color, point.radial};
}
#elif EXACT_ENTRY == 1
fragment float4 fs_drone(DroneVertex v [[stage_in]]) {
    float core = smoothstep(0.0f, 0.55f, 0.55f - v.radial);
    return float4(mix(v.color.rgb, float3(1), core * 0.65f), 1);
}
#else
#error Unexpected drone entry
#endif
