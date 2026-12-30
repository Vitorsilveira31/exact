// gpu/painter/src/glyph.wgsl
#include "quad.h"

struct GlyphVertex {
    float4 pos [[position]];
    uint2 atlas_origin [[user(locn0), flat]];
    int2 rect_origin [[user(locn1), flat]];
    float4 color [[user(locn2), flat]];
};

inline uint2 glyph_texel(GlyphVertex v) {
    int2 local = int2(floor(v.pos.xy)) - v.rect_origin;
    return uint2(int2(v.atlas_origin) + local);
}

#if EXACT_ENTRY == 0
vertex GlyphVertex vs_glyph(uint index [[vertex_id]], uint instance [[instance_id]],
                            constant float4 &viewport [[buffer(0)]],
                            device const PainterInstance *items [[buffer(METAL_INSTANCES)]],
                            constant uint &length [[buffer(METAL_SIZES)]]) {
    if (instance >= length / sizeof(PainterInstance))
        return {};
    PainterInstance item = items[instance];
    float4 rect = item.rect;
    float2 pixel = quad_pixel(rect, index);
    uint2 origin = uint2(item.origin & 0xffffu, item.origin >> 16);
    return {clip_position(pixel / viewport.xy), origin, int2(floor(rect.xy)), item.color};
}
#elif EXACT_ENTRY == 1
fragment float4 fs_glyph_alpha(GlyphVertex v [[stage_in]],
                               texture2d<float, access::read> alpha_atlas [[texture(0)]]) {
    return v.color * atlas_read(alpha_atlas, glyph_texel(v)).r;
}
#elif EXACT_ENTRY == 2
fragment float4 fs_glyph_color(GlyphVertex v [[stage_in]],
                               texture2d<float, access::read> color_atlas [[texture(0)]]) {
    return atlas_read(color_atlas, glyph_texel(v)) * v.color.a;
}
#else
#error Unexpected glyph entry
#endif
