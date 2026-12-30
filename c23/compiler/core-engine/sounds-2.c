// engine/core-engine/src/sounds.rs
#include "core-engine.h"

// sounds.rs:97-103
struct core_engine_sounds_op_list voices_end(struct voices *self, double now) {
    struct core_engine_sounds_op_list ops = {};
    EACH (voice, self->voices) {
        if (voice->start > now || voice_active(voice, now)) {
            struct core_engine_sounds_op op = {.kind = CORE_ENGINE_SOUNDS_OP_END, .end = {voice->id, now}};
            PUSH(&ops, op);
        }
    }
    self->voices.count = 0;
    return ops;
}
