// game/render-core/src/gpu.rs and game/session/src/lib.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_PLANT_LIFE || EXACT_WORLD_VECTOR_SWARM
#include "render-internal.h"
#include <stdlib.h>

uint32_t game_handle(struct game_render_state *state) {
    // The renderer never reuses a retired handle in this device generation.
    return state->next < GAME_RENDER_LIMIT ? state->next++ : 0;
}

bool game_buffer(struct game_render_state *state, struct game_frame *frame, uint32_t *out, uint32_t usage,
                 uint32_t size) {
    *out = game_handle(state);
    return *out
           && game_emit(frame, (struct game_command){
                                   .op = GAME_CREATE_BUFFER,
                                   .handle = *out,
                                   .buffer = {size, usage | GAME_COPY_DST},
                               });
}

bool game_write(struct game_frame *frame, uint32_t buffer, uint64_t offset, const void *data, uint32_t size) {
    return game_emit(frame, (struct game_command){
                                .op = GAME_WRITE_BUFFER,
                                .handle = buffer,
                                .write_buffer = {offset, data, size},
                            });
}

bool game_texture(struct game_render_state *state, struct game_frame *frame, uint32_t width, uint32_t height,
                  enum game_format format, uint32_t usage, uint32_t *texture, uint32_t *view) {
    *texture = game_handle(state);
    *view = game_handle(state);
    return *texture && *view
           && game_emit(
               frame,
               (struct game_command){
                   .op = GAME_CREATE_TEXTURE,
                   .handle = *texture,
                   .texture =
                       {.width = width, .height = height, .format = format, .usage = usage, .samples = 1},
               })
           && game_emit(frame, (struct game_command){
                                   .op = GAME_CREATE_TEXTURE_VIEW,
                                   .handle = *view,
                                   .texture_view = *texture,
                               });
}

static bool release(struct game_frame *frame, uint32_t texture, uint32_t view) {
    return game_emit(frame,
                     (struct game_command){
                         .op = GAME_DESTROY,
                         .handle = view,
                         .destroy = GAME_TEXTURE_VIEW,
                     })
           && game_emit(frame, (struct game_command){
                                   .op = GAME_DESTROY,
                                   .handle = texture,
                                   .destroy = GAME_TEXTURE,
                               });
}

static bool targets(struct game_render_state *state, struct game_frame *frame) {
    if (state->width == frame->width && state->height == frame->height)
        return true;
    if (state->picture
        && (!release(frame, state->picture, state->view) || !release(frame, state->depth, state->depth_view)))
        return false;
    state->width = frame->width;
    state->height = frame->height;
    uint32_t depth_usage = GAME_RENDER_ATTACHMENT;
#if EXACT_WORLD_PLANT_LIFE
    depth_usage |= GAME_TEXTURE_BINDING;
#endif
    return game_texture(state, frame, state->width, state->height, state->format,
                        GAME_RENDER_ATTACHMENT | GAME_COPY_SRC | GAME_TEXTURE_BINDING, &state->picture,
                        &state->view)
           && game_texture(state, frame, state->width, state->height, GAME_DEPTH32_FLOAT, depth_usage,
                           &state->depth, &state->depth_view);
}

static bool core_layout(struct game_render_state *state, struct game_frame *frame) {
    const struct game_binding_layout bindings[] = {
        {0, GAME_VERTEX_FRAGMENT, GAME_UNIFORM}, {1, GAME_VERTEX, GAME_STORAGE_READ},
        {2, GAME_VERTEX, GAME_STORAGE_READ},     {3, GAME_VERTEX, GAME_STORAGE_READ},
        {4, GAME_VERTEX, GAME_STORAGE_READ},
    };
    state->core_layout = game_handle(state);
    return state->core_layout
           && game_emit(frame, (struct game_command){
                                   .op = GAME_CREATE_BIND_GROUP_LAYOUT,
                                   .handle = state->core_layout,
                                   .group_layout = {bindings, 5},
                               });
}

const char *game_render_begin(const struct game_renderer *renderer, struct game_frame *frame,
                              struct game_view view, struct game_render_state *next, bool *fresh) {
    if (!view.width || !view.height || !(view.phase >= 0 && view.phase <= 1))
        return "The game view needs positive dimensions and a phase between 0 and 1";
    if (view.format != GAME_RGBA8_UNORM && view.format != GAME_BGRA8_UNORM)
        return "Unsupported game target format";
    if (frame->count)
        return "Submit and release the preceding game frame first";
    const struct game_render_state *held = renderer->state;
    if (held && view.generation < held->generation)
        return "Stale game device generation";
    *fresh = !held || held->generation != view.generation;
    if (*fresh)
        *next = (struct game_render_state){
            .generation = view.generation, .format = view.format, .next = GAME_RENDER_BASE};
    else if (held->format != view.format)
        return "Use a new device generation to change the game target format";
    else
        *next = *held;
    frame->generation = view.generation;
    frame->submission = view.submission;
    frame->format = view.format;
    frame->width = view.width;
    frame->height = view.height;
    if (!targets(next, frame) || (*fresh && !core_layout(next, frame)))
        return "Could not allocate the game render targets or layout";
    frame->picture = next->picture;
    frame->view = next->view;
    return nullptr;
}

const char *game_render_commit(struct game_renderer *renderer, const struct game_render_state *next) {
    if (!renderer->state) {
        renderer->state = malloc(sizeof *next);
        if (!renderer->state)
            return "Could not allocate the game renderer";
    }
    *renderer->state = *next;
    return nullptr;
}

void game_renderer_drop(struct game_renderer *renderer) {
#if EXACT_WORLD_PLANT_LIFE
    if (renderer->state)
        game_solids_drop(renderer->state->solids);
#endif
    free(renderer->state);
    *renderer = (struct game_renderer){};
}
#endif
