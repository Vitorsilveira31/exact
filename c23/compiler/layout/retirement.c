// layout/api/src/retirement.rs
#include "layout.h"

static void layout_job_begin_release(struct layout_job *self);
static bool layout_job_release_batch(struct layout_job *self);

// retirement.rs:21-26
struct layout_releases layout_releases_default(void) {
    return (struct layout_releases){};
}

// retirement.rs:63-71
struct live_job_simple_tree_layout_releases layout_releases_into_job(struct layout_releases self,
                                                                     uint64_t session, uint64_t generation,
                                                                     struct simple_tree tree,
                                                                     struct solver_registry registry) {
    return live_job_simple_tree_layout_releases_new(self, session, generation, tree, registry);
}

// retirement.rs:73-91
bool layout_releases_step(struct layout_releases *self, struct job_budget *budget) {
    for (;;) {
        if (!self->active && !self->waiting.count)
            return true;
        if (!job_budget_charge(budget, 1))
            return false;
        if (!self->active) {
            struct layout_job *next = *POP_FRONT(&self->waiting);
            layout_job_begin_release(next);
            self->active = next;
        }
        if (layout_job_release_batch(self->active))
            self->active = nullptr;
    }
}

// retirement.rs:95-98
void layout_releases_drop(struct layout_releases *self) {
    // The last owner is the one synchronous shutdown boundary.
    for (;;) {
        struct job_budget budget = job_budget_new(UINT32_MAX);
        if (layout_releases_step(self, &budget))
            return;
    }
}

// retirement.rs:102-109
struct live_job_simple_tree_layout_releases live_job_simple_tree_layout_releases_new(
    struct layout_releases owner, uint64_t session, uint64_t generation, struct simple_tree tree,
    struct solver_registry registry) {
    return (struct live_job_simple_tree_layout_releases){
        .job = BOX(layout_job_new(session, generation, tree, registry)),
        .owner = owner,
    };
}

// retirement.rs:111-115
void live_job_simple_tree_layout_releases_handoff(struct live_job_simple_tree_layout_releases *self) {
    struct layout_job *job = TAKE(&self->job);
    if (job)
        PUSH(&self->owner.waiting, job);
}

// retirement.rs:117-119
struct layout_releases *live_job_simple_tree_layout_releases_releases(
    struct live_job_simple_tree_layout_releases *self) {
    return &self->owner;
}

// retirement.rs:123-126
struct layout_releases live_job_simple_tree_layout_releases_retire(
    struct live_job_simple_tree_layout_releases self) {
    live_job_simple_tree_layout_releases_handoff(&self);
    return REPLACE(&self.owner, layout_releases_default());
}

// retirement.rs:131-133
struct layout_job *live_job_simple_tree_layout_releases_deref(
    struct live_job_simple_tree_layout_releases *self) {
    if (!self->job)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    return self->job;
}

// retirement.rs:136-138
struct layout_job *live_job_simple_tree_layout_releases_deref_mut(
    struct live_job_simple_tree_layout_releases *self) {
    if (!self->job)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    return self->job;
}

// retirement.rs:141-143
void live_job_simple_tree_layout_releases_drop(struct live_job_simple_tree_layout_releases *self) {
    live_job_simple_tree_layout_releases_handoff(self);
}

// retirement.rs:147-166
static void layout_job_begin_release(struct layout_job *self) {
    layout_job_cancel(self);
    struct job_state *state = &self->state;
    struct job_work *work = TAKE(&state->spare_work);
    if (work)
        job_state_retire(state, work);
    bookmarks_clear(&state->bookmarks, &state->arena);
    struct fragment_id_option root = TAKE(&state->accepted);
    if (root.some)
        fragment_arena_release(&state->arena, root.value);
    struct shape_store *shaping = TAKE(&state->shaping);
    if (shaping)
        shaping->close(shaping->self, &state->arena);
    inline_cache_slot_close(&state->inline_cache, &state->arena);
    // What a revalidation abandoned with its job kept.
    layout_pages_pages_u64_retire(REPLACE(&state->txn.isolated, layout_pages_pages_u64_default()),
                                  &state->arena);
    txn_state_reclaim_marks(&state->txn, &state->arena);
    // A removal abandoned with its job: its box's record is released with the turn's.
    txn_state_abandon_removal(&state->txn);
}

// retirement.rs:168-199
static bool layout_job_release_batch(struct layout_job *self) {
    enum { RECORDS = 32 };
    struct job_state *state = &self->state;
    if (job_state_drain_releases(state, RECORDS) != 0)
        return false;
    const struct fragment_arena *arena = &state->arena;
    for (uint32_t i = 0; i < RECORDS; i++) {
        struct txn_undo_option undo = incremental_chunked_txn_undo_pop(&state->txn.undo);
        if (undo.some) {
            txn_undo_release(undo.value, arena);
            continue;
        }
        struct retiring *walk = POP(&state->txn.retiring);
        if (walk) {
            retiring_release(*walk, arena);
            continue;
        }
        struct space_id_solver_fragment_id_triple_option accepted =
            layout_pages_pages_space_id_solver_fragment_id_triple_pop(&state->accepted_roots);
        if (accepted.some) {
            fragment_arena_release_space(arena, accepted.value.first);
            fragment_arena_release(arena, accepted.value.third);
            continue;
        }
        struct fragment_id_node_key_list_pair_option patched =
            layout_pages_pages_fragment_id_node_key_list_pair_pop(&state->patched_live);
        if (patched.some) {
            fragment_arena_release(arena, patched.value.first);
            continue;
        }
        if (deferred_deferred_retire_waiting(&state->deferred, arena)
            || layout_pages_pages_u32_pop(&state->patched_above).some
            || incremental_chunked_node_key_pop(&state->txn.dirty).some
            || layout_pages_pages_node_cache_pop(&state->caches).some
            || fragment_arena_retire_column_record(arena) || fragment_arena_retire_natural_flag(arena)
            || simple_tree_layout_tree_retire_slot(&self->tree))
            continue;
        if (!POP_FRONT(&self->writes)) {
            struct release_queue queue = fragment_arena_release_queue(arena);
            return release_queue_is_empty(&queue);
        }
    }
    return false;
}
