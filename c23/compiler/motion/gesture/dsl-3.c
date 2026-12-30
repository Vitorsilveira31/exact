// motion/src/gesture/dsl.rs
#include "../motion.h"

// dsl.rs:71-75
bool gesture_dsl_has_photo_transform(const struct gesture_dsl *self) {
    EACH (c, self->clauses) {
        if (c->kind == GESTURE_CLAUSE_PROGRAM && c->program.kind == GESTURE_PROGRAM_TRANSFORM_PAIR)
            return true;
    }
    return false;
}

// dsl.rs:78-88
bool gesture_dsl_press_only(const struct gesture_dsl *self) {
    EACH (c, self->clauses) {
        bool press = c->kind == GESTURE_CLAUSE_RECOGNIZER
                     && (c->recognizer.spec.kind == GESTURE_SPEC_TAP
                         || c->recognizer.spec.kind == GESTURE_SPEC_LONG_PRESS);
        if (!press)
            return false;
    }
    return true;
}
