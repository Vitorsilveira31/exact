// game/post/src/post.wgsl and game/render-core/src/shader.rs
#include <metal_stdlib>
using namespace metal;

#if !defined(EXACT_ENTRY) || EXACT_ENTRY < 0 || EXACT_ENTRY > 17
#error Select a post shader entry from 0 through 17
#endif

struct PostVertex {
    float4 position [[position]];
    uint payload [[user(locn0), flat]];
#if EXACT_ENTRY >= 12
    float2 uv [[user(locn1)]];
#endif
};

#if EXACT_ENTRY == 0 || EXACT_ENTRY == 12
struct Record {
    uint pose, payload, word0, word1, clip;
};
static_assert(sizeof(Record) == 20, "Post record stride");
#if EXACT_ENTRY == 0
#define POST_NAME post_vertex
#else
#define POST_NAME bloom_vertex
#endif
vertex PostVertex POST_NAME(uint index [[vertex_id]], uint instance [[instance_id]],
                            device const Record *records [[buffer(0)]],
                            device const uint *order [[buffer(1)]],
                            constant uint *sizes [[buffer(30)]]) {
    if (index >= 3 || sizes[2] < sizeof(Record) || sizes[3] < 4)
        return {};
    const float2 corners[3] = {float2(-1, -1), float2(3, -1), float2(-1, 3)};
    float2 p = corners[index];
    uint i = order[min(instance, sizes[3] / 4u - 1u)];
    PostVertex out;
    out.position = float4(p, 1, 1);
    out.payload = records[min(i, sizes[2] / 20u - 1u)].payload;
#if EXACT_ENTRY == 12
    out.uv = p * float2(0.5f, -0.5f) + 0.5f;
#endif
    return out;
}
#else
struct Globals {
    float4x4 view_proj;
    float2 viewport;
    float phase;
    uint instance_base;
    float4x4 reads[4];
};
struct PostPayload {
    float4 before[8];
    float4 now[8];
    uint4 stepped;
};
static_assert(sizeof(Globals) == 336, "Core globals size");
static_assert(sizeof(PostPayload) == 272, "Post payload stride");

#if EXACT_ENTRY == 1
#define POST_NAME post_fragment_0
#elif EXACT_ENTRY == 2
#define POST_NAME post_fragment_1
#elif EXACT_ENTRY == 3
#define POST_NAME post_fragment_2
#elif EXACT_ENTRY == 4
#define POST_NAME post_fragment_3
#elif EXACT_ENTRY == 5
#define POST_NAME post_fragment_6
#elif EXACT_ENTRY == 6
#define POST_NAME post_fragment_7
#elif EXACT_ENTRY == 7
#define POST_NAME post_fragment_8
#elif EXACT_ENTRY == 8
#define POST_NAME ao_single
#elif EXACT_ENTRY == 9
#define POST_NAME ao_trace
#elif EXACT_ENTRY == 10
#define POST_NAME ao_blur_h
#elif EXACT_ENTRY == 11
#define POST_NAME ao_composite
#elif EXACT_ENTRY == 13
#define POST_NAME bloom_extract
#elif EXACT_ENTRY == 14
#define POST_NAME bloom_reduce
#elif EXACT_ENTRY == 15
#define POST_NAME bloom_expand
#elif EXACT_ENTRY == 16
#define POST_NAME bloom_single
#elif EXACT_ENTRY == 17
#define POST_NAME bloom_compose
#endif

typedef float2 vec2;
typedef float3 vec3;
typedef float4 vec4;
typedef int2 ivec2;
typedef uint4 uvec4;
typedef float4x4 mat4;

#define POST_SIZE(tex) int2(tex.get_width(), tex.get_height())
#define POST_LOAD(tex, px) tex.read(uint2(px))
#define POST_DEPTH(px) post_depth.read(uint2(px))
#define POST_SAMPLE(tex, uv) tex.sample(bloom_filter, uv, level(0.0f)).rgb
#define POST_ATTRIBUTE inline
#define POST_PAYLOAD if (sizes[4] < 272u) return float4(0); \
    device const PostPayload &payload = payloads[min(v.payload, sizes[4] / 272u - 1u)]
#define POST_DATA payload
#define POST_BODY fragment float4 POST_NAME(PostVertex v [[stage_in]] POST_BUFFERS POST_TEXTURES POST_FILTER)
#if EXACT_ENTRY == 14
#define POST_BUFFERS
#elif EXACT_ENTRY == 10
#define POST_BUFFERS , constant Globals &globals [[buffer(0)]]
#else
#define POST_BUFFERS , constant Globals &globals [[buffer(0)]], device const PostPayload *payloads [[buffer(1)]], \
                      constant uint *sizes [[buffer(30)]]
#endif
#if EXACT_ENTRY == 14 || EXACT_ENTRY == 15 || EXACT_ENTRY == 17
#define POST_FILTER , sampler bloom_filter [[sampler(0)]]
#else
#define POST_FILTER
#endif
#define POST_COLOUR , texture2d<float, access::read> post_colour [[texture(0)]]
#define POST_Z , depth2d<float, access::read> post_depth [[texture(1)]]
#if EXACT_ENTRY <= 4 || EXACT_ENTRY == 8
#define POST_TEXTURES POST_COLOUR POST_Z
#elif EXACT_ENTRY == 9
#define POST_TEXTURES , depth2d<float, access::read> post_depth [[texture(0)]]
#elif EXACT_ENTRY == 11
#define POST_TEXTURES POST_COLOUR POST_Z, texture2d<float, access::read> post_extra [[texture(2)]]
#elif EXACT_ENTRY == 14 || EXACT_ENTRY == 15
#define POST_TEXTURES , texture2d<float> post_colour [[texture(0)]]
#elif EXACT_ENTRY == 17
#define POST_TEXTURES POST_COLOUR, texture2d<float> post_extra [[texture(1)]]
#else
#define POST_TEXTURES POST_COLOUR
#endif
#include "../../../surface/render-core/post-shader.h"
#endif
