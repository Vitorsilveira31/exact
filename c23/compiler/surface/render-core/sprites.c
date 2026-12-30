// game/2d/src/{lib,encode}.rs and game/render-core/src/gpu/{emit,pipelines}.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM
#include "render-internal.h"
#include <string.h>

struct globals {
    float view_projection[16], viewport[2], phase;
    uint32_t instance_base;
    float reads[4][16];
};
struct pose {
    float translation[3], rotation[4], scale[3];
};
struct record {
    uint32_t pose, payload, tint, kind, clip;
};
struct payload {
    float size[2], pivot[2], uv[4], offset[2];
    uint32_t sample, extra;
};
static_assert(sizeof(struct globals) == 336);
static_assert(sizeof(struct pose) == 40);
static_assert(sizeof(struct record) == 20);
static_assert(sizeof(struct payload) == 48);

static bool prepare_pipeline(struct game_render_state *state, struct game_frame *frame, uint32_t own_layout) {
    // The atlas producer records part 1 with one word, whether it cuts out.
    const uint32_t words[] = {1, 1, 0};
    uint32_t shader = game_handle(state);
    if (!shader
        || !game_emit(frame, (struct game_command){
                                 .op = GAME_CREATE_BAKED_SHADER_MODULE,
                                 .handle = shader,
                                 .shader = {GAME_TEXT("sprites"), words, 3},
                             }))
        return false;
    const uint32_t groups[] = {state->core_layout, own_layout};
    uint32_t layout = game_handle(state);
    if (!layout
        || !game_emit(frame, (struct game_command){
                                 .op = GAME_CREATE_PIPELINE_LAYOUT,
                                 .handle = layout,
                                 .pipeline_layout = {groups, 2},
                             }))
        return false;

    const struct game_attribute position = {.format = GAME_FLOAT32X2};
    const struct game_vertex_layout quad = {.stride = 8, .attributes = &position, .count = 1};
    // The additive pipeline is lazy. Neither backdrop requests it.
    for (unsigned i = 0; i < 2; ++i) {
        struct game_pipeline pipeline = {
            .layout = layout,
            .shader = shader,
            .vertex = GAME_TEXT("sprite_vertex"),
            .fragment = GAME_TEXT("sprite_fragment"),
            .vertices = &quad,
            .vertex_count = 1,
            .format = state->format,
            .blend = true,
            .color = {GAME_SRC_ALPHA, GAME_ONE_MINUS_SRC_ALPHA, 0},
            .alpha = {GAME_ONE, GAME_ONE_MINUS_SRC_ALPHA, 0},
            .write_mask = 15,
            .depth = true,
            .depth_write = i == 0,
            .compare = GAME_GREATER_EQUAL,
            .topology = GAME_TRIANGLE_LIST,
            .samples = 1,
        };
        uint32_t handle = game_handle(state);
        if (!handle
            || !game_emit(frame, (struct game_command){
                                     .op = GAME_CREATE_RENDER_PIPELINE,
                                     .handle = handle,
                                     .pipeline = pipeline,
                                 }))
            return false;
        state->sprites.pipeline[i] = handle;
    }
    return true;
}

static bool prepare_atlas(struct game_render_state *state, struct game_frame *frame) {
    const struct game_binding_layout bindings[] = {
        {0, GAME_VERTEX_FRAGMENT, GAME_STORAGE_READ},
        {1, GAME_FRAGMENT, GAME_TEXTURE_SAMPLE},
        {2, GAME_FRAGMENT, GAME_SAMPLER_BINDING},
    };
    uint32_t layout = game_handle(state);
    if (!layout
        || !game_emit(frame,
                      (struct game_command){
                          .op = GAME_CREATE_BIND_GROUP_LAYOUT,
                          .handle = layout,
                          .group_layout = {bindings, 3},
                      })
        || !prepare_pipeline(state, frame, layout))
        return false;
    uint32_t view;
    uint8_t pixels[4 * 4 * 4];
    memset(pixels, 255, sizeof pixels);
    if (!game_texture(state, frame, 4, 4, GAME_RGBA8_UNORM, GAME_TEXTURE_BINDING | GAME_COPY_DST,
                      &state->sprites.atlas, &view)
        || !game_emit(frame, (struct game_command){
                                 .op = GAME_WRITE_TEXTURE,
                                 .handle = state->sprites.atlas,
                                 .write_texture = {{0, 0, 4, 4}, pixels, sizeof pixels, 16, 0},
                             }))
        return false;
    uint32_t sampler = game_handle(state);
    if (!sampler
        || !game_emit(frame, (struct game_command){
                                 .op = GAME_CREATE_SAMPLER,
                                 .handle = sampler,
                                 .sampler = {},
                             }))
        return false;

    const struct payload payload = {
        .size = {20, 20},
        .pivot = {0.5f, 0.5f},
        .uv = {0, 0, 1, 1},
        .sample = UINT32_MAX,
    };
    uint32_t payloads, bytes = GAME_MIRROR_MIN * sizeof payload;
    if (!game_buffer(state, frame, &payloads, GAME_STORAGE_BUFFER, bytes)
        || !game_write(frame, payloads, 0, &payload, sizeof payload))
        return false;
    const struct game_binding entries[] = {
        {0, GAME_BUFFER, payloads, 0, bytes},
        {1, GAME_TEXTURE_VIEW, view, 0, 0},
        {2, GAME_SAMPLER, sampler, 0, 0},
    };
    state->sprites.own = game_handle(state);
    return state->sprites.own
           && game_emit(frame, (struct game_command){
                                   .op = GAME_CREATE_BIND_GROUP,
                                   .handle = state->sprites.own,
                                   .group = {layout, entries, 3},
                               });
}

