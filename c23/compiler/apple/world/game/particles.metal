// game/3d/src/particles.wgsl
#include "quad.h"
#include "../../../surface/render-core/particle-shader.h"

#if EXACT_ENTRY == 0
struct ParticleSizes {
    uint before, now, records, order, payloads;
};
static_assert(sizeof(ParticleGlobals) == 352 && sizeof(ParticlePayload) == 160, "Particle layout");
static_assert(sizeof(SpriteRecord) == 20, "Particle record stride");

inline float3 particle_translation(device const float *values, uint size, uint start) {
    uint last = size / 4u - 1u;
    return float3(values[min(start, last)], values[min(start + 1u, last)], values[min(start + 2u, last)]);
}

vertex ParticleOut p3d_vertex(uint index [[vertex_id]], uint instance [[instance_id]],
                              constant ParticleGlobals &globals [[buffer(0)]],
                              device const float *before [[buffer(1)]],
                              device const float *now [[buffer(2)]],
                              device const SpriteRecord *records [[buffer(3)]],
                              device const uint *order [[buffer(4)]],
                              device const ParticlePayload *payloads [[buffer(5)]],
                              constant ParticleSizes &sizes [[buffer(METAL_SIZES)]]) {
    if (sizes.before < 4 || sizes.now < 4 || sizes.order < 4 || sizes.records < sizeof(SpriteRecord)
        || sizes.payloads < sizeof(ParticlePayload))
        return {};
    uint i = order[min(instance, sizes.order / 4u - 1u)];
    SpriteRecord record = records[min(i, sizes.records / 20u - 1u)];
    uint start = pose_start(record.pose, globals.instance_base);
    float3 translation = pose_mix(particle_translation(before, sizes.before, start),
                                  particle_translation(now, sizes.now, start), globals.phase);
    return particle_vertex(index, globals.view_proj, globals.clock_tick, translation,
                           payloads[min(record.payload, sizes.payloads / 160u - 1u)]);
}
#else
fragment float4 p3d_fragment(ParticleOut item [[stage_in]]) {
    return particle_fragment(item.uv, item.colour, item.shape);
}
#endif
