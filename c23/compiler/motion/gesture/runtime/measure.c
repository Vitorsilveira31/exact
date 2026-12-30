// motion/src/gesture/runtime/measure.rs
#include "../../motion.h"

// measure.rs:8-21
void gesture_runtime_measure(struct gesture_runtime *self, uint64_t node, double width) {
    EACH (entry, self->programs) {
        struct registered_program *registered = &entry->value;
        if (registered->kind != REGISTERED_PROGRAM_SINGLE)
            continue;
        struct single_program *program = &registered->single.program;
        if (program->node == node
            && !gesture_arena_holds_contact(&self->arena, registered->single.gesture_id))
            single_program_measure(program, width);
    }
}

// measure.rs:26-56
void single_program_measure(struct single_program *self, double width) {
    if (!self->knee_percent.some || self->release.kind != RELEASE_RULE_COMMIT_THRESHOLD
        || self->bounds.kind != TRANSFER_BOUNDS_RUBBER_BAND)
        return;
    double percent = self->knee_percent.value;
    enum commit_direction direction = self->release.commit_threshold.direction;
    struct f64_option committed_target = self->release.commit_threshold.committed_target;
    double resistance = self->bounds.rubber_band.resistance;
    if (!(isfinite(width) && width > 0.0))
        return;
    struct gesture_program swipe =
        gesture_program_swipe(self->node, direction, percent * width / 100.0, resistance, committed_target);
    if (swipe.kind != GESTURE_PROGRAM_SINGLE)
        return;
    self->bounds = swipe.single.bounds;
    self->release = swipe.single.release;
    for (uint32_t i = 0; i < self->haptics.count && i < swipe.single.haptics.count; i++)
        self->haptics.at[i].value = swipe.single.haptics.at[i].value;
}
