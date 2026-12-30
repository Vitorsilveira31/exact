// motion/src/gesture/runtime.rs
#include "../motion.h"

// runtime.rs:176-179
bool gesture_runtime_register_dsl(struct gesture_runtime *self, uint64_t node, struct slice dsl,
                                  struct program_id_list *out, struct gesture_error *error) {
    struct program_id_list_gesture_dsl_pair pair = {};
    TRY(gesture_runtime_register_dsl_with_clauses(self, node, dsl, &pair, error));
    *out = pair.first;
    return true;
}
