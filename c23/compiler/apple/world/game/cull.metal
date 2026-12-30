// game/fixtures/vector-swarm/src/cull_swarm.wgsl
#include "quad.h"

#if !defined(EXACT_ENTRY) || EXACT_ENTRY != 0
#error Select cull_main (0)
#endif

struct DroneInput {
    float4 pos_radius_kind;
    float4 vel_alive_phase;
};

struct VisibleInstance {
    float4 pos_radius_angle;
    float4 color;
};

struct CullParams {
    uint drone_count;
    float aspect;
    float time;
    uint direct_count;
};

struct DrawArgs {
    uint index_count;
    uint instance_count;
    atomic_uint rejected[2];
    uint first_instance;
};
static_assert(sizeof(DrawArgs) == 20, "DrawIndexedIndirect stride");

kernel void cull_main(uint idx [[thread_index_in_threadgroup]],
                      constant CullParams &params [[buffer(0)]],
                      device const DroneInput *drones [[buffer(1)]],
                      device VisibleInstance *visible_instances [[buffer(2)]],
                      device DrawArgs &indirect [[buffer(3)]],
                      constant uint2 &lengths [[buffer(METAL_SIZES)]]) {
    uint capacity = min(lengths.x / uint(sizeof(DroneInput)), lengths.y / uint(sizeof(VisibleInstance)));
    uint n = min(min(params.drone_count, 64u), capacity);
    uint bit = 1u << (idx % 32u);
    float4 drone = float4(0);
    bool visible = false;
    if (idx < n) {
        DroneInput d = drones[idx];
        drone = d.pos_radius_kind;
        visible = d.vel_alive_phase.z >= 0.5f && all(abs(drone.xy) <= float2(0.96f));
        if (!visible)
            atomic_fetch_or_explicit(&indirect.rejected[idx / 32u], bit, memory_order_relaxed);
    }
    threadgroup_barrier(mem_flags::mem_device);

    // The masks occupy first_index and base_vertex until every lane has read its prefix.
    uint low = 0, high = 0;
    if (visible || idx == 0) {
        low = atomic_load_explicit(&indirect.rejected[0], memory_order_relaxed);
        if (idx >= 32 || idx == 0)
            high = atomic_load_explicit(&indirect.rejected[1], memory_order_relaxed);
    }
    threadgroup_barrier(mem_flags::mem_device);
    if (idx == 0) {
        uint count = n - popcount(low) - popcount(high);
        indirect.instance_count = count;
        atomic_store_explicit(&indirect.rejected[0], 0u, memory_order_relaxed);
        atomic_store_explicit(&indirect.rejected[1], 0u, memory_order_relaxed);
        for (uint i = count; i < min(params.direct_count, n); ++i)
            visible_instances[i].pos_radius_angle = float4(0);
    }
    if (!visible)
        return;

    uint earlier = bit - 1u;
    uint skipped = idx < 32 ? popcount(low & earlier) : popcount(low) + popcount(high & earlier);
    uint kind = uint(drone.w + 0.5f);
    float4 color = float4(0.15f, 0.95f, 1, 1);
    if (kind == 1)
        color = float4(1, 0.25f, 0.72f, 1);
    else if (kind == 2)
        color = float4(1, 0.82f, 0.22f, 1);
    float angle = params.time * (1.5f + float(kind) * 0.7f) + float(idx) * 0.45f;
    visible_instances[idx - skipped] = VisibleInstance{float4(drone.xyz, angle), color};
}
