// engine/core/src/scene_delta/positions.rs
#include "../core.h"

#if EXACT_POSITIONS
static void positions_add_bindings_run(void *context, struct table_counters *counts) {
    counts->bindings_run += *(const uint64_t *)context;
}
#endif

#if EXACT_POSITIONS
// Only a contiguous run of initial slots can use this representation.
// positions.rs:13-24
void core_turn_stage_positions(struct core_turn *self, const struct positions *base,
                               struct f32_x2_list values) {
    uint64_t runs = values.count;
    table_work_table_work_count(core_turn_table_work(self), positions_add_bindings_run, &runs);
    const struct positions *old =
        self->session->scene.reader.positions.some ? &self->session->scene.reader.positions.value : base;
    if (old->first != base->first || !f32_x2_list_equal(*old->values, values)) {
        struct positions next = {base->first, BOX(values)};
        self->session->scratch.positions =
            (struct positions_positions_pair_option){true, {positions_clone(old), next}};
    }
}
#endif

#if EXACT_POSITIONS
// positions.rs:26-29
void core_turn_retire_positions(struct core_turn *self) {
    struct positions_option old = positions_option_clone(self->session->scene.reader.positions);
    if (!old.some) {
        self->session->scratch.positions = (struct positions_positions_pair_option){};
        return;
    }
    self->session->scratch.positions =
        (struct positions_positions_pair_option){true, {old.value, positions_default()}};
}
#endif

#if EXACT_POSITIONS
// positions.rs:33-47
bool core_session_prepare_positions(struct core_session *self, struct reader_projection *reader,
                                    struct scene_delta_pending *pending) {
    struct positions_positions_pair_option taken = TAKE(&self->scratch.positions);
    if (!taken.some)
        return false;
    struct positions old = taken.value.first;
    struct positions next = taken.value.second;
    if (!pending->positions.some)
        pending->positions = (struct positions_option){true, old};
    struct positions *base = &pending->positions.value;
    if (base->first == next.first && f32_x2_list_equal(*base->values, *next.values))
        pending->positions = (struct positions_option){};
    reader->positions =
        next.values->count > 0 ? (struct positions_option){true, next} : (struct positions_option){};
    return true;
}
#endif

#if EXACT_POSITIONS
// positions.rs:49-58
struct f32_x2_option core_session_position(const struct core_session *self, struct slot_id id) {
    if (!self->scene.reader.positions.some)
        return (struct f32_x2_option){};
    const struct positions *column = &self->scene.reader.positions.value;
    if (id.generation != 0)
        return (struct f32_x2_option){};
    if (id.slot < column->first)
        return (struct f32_x2_option){};
    size_t index = id.slot - column->first;
    if (index >= column->values->count)
        return (struct f32_x2_option){};
    return (struct f32_x2_option){true, column->values->at[index]};
}
#endif

#if EXACT_POSITIONS
// A walk found the head equal to the published scene. Without this, a column retired
// at its published offsets would ask for another walk at every take.
// positions.rs:62-66
void core_session_settle_positions(struct core_session *self) {
    if (!scene_delta_pending_has_rows(&self->scene.pending))
        self->scene.pending.positions = (struct positions_option){};
}
#endif

#if EXACT_POSITIONS
// A missing second column requires an ordinary walk of the head.
// positions.rs:69-75
struct positions_ref_positions_ref_pair_option core_session_pending_positions(
    const struct core_session *self) {
    const struct scene_delta_pending *pending = &self->scene.pending;
    if (!pending->positions.some)
        return (struct positions_ref_positions_ref_pair_option){};
    const struct positions *old = &pending->positions.value;
    const struct positions *next =
        self->scene.reader.positions.some ? &self->scene.reader.positions.value : nullptr;
    const struct positions *direct = nullptr;
    if (next && !scene_delta_pending_has_rows(pending) && old->first == next->first)
        direct = next;
    return (struct positions_ref_positions_ref_pair_option){true, {old, direct}};
}
#endif
