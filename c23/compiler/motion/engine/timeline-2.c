// motion/src/engine/timeline.rs
#include "../motion.h"

// timeline.rs:80-82
void engine_set_drag_timeline(struct engine *self, uint64_t node, struct bool_option x) {
    self->links->set_drag_timeline(self, node, x);
}

// timeline.rs:129-135
void engine_set_animation_timeline(struct engine *self, uint64_t node,
                                   struct named_timeline_f64_x2_pair_option binding) {
    self->links->set_animation_timeline(self, node, binding);
}