static bool prepare_backdrop(struct game_render_state *state, struct game_frame *frame, uint32_t tint) {
    const float quad[6][2] = {
        {-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f},
    };
    if (!game_buffer(state, frame, &state->sprites.quad, GAME_VERTEX_BUFFER, sizeof quad)
        || !game_write(frame, state->sprites.quad, 0, quad, sizeof quad)
        || !game_buffer(state, frame, &state->globals, GAME_UNIFORM_BUFFER, sizeof(struct globals))
        || !prepare_atlas(state, frame))
        return false;

    // Both backdrops are stationary. Each generation holds the same identity pose.
    const struct pose identity = {.rotation = {0, 0, 0, 1}, .scale = {1, 1, 1}};
    uint32_t poses[2], pose_bytes = 2 * GAME_MIRROR_MIN * sizeof identity;
    uint32_t offset = state->sprites.instance ? GAME_MIRROR_MIN * sizeof identity : 0;
    for (unsigned i = 0; i < 2; i++)
        if (!game_buffer(state, frame, &poses[i], GAME_STORAGE_BUFFER, pose_bytes)
            || !game_write(frame, poses[i], offset, &identity, sizeof identity))
            return false;

    const struct record record = {.pose = state->sprites.instance ? 0x80000000u : 0, .tint = tint};
    const uint32_t first = 0;
    uint32_t records, order;
    uint32_t record_bytes = GAME_MIRROR_MIN * sizeof record, order_bytes = GAME_MIRROR_MIN * sizeof first;
    if (!game_buffer(state, frame, &records, GAME_STORAGE_BUFFER, record_bytes)
        || !game_write(frame, records, 0, &record, sizeof record)
        || !game_buffer(state, frame, &order, GAME_STORAGE_BUFFER, order_bytes)
        || !game_write(frame, order, 0, &first, sizeof first))
        return false;
    for (unsigned now = 0; now < 2; ++now) {
        const struct game_binding core[] = {
            {0, GAME_BUFFER, state->globals, 0, sizeof(struct globals)},
            {1, GAME_BUFFER, poses[now ^ 1], 0, pose_bytes},
            {2, GAME_BUFFER, poses[now], 0, pose_bytes},
            {3, GAME_BUFFER, records, 0, record_bytes},
            {4, GAME_BUFFER, order, 0, order_bytes},
        };
        uint32_t handle = game_handle(state);
        if (!handle
            || !game_emit(frame, (struct game_command){
                                     .op = GAME_CREATE_BIND_GROUP,
                                     .handle = handle,
                                     .group = {state->core_layout, core, 5},
                                 }))
            return false;
        state->sprites.groups[now] = handle;
    }
    return true;
}

static bool draw_backdrop(const struct game_render_state *state, struct game_frame *frame, float phase) {
    // Identity camera with an orthographic height of two, reversed depth and a 1000-unit half range.
    float aspect = (float)frame->width / (float)frame->height;
    const struct globals globals = {
        .view_projection = {[0] = 1.0f / aspect, [5] = 1, [10] = 0.5f / 1000, [14] = 0.5f, [15] = 1},
        .viewport = {(float)frame->width, (float)frame->height},
        .phase = phase,
        .instance_base = GAME_MIRROR_MIN,
    };
    if (!game_write(frame, state->globals, 0, &globals, sizeof globals))
        return false;
    const struct game_command commands[] = {
        {.op = GAME_BEGIN_RENDER_PASS,
         .pass = {.view = state->view,
                  .depth = state->depth_view,
                  .clear = true,
                  .clear_depth = true,
                  .discard_depth = true,
                  .color = {0, 0, 0, 1},
                  .reads = &state->sprites.atlas,
                  .read_count = 1}},
        {.op = GAME_SET_BIND_GROUP, .group_index = 0, .handle = state->sprites.groups[0]},
        {.op = GAME_SET_BIND_GROUP, .group_index = 1, .handle = state->sprites.own},
        {.op = GAME_SET_PIPELINE, .handle = state->sprites.pipeline[0]},
        {.op = GAME_SET_VERTEX_BUFFER, .handle = state->sprites.quad, .set_buffer = {.size = 48}},
        {.op = GAME_DRAW, .draw = {.count = 6, .instances = 1}},
        {.op = GAME_END_RENDER_PASS},
    };
    for (size_t i = 0; i < sizeof commands / sizeof *commands; ++i)
        if (!game_emit(frame, commands[i]))
            return false;
    return true;
}

static const char *backdrop(struct game_renderer *renderer, struct game_frame *frame, struct game_view view,
                            bool instance, uint32_t tint) {
    struct game_render_state next;
    bool fresh;
    const char *error = game_render_begin(renderer, frame, view, &next, &fresh);
    if (error)
        return error;
    if (!fresh && next.sprites.instance != instance)
        return "Use a separate renderer for each game";
    next.sprites.instance = instance;
    if ((fresh && !prepare_backdrop(&next, frame, tint)) || !draw_backdrop(&next, frame, view.phase))
        return "Could not encode the game's sprite pass";
    return game_render_commit(renderer, &next);
}

#if EXACT_WORLD_CHRONOBOUNCE
// game/fixtures/chronobounce/src/lib.rs. The backdrop belongs to a global look instance.
const char *game_chronobounce_frame(struct game_renderer *renderer, struct game_frame *frame,
                                    struct game_view view) {
    return backdrop(renderer, frame, view, true, 0xff180b07);
}
#endif

#if EXACT_WORLD_VECTOR_SWARM
// game/fixtures/vector-swarm/src/sim.rs. The first entity owns the backdrop.
const char *game_vector_swarm_frame(struct game_renderer *renderer, struct game_frame *frame,
                                    struct game_view view) {
    return backdrop(renderer, frame, view, false, 0xff140906);
}
#endif
#endif
