// apps/surface-meter/src/bar.wgsl
#include <metal_stdlib>
using namespace metal;

struct Bar {
    packed_float4 rect;
    uchar4 color;
};
static_assert(sizeof(Bar) == 20, "Meter instance stride");

struct Corner {
    float4 position [[position]];
    float4 color [[user(locn0)]];
};

#if EXACT_ENTRY == 0
vertex Corner corner(uint index [[vertex_id]], uint instance [[instance_id]],
                     device const Bar *bars [[buffer(29)]], constant uint &length [[buffer(30)]]) {
    if (instance >= length / sizeof(Bar))
        return {};
    Bar bar = bars[instance];
    float4 rect = bar.rect;
    float2 at = float2(index & 1u, index >> 1u);
    return {float4(mix(rect.xy, rect.zw, at), 0.0f, 1.0f), float4(bar.color) / 255.0f};
}
#elif EXACT_ENTRY == 1
fragment float4 fill(Corner in [[stage_in]]) {
    return in.color;
}
#else
#error Unexpected bar entry
#endif
