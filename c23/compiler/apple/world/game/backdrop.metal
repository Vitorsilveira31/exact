// game/2d/src/shader.rs, sprites [1, 1, 0]
#include <metal_stdlib>
using namespace metal;

struct SpriteVertex {
    float4 position [[position]];
    float2 uv [[user(locn0)]];
    float4 colour [[user(locn1)]];
    uint payload_index [[user(locn2), flat]];
    uint meta_word [[user(locn3), flat]];
};

#if EXACT_ENTRY == 0
#include "../../../surface/render-core/sprite-shader.h"

enum : uint { METAL_INSTANCES = 29, METAL_SIZES = 30 };

struct Globals {
    float4x4 view_proj;
    float2 viewport;
    float phase;
    uint instance_base;
    float4x4 reads[4];
};

// Byte lengths follow runtime storage declarations, then the vertex layout.
struct Sizes {
    uint before, now, records, order, payloads, corners;
};

static_assert(sizeof(Globals) == 336, "Core globals size");
static_assert(sizeof(SpriteRecord) == 20, "Record stride");
static_assert(sizeof(SpritePayload) == 48, "2D payload stride");

inline SpritePose pose(device const float *values, uint size, uint start) {
    uint last = size / 4u - 1u;
    SpritePose p;
    for (uint i = 0; i < 3; ++i) {
        p.translation[i] = values[min(start + i, last)];
        p.scale[i] = values[min(start + 7u + i, last)];
    }
    for (uint i = 0; i < 4; ++i)
        p.rotation[i] = values[min(start + 3u + i, last)];
    return p;
}

vertex SpriteVertex sprite_vertex(uint index [[vertex_id]], uint instance [[instance_id]],
                                  constant Globals &globals [[buffer(0)]],
                                  device const float *before [[buffer(1)]],
                                  device const float *now [[buffer(2)]],
                                  device const SpriteRecord *records [[buffer(3)]],
                                  device const uint *order [[buffer(4)]],
                                  device const SpritePayload *payloads [[buffer(5)]],
                                  device const float2 *corners [[buffer(METAL_INSTANCES)]],
                                  constant Sizes &sizes [[buffer(METAL_SIZES)]]) {
    if (index >= sizes.corners / sizeof(float2) || sizes.before < 4 || sizes.now < 4
        || sizes.order < 4 || sizes.records < sizeof(SpriteRecord) || sizes.payloads < sizeof(SpritePayload))
        return {};
    uint record_index = order[min(instance, sizes.order / 4u - 1u)];
    SpriteRecord record = records[min(record_index, sizes.records / 20u - 1u)];
    SpriteVertex out = {};
    if ((record.word1 & 15u) <= 1u) {
        SpritePayload p = payloads[min(record.payload, sizes.payloads / 48u - 1u)];
        uint start = pose_start(record.pose, globals.instance_base);
        float2 corner = corners[index];
        out.position = sprite_position(globals.view_proj, globals.phase, pose(before, sizes.before, start),
                                       pose(now, sizes.now, start), corner, p, record.word1);
        out.uv = sprite_uv(corner, p);
    }
    out.colour = float4(as_type<uchar4>(record.word0)) / 255.0f;
    out.payload_index = record.payload;
    out.meta_word = record.word1;
    return out;
}
#elif EXACT_ENTRY == 1
fragment float4 sprite_fragment(SpriteVertex in [[stage_in]], texture2d<float> atlas [[texture(0)]],
                                sampler sprite_sampler [[sampler(0)]]) {
    if ((in.meta_word & 15u) != 0u)
        return float4(0);
    float4 color = atlas.sample(sprite_sampler, in.uv, level(0.0f)) * in.colour;
    if (((in.meta_word >> 4u) & 3u) == 0u)
        color.a = 1.0f;
    return color;
}
#else
#error Unexpected backdrop entry
#endif
