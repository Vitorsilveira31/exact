// engine/core-engine/src/motion_results.rs
#include "core-engine.h"

#if EXACT_MOTION_RESULTS
// motion_results.rs:22-28
void rewrites_side(const struct side *side, struct rewrites *self) {
    if (!side->by_node)
        return;
    struct side_rows *rows = side_rows(side, self->revision);
    for (uint32_t i = 0; i < rows->count; i++) {
        if (side_key(side, side_row(side, *rows, i)) == self->node) {
            self->found = true;
            break;
        }
    }
    EACH (removal, self->revision->removals) {
        if (removal->table == side->table && removal->key == self->node) {
            self->found = true;
            break;
        }
    }
}

// motion_results.rs:31-39
bool motion_results_changes(const struct scene_revision *revision, uint32_t node) {
    struct rewrites rows = {revision, node, false};
    EACH (row, revision->nodes) {
        if (row->node == node) {
            rows.found = true;
            break;
        }
    }
    EACH_SIDE(side)
    rewrites_side(side, &rows);
    return rows.found;
}

// motion_results.rs:45-54
void core_engine_core_engine_await_motions(struct core_engine_core_engine *self,
                                           struct u32_u32_pair_list tickets) {
    const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
    EACH (pair, tickets) {
        const struct scene_item *item = snapshot_snapshot_item(scene, pair->second);
        PUSH(&self->window.motions, {pair->first, pair->second, item ? item->node.generation : 0, 0});
    }
}

// motion_results.rs:57-69
void core_engine_core_engine_note_motions(struct core_engine_core_engine *self,
                                          const struct scene_revision *revision) {
    const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
    EACH (motion, self->window.motions) {
        if (motion->node == 0)
            continue;
        const struct scene_item *item = snapshot_snapshot_item(scene, motion->node);
        bool gone = !item || item->node.generation != motion->generation;
        if (gone || motion_results_changes(revision, motion->node))
            motion->changed = revision->header.revision;
        if (gone)
            motion->node = 0;
    }
}

// motion_results.rs:72-82
void core_engine_core_engine_drop_motions(struct core_engine_core_engine *self,
                                          struct acknowledgement shown) {
    const struct acknowledgement_host_command_list_pair_option *flight =
        &self->window.in_flight_host_commands;
    if (!flight->some || !acknowledgement_equal(flight->value.first, shown))
        return;
    EACH (command, flight->value.second) {
        if (command->kind != HOST_COMMAND_AWAIT_MOTION)
            continue;
        uint32_t ticket = command->await_motion.first;
        RETAIN(motion, &self->window.motions, motion->ticket != ticket);
        if (self->session.some)
            state_session_forget_motion(&self->session.value, ticket);
    }
}

// motion_results.rs:84-109
struct verdict_option core_engine_core_engine_finish_motion(struct core_engine_core_engine *self,
                                                            uint64_t seen, uint64_t ticket,
                                                            struct slice outcome,
                                                            struct api_write_list *writes) {
    if (!slice_in(outcome, "finished", "cancelled"))
        return (struct verdict_option){};
    struct motion_results_motion_list *motions = &self->window.motions;
    uint32_t at = 0;
    while (at < motions->count && motions->at[at].ticket != ticket)
        at++;
    if (at == motions->count)
        return (struct verdict_option){true, VERDICT_DROPPED};
    struct motion_results_motion motion = motions->at[at];
    REMOVE(motions, at, 1);
    if (slice_is(outcome, "finished") && motion.changed <= seen)
        return (struct verdict_option){true,
                                       core_engine_core_engine_run_result(self, ticket, outcome, writes)};
    if (self->session.some)
        state_session_forget_motion(&self->session.value, motion.ticket);
    return (struct verdict_option){true, VERDICT_DROPPED};
}
#endif
