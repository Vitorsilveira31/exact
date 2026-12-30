// engine/core-engine/src/publisher.rs
#ifndef COMPILER_CORE_ENGINE_PUBLISHER_H
#define COMPILER_CORE_ENGINE_PUBLISHER_H
#include "core-engine.h"

#if !EXACT_NATIVE
bool publisher_new(uint64_t session, uint32_t generation, struct publisher *out, struct slice *error);
void publisher_fold_behind(struct publisher *self);
bool publisher_based(const struct publisher *self);
const struct snapshot_snapshot *publisher_snapshot(struct publisher *self);
bool publisher_make(struct publisher *self, const struct scene_tables *held,
                    const struct scene_tables *tables, struct scene_revision_option *out,
                    struct slice *error);
bool publisher_change(struct publisher *self, struct u32_list roots, struct publisher_change change,
                      struct scene_revision_option *out, struct slice *error);
bool publisher_empty_delta(struct publisher *self, struct u32_list roots, struct scene_revision *out,
                           struct slice *error);
bool publisher_acknowledge(struct publisher *self, struct acknowledgement ack, struct slice *error);
void publisher_refused(struct publisher *self);
static inline uint64_t publisher_session(const struct publisher *self) {
    return self->session;
}
static inline void publisher_set_generation(struct publisher *self, uint32_t generation) {
    if (generation)
        self->generation = generation;
}
#if EXACT_ENGINE_DEVELOPMENT
static inline void publisher_mark_input_stamp(struct publisher *self) {
    self->input_stamp = true;
}
static inline void publisher_forget_input_stamp(struct publisher *self) {
    self->acknowledged = 0;
    self->input_stamp = false;
}
static inline struct bool_bool_bool_triple publisher_canonical_stamp(const struct publisher *self) {
    return (struct bool_bool_bool_triple){self->acknowledged && self->acknowledged == self->revision,
                                          self->flight.some, self->input_stamp};
}
#endif
#endif
#endif
