#ifndef EXACT_GAME_RENDER_INTERNAL_H
#define EXACT_GAME_RENDER_INTERNAL_H
#include "render.h"

enum {
    GAME_RENDER_BASE = 1u << 20,
#if EXACT_WORLD_PLANT_LIFE
    GAME_RENDER_LIMIT = 0x07000000u, // First texture in the model pools.
#else
    GAME_RENDER_LIMIT = 0x20000000u,
#endif
    GAME_MIRROR_MIN = 64,
};

struct game_render_state {
    uint32_t generation, next;
    enum game_format format;
    uint32_t width, height;
    uint32_t picture, view, depth, depth_view;
    uint32_t globals, core_layout;
#if EXACT_WORLD_PLANT_LIFE
    struct game_solid_state *solids;
#endif
    struct {
        uint32_t quad, atlas, pipeline[2], groups[2], own;
        bool instance;
    } sprites;
};
#if EXACT_WORLD_PLANT_LIFE
void game_solids_drop(struct game_solid_state *solids);
#endif

static inline bool game_emit(struct game_frame *frame, struct game_command command) {
    return game_frame_push(frame, command);
}
uint32_t game_handle(struct game_render_state *state);
bool game_buffer(struct game_render_state *state, struct game_frame *frame, uint32_t *out, uint32_t usage,
                 uint32_t size);
bool game_write(struct game_frame *frame, uint32_t buffer, uint64_t offset, const void *data, uint32_t size);
bool game_texture(struct game_render_state *state, struct game_frame *frame, uint32_t width, uint32_t height,
                  enum game_format format, uint32_t usage, uint32_t *texture, uint32_t *view);
const char *game_render_begin(const struct game_renderer *renderer, struct game_frame *frame,
                              struct game_view view, struct game_render_state *next, bool *fresh);
const char *game_render_commit(struct game_renderer *renderer, const struct game_render_state *next);
#endif
