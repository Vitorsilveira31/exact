// game/fixtures/plant-life/src/ambient_mote.wgsl
#include "quad.h"

struct MoteVertex {
    float4 pos [[position]];
    float4 color [[user(locn0)]];
    float2 uv [[user(locn1)]];
};

#if !defined(EXACT_ENTRY)
#error Select vs_ambient_mote (0) or fs_ambient_mote (1)
#elif EXACT_ENTRY == 0
struct VisibleMote {
    float4 pos_radius_alpha;
    float4 color;
};

vertex MoteVertex vs_ambient_mote(uint index [[vertex_id]], uint inst [[instance_id]],
                                  constant float4 &view [[buffer(0)]],
                                  device const VisibleMote *visible_motes [[buffer(1)]],
                                  device const float2 *corners [[buffer(METAL_INSTANCES)]],
                                  constant uint2 &lengths [[buffer(METAL_SIZES)]]) {
    if (inst >= lengths.x / sizeof(VisibleMote) || index >= lengths.y / sizeof(float2))
        return {};
    VisibleMote mote = visible_motes[inst];
    float2 corner = corners[index];
    float2 offset = corner * mote.pos_radius_alpha.z;
    if (view.x > 1.0f)
        offset.x /= view.x;
    else
        offset.y *= view.x;
    float2 pos = mote.pos_radius_alpha.xy + offset;
    return {float4(pos.x, -pos.y, 0, 1), mote.color, corner};
}
#elif EXACT_ENTRY == 1
fragment float4 fs_ambient_mote(MoteVertex v [[stage_in]]) {
    float dist = length(v.uv);
    float glow = smoothstep(0.0f, 1.0f, 1.0f - dist);
    float core = smoothstep(0.0f, 0.45f, 0.45f - dist);
    float3 rgb = mix(v.color.rgb, float3(1, 0.99f, 0.92f), core * 0.7f);
    return float4(rgb, v.color.a * glow * glow);
}
#else
#error Unexpected ambient mote entry
#endif
