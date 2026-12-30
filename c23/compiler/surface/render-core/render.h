// game/render-core/src/{renderer,frame}.rs
#ifndef EXACT_GAME_RENDER_CORE_H
#define EXACT_GAME_RENDER_CORE_H
#include "../device.h"

struct game_renderer {
    struct game_render_state *state;
};

struct game_view {
    uint32_t width, height;
    enum game_format format;
    uint32_t generation;
    uint64_t submission;
    float phase;
    bool indirect;
};

void game_renderer_drop(struct game_renderer *renderer);
// Start with a zeroed frame. Append overlays and game_present before submission.
const char *game_chronobounce_frame(struct game_renderer *renderer, struct game_frame *frame,
                                    struct game_view view);
const char *game_vector_swarm_frame(struct game_renderer *renderer, struct game_frame *frame,
                                    struct game_view view);
#endif
