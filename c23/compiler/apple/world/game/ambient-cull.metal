// game/fixtures/plant-life/src/cull_ambient.wgsl
#include "quad.h"

#if !defined(EXACT_ENTRY) || EXACT_ENTRY != 0
#error Select cull_ambient_main (0)
#endif

struct MoteSeed {
    float4 base_pos_size;
    float4 drift_speed_hue;
};
struct VisibleMote {
    float4 pos_radius_alpha;
    float4 color;
};
struct CullParams {
    uint mote_count;
    float time_s, twilight, aspect;
};

kernel void cull_ambient_main(uint idx [[thread_position_in_grid]],
                              constant CullParams &params [[buffer(0)]],
                              device const MoteSeed *seeds [[buffer(1)]],
                              device VisibleMote *visible_motes [[buffer(2)]],
                              device atomic_uint *indirect [[buffer(3)]],
                              constant uint2 &lengths [[buffer(METAL_SIZES)]]) {
    if (idx >= params.mote_count || idx >= lengths.x / sizeof(MoteSeed))
        return;
    MoteSeed s = seeds[idx];
    float t = params.time_s;
    float phase = s.base_pos_size.w;
    float raw_x = s.base_pos_size.x + t * s.drift_speed_hue.x + sin(t * 0.65f + phase) * 0.06f;
    float raw_y = s.base_pos_size.y + t * s.drift_speed_hue.y + cos(t * 0.52f + phase * 1.3f) * 0.05f;
    float2 pos = fract(float2(raw_x, raw_y) * 0.5f + 0.5f) * 2.0f - 1.0f;
    if (abs(pos.x) > 0.94f || pos.y < -0.78f || pos.y > 0.80f)
        return;
    float twinkle = 0.5f + 0.5f * sin(t * s.drift_speed_hue.z + phase * 2.1f);
    float alpha = mix(0.26f + 0.30f * twinkle, 0.38f + 0.56f * twinkle * twinkle, params.twilight);
    if (alpha < 0.14f)
        return;
    uint slot = atomic_fetch_add_explicit(&indirect[1], 1u, memory_order_relaxed);
    if (slot >= lengths.y / sizeof(VisibleMote))
        return;
    float warm = s.drift_speed_hue.w;
    float3 day = mix(float3(1, 0.90f, 0.52f), float3(1, 0.96f, 0.78f), warm);
    float3 night = mix(float3(0.84f, 1, 0.36f), float3(1, 0.80f, 0.28f), warm);
    float3 rgb = mix(day, night, params.twilight);
    float radius = s.base_pos_size.z * mix(0.85f, 1.30f, params.twilight) * (0.82f + 0.34f * twinkle);
    visible_motes[slot] = VisibleMote{float4(pos, radius, alpha), float4(rgb, alpha)};
}
