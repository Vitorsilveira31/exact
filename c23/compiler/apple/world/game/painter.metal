// gpu/painter/src/shaders.rs
#include "quad.h"

struct PaintVertex {
    float4 pos [[position]];
    uint origin [[user(locn0), flat]];
    uint left [[user(locn1), flat]];
    float4 color [[user(locn2), flat]];
};

#if EXACT_ENTRY == 0
vertex PaintVertex vs_main(uint index [[vertex_id]], uint instance [[instance_id]],
                           constant float4 &viewport [[buffer(0)]],
                           device const PainterInstance *items [[buffer(METAL_INSTANCES)]],
                           constant uint &length [[buffer(METAL_SIZES)]]) {
    if (instance >= length / sizeof(PainterInstance))
        return {};
    PainterInstance item = items[instance];
    float4 rect = item.rect;
    float2 pixel = quad_pixel(rect, index);
    return {clip_position(pixel / viewport.xy), item.origin, uint(max(rect.x, 0.0f)), item.color};
}
#elif EXACT_ENTRY == 1
fragment float4 fs_main(PaintVertex v [[stage_in]], texture2d<float, access::read> atlas [[texture(0)]]) {
    if (v.origin == 0xffffffffu)
        return v.color;
    uint offset = v.origin + (uint(v.pos.x) - v.left);
    return v.color * coverage(atlas, offset);
}
#else
#error Unexpected painter entry
#endif
