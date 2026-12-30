// game/3d/src/producer.rs, Plant Life lighting pass
#include "quad.h"
#include "../../../surface/render-core/lit-shader.h"

#ifndef EXACT_STRIDE
#if EXACT_ENTRY == 4
#define EXACT_STRIDE 8
#elif EXACT_ENTRY == 0
#define EXACT_STRIDE 28
#else
#define EXACT_STRIDE 36
#endif
#endif

#if LIT_VERTEX
#if EXACT_ENTRY == 0
#define VERTEX_NAME lit_vertex
#elif EXACT_ENTRY == 12
#define VERTEX_NAME model_vertex
#else
#define VERTEX_NAME model_missing_vertex
#endif

struct SolidVertex {
    packed_float3 at;
    packed_float3 normal;
    uchar4 colour;
#if EXACT_STRIDE == 36
    packed_float2 uv;
#endif
};
static_assert(sizeof(SolidVertex) == EXACT_STRIDE && (EXACT_ENTRY == 0 || EXACT_STRIDE == 36), "Solid vertex layout");

vertex LitOut VERTEX_NAME(uint index [[vertex_id]], uint instance [[instance_id]],
                          constant Globals &pass [[buffer(0)]],
                          device const float *before [[buffer(1)]],
                          device const float *now [[buffer(2)]],
                          device const SpriteRecord *records [[buffer(3)]],
                          device const uint *order [[buffer(4)]],
#if LIT_PAYLOADS
                          device const LitPayload *payloads [[buffer(5)]],
#endif
                          device const SolidVertex *vertices [[buffer(METAL_INSTANCES)]],
                          constant LitSizes &sizes [[buffer(METAL_SIZES)]]) {
    if (index >= sizes.vertices / sizeof(SolidVertex) || sizes.before < 4 || sizes.now < 4
        || sizes.order < 4 || sizes.records < sizeof(SpriteRecord))
        return {};
#if LIT_PAYLOADS
    if (sizes.payloads < sizeof(LitPayload))
        return {};
#endif
    LitStage stage = {
        &pass, &sizes, before, now, records, order,
#if LIT_PAYLOADS
        payloads,
#endif
    };
    SolidVertex v = vertices[index];
    float2 uv = float2(0);
#if EXACT_ENTRY != 0
    uv = v.uv;
#endif
    return stage.transform_solid(v.at, v.normal, float4(v.colour) / 255.0f, uv, instance);
}

#elif EXACT_ENTRY == 4
struct SkyVertex {
    packed_float2 at;
#if EXACT_STRIDE != 8
    float tail[(EXACT_STRIDE - 8) / 4];
#endif
};
static_assert(sizeof(SkyVertex) == EXACT_STRIDE, "Sky vertex layout");

vertex float4 lit_sky_vertex(uint index [[vertex_id]],
                            device const SkyVertex *vertices [[buffer(METAL_INSTANCES)]],
                            constant LitSizes &sizes [[buffer(METAL_SIZES)]]) {
    if (index >= sizes.vertices / sizeof(SkyVertex))
        return float4(0);
    return float4(float2(vertices[index].at), 0, 1);
}

#elif EXACT_ENTRY == 5
fragment float4 lit_sky_fragment(float4 position [[position]], constant Globals &pass [[buffer(0)]],
                                 device const LitPayload *payloads [[buffer(1)]],
                                 constant LitSizes &sizes [[buffer(METAL_SIZES)]]) {
    LitStage stage = {&pass, &sizes, payloads};
    return stage.sky_fragment(position.xy);
}
#else
#if EXACT_ENTRY == 1
#define FRAGMENT_NAME lit_opaque
#elif EXACT_ENTRY == 2
#define FRAGMENT_NAME lit_cutout
#elif EXACT_ENTRY == 3
#define FRAGMENT_NAME lit_cutout_depth
#elif EXACT_ENTRY == 6
#define FRAGMENT_NAME lit_opaque_sun
#elif EXACT_ENTRY == 7
#define FRAGMENT_NAME lit_cutout_sun
#elif EXACT_ENTRY == 8
#define FRAGMENT_NAME lit_blended
#elif EXACT_ENTRY == 9
#define FRAGMENT_NAME lit_blended_sun
#elif EXACT_ENTRY == 10
#define FRAGMENT_NAME fx_opaque_depth
#else
#define FRAGMENT_NAME fx_cutout_depth
#endif

#if LIT_DEPTH
fragment void FRAGMENT_NAME(
#else
fragment float4 FRAGMENT_NAME(bool front [[front_facing]],
#endif
    LitOut v [[stage_in]],
#if EXACT_ENTRY == 3
    device const LitPayload *payloads [[buffer(0)]],
#else
    constant Globals &pass [[buffer(0)]],
    device const LitPayload *payloads [[buffer(1)]],
#endif
#if LIT_PICTURES
    LIT_TEXTURE pic0 [[texture(0)]], LIT_TEXTURE pic1 [[texture(1)]],
    LIT_TEXTURE pic2 [[texture(2)]], LIT_TEXTURE pic3 [[texture(3)]],
    LIT_TEXTURE pic4 [[texture(4)]], LIT_TEXTURE pic5 [[texture(5)]],
    sampler wrap_sampler [[sampler(LIT_SUN ? 1 : 0)]],
    sampler edge_sampler [[sampler(LIT_SUN ? 2 : 1)]],
#endif
#if LIT_SHADE
    device const LitGrid *light_grid [[buffer(2)]], device const LitLamp *lamps [[buffer(3)]],
#endif
#if LIT_SUN
    sampler light_sampler [[sampler(0)]], depth2d<float> sun0 [[texture(6)]], depth2d<float> sun1 [[texture(7)]],
#endif
    constant LitSizes &sizes [[buffer(METAL_SIZES)]]) {
    LitStage stage = {
#if EXACT_ENTRY != 3
        &pass,
#endif
        &sizes, payloads,
#if LIT_PICTURES
        pic0, pic1, pic2, pic3, pic4, pic5, wrap_sampler, edge_sampler,
#endif
#if LIT_SHADE
        light_grid, reinterpret_cast<device const uint4 *>(light_grid + 1), lamps,
#endif
#if LIT_SUN
        light_sampler, sun0, sun1,
#endif
    };
#if LIT_DEPTH
    stage.depth_fragment(v);
#else
    return stage.shade(v, front);
#endif
}
#endif
