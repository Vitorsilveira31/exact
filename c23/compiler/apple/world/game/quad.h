// gpu/painter/src/shaders.rs
#ifndef EXACT_GAME_QUAD_H
#define EXACT_GAME_QUAD_H
#include <metal_stdlib>
using namespace metal;

enum : uint { METAL_INSTANCES = 29, METAL_SIZES = 30 };

struct PainterInstance {
    packed_float4 rect;
    uint origin;
    packed_float4 color;
};
static_assert(sizeof(PainterInstance) == 36, "Painter instance stride");

inline float2 quad_pixel(float4 rect, uint index) {
    const float2 corners[6] = {
        float2(0, 0), float2(1, 0), float2(0, 1),
        float2(0, 1), float2(1, 0), float2(1, 1),
    };
    return rect.xy + rect.zw * corners[min(index, 5u)];
}

inline float4 clip_position(float2 point) {
    return float4(point * float2(2, -2) + float2(-1, 1), 0, 1);
}

inline float4 atlas_read(texture2d<float, access::read> atlas, uint2 coord) {
    if (coord.x >= atlas.get_width() || coord.y >= atlas.get_height())
        return float4(0);
    return atlas.read(coord);
}

inline float coverage(texture2d<float, access::read> atlas, uint offset) {
    uint pitch = max(atlas.get_width(), 1u);
    return atlas_read(atlas, uint2(offset % pitch, offset / pitch)).r;
}
#endif
