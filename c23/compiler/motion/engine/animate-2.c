// motion/src/engine/animate.rs
#include "../host-style.h"

// animate.rs:70-76
bool engine_set_animations(struct engine *self, uint64_t node, const struct animations *animations,
                           struct engine_error *error) {
    return self->links->set_animations(self, node, animations, error);
}

// animate.rs:282-284
// The animations playing on a node, in row order.
struct animation_play_list engine_animation_plays(const struct engine *self, uint64_t node) {
    const struct animation_play_list *plays = u64_animation_play_list_map_get(self->animations, node);
    return plays ? *plays : (struct animation_play_list){};
}

// animate.rs:369-371
bool engine_play_exit(struct engine *self, uint64_t node, const struct animations *exit, double *out,
                      struct engine_error *error) {
    return self->links->play_exit(self, node, exit, out, error);
}
