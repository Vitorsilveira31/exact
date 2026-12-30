// layout/api/src/job/cold.rs
#include "../layout.h"

// cold.rs:204-205
static const uint32_t UNBOUNDED = UINT32_MAX / 2;

static bool cold_context_declined_before(struct cold_context *self, struct node_key node, bool height_given);
static bool cold_can_memo_decline(const struct question_kind *kind);
static bool cold_check_builtin(const struct solver_registry *registry, struct job_state *state,
                               enum solver solver);
static bool cold_kind_gives_height(void *context);
static struct declined cold_declined_make(void *context);
static struct frame_answer_option cold_general_answer(void *context, struct job_state *state,
                                                      struct job_work *work, struct job_question q,
                                                      struct job_budget *budget);

// cold.rs:890-893
bool cold_context_is_declined(struct cold_context *self, struct node_key node,
                              bool (*height_given)(void *context), void *context) {
    return (!node_marks_is_empty(&self->work->cold_declined)
            && node_marks_contains(&self->work->cold_declined, node))
           || (self->any_known && cold_context_declined_before(self, node, height_given(context)));
}

// cold.rs:895-898
static bool cold_context_declined_before(struct cold_context *self, struct node_key node, bool height_given) {
    struct declined_option declined =
        layout_pages_pages_declined_get(&self->state->declined, node_key_slot(node));
    return declined.some && u64_option_equal(declined.value.misfit, self->known)
           && (height_given || !declined.value.at_given_height);
}

// cold.rs:902-914
void cold_context_note_known(struct cold_context *self, struct node_key node,
                             const struct constraint_space *space) {
    if (!self->known.some)
        return;
    struct declined *declined = layout_pages_pages_declined_get_or_insert_with(
        &self->state->declined, node_key_slot(node), cold_declined_make, nullptr);
    bool noted = u64_option_equal(declined->misfit, self->known);
    declined->at_given_height = space->fixed.at[1].some && (!noted || declined->at_given_height);
    declined->misfit = self->known;
    self->state->declined_under = self->known;
}

// cold.rs:918-920
void cold_context_mark_declined(struct cold_context *self, struct node_key node) {
    node_marks_insert(&self->work->cold_declined, node);
}

// cold.rs:925-927
void cold_context_mark_transient_decline(struct cold_context *self) {
    self->transient_decline = true;
}

// cold.rs:930-932
bool cold_context_take_transient_decline(struct cold_context *self) {
    return REPLACE(&self->transient_decline, false);
}

// cold.rs:938-940
bool cold_context_has_builtin(struct cold_context *self, enum solver solver) {
    return cold_check_builtin(self->registry, self->state, solver);
}

// cold.rs:945-947
bool cold_context_has_builtin_leaf(struct cold_context *self) {
    return solver_registry_is_default(self->registry) && solver_registry_has_leaf_factory(self->registry);
}

// cold.rs:954-988
struct frame_answer_layout_refusal_result_option cold_context_try_answer(
    struct cold_context *self, enum solver solver, const struct question_kind *kind,
    const struct step_context *ctx, struct fragment_id_option prev, uint8_t used, struct job_budget *budget) {
    uint8_t levels = self->work->cold_depth;
    if (levels <= used + 1 || ctx->provisional.some || !cold_context_has_builtin(self, solver)
        || cold_context_is_declined(self, ctx->node, cold_kind_gives_height, (void *)kind))
        return (struct frame_answer_layout_refusal_result_option){};
    struct size_option slot = job_work_pool_slot(solver);
    if (!slot.some)
        return (struct frame_answer_layout_refusal_result_option){};
    struct solver_frame *frame = self->state->cold_dispatch.at[slot.value];
    if (!frame)
        return (struct frame_answer_layout_refusal_result_option){};
    mark_shared(frame);
    struct fragment_id_option saved_prev = REPLACE(&self->prev, prev);
    bool saved_transient = REPLACE(&self->transient_decline, false);
    struct size_size_size_size_tuple obs_mark = cold_context_obs_mark(self);
    self->work->cold_depth = levels - used - 1;
    struct frame_answer_layout_refusal_result_option res =
        frame->try_answer_cold_inline(frame->self, kind, ctx, self, budget);
    self->work->cold_depth = levels;
    bool transient = REPLACE(&self->transient_decline, saved_transient);
    self->prev = saved_prev;
    if (!(res.some && res.value.ok))
        cold_context_truncate_obs(self, obs_mark);
    if (!res.some && !transient && cold_can_memo_decline(kind))
        node_marks_insert(&self->work->cold_declined, ctx->node);
    return res;
}

// cold.rs:993-995
bool cold_gives_height(const struct question_kind *kind) {
    return (kind->kind == QUESTION_KIND_LAYOUT && kind->layout.fixed.at[1].some)
           || (kind->kind == QUESTION_KIND_MEASURE && kind->measure.fixed.at[1].some);
}

// cold.rs:998-1005
static bool cold_can_memo_decline(const struct question_kind *kind) {
    if (kind->kind != QUESTION_KIND_LAYOUT && kind->kind != QUESTION_KIND_MEASURE)
        return false;
    const struct constraint_space *sp = kind->kind == QUESTION_KIND_LAYOUT ? &kind->layout : &kind->measure;
    return sp->available.at[0].kind != AVAILABLE_MIN_CONTENT
           && sp->available.at[1].kind != AVAILABLE_MIN_CONTENT;
}

// cold.rs:1008-1019
static bool cold_check_builtin(const struct solver_registry *registry, struct job_state *state,
                               enum solver solver) {
    if (!solver_registry_is_default(registry))
        return false;
    struct size_option slot = job_work_pool_slot(solver);
    if (!slot.some)
        return false;
    if (state->builtin_solvers.at[slot.value] != 0)
        return state->builtin_solvers.at[slot.value] == 2;
    return registry_probe_builtin(registry, state, solver, slot.value);
}

// cold.rs:1023-1025
bool asking_simple_tree_has_builtin_solver(struct asking_simple_tree *self, enum solver solver) {
    return cold_check_builtin(self->registry, self->state, solver);
}

// Answers `q` with the general solver, as the closure in `try_ask_inline` does.
static struct frame_answer_option cold_general_answer(void *context, struct job_state *state,
                                                      struct job_work *work, struct job_question q,
                                                      struct job_budget *budget) {
    const struct asking_simple_tree *outer = context;
    struct asking_simple_tree asking = {outer->tree, outer->registry, state};
    if (work->record_observations)
        return asking_simple_tree_answer_recorded(&asking, work, q, budget);
    return asking_simple_tree_answer_whole(&asking, work, q, budget);
}

static bool cold_kind_gives_height(void *context) {
    return cold_gives_height(context);
}

static struct declined cold_declined_make(void *context) {
    (void)context;
    return (struct declined){};
}

// cold.rs:1028-1222
struct frame_answer_layout_refusal_result_option asking_simple_tree_try_ask_inline(
    struct asking_simple_tree *self, struct job_work *work, const struct job_question *q,
    struct cache_input input, struct job_budget *budget) {
    struct job_state *state = self->state;
    struct layout_tree tree = simple_tree_as_layout_tree(self->tree);
    struct size_option slot_option = job_work_pool_slot(q->solver);
    if (!slot_option.some)
        return (struct frame_answer_layout_refusal_result_option){};
    size_t slot = slot_option.value;
    if (state->builtin_solvers.at[slot] == 0)
        registry_probe_builtin(self->registry, state, q->solver, slot);
    struct solver_frame *frame = state->cold_dispatch.at[slot];
    if (!frame)
        return (struct frame_answer_layout_refusal_result_option){};
    mark_shared(frame);
    struct space_id_epoch_pair_option key = {};
    if (input.kind == CACHE_INPUT_BOX)
        key = (struct space_id_epoch_pair_option){true, {input.box.second, input.box.third}};
    // An edit reached the box itself. Edits below a gap come back to it until the general solver
    // has recorded what the fast path did not.
    bool record_tx_cold = false;
    if (work->record_observations && budget->remaining > 1 && input.kind == CACHE_INPUT_BOX
        && input.box.first == CACHE_KIND_LAYOUT) {
        bool edited = !state->deferred.resizes && !deferred_edits_alternate(&state->deferred.edits)
                      && work->stack.count == 0 && tree.parent(tree.self, q->node).some;
        record_tx_cold = !(edited
                           || layout_pages_pages_fragment_id_node_key_list_pair_contains_key(
                               &state->patched_live, node_key_slot(q->node)))
                         || !asking_simple_tree_leaves_gaps(self, q->node);
    }
    bool own_widths = work->record_observations && budget->remaining > 1
                      && q->kind.kind == QUESTION_KIND_INTRINSIC
                      && (work->keeps_widths || asking_simple_tree_answers_unrecorded(self, work, q->node))
                      && !width_memos_refused(&work->intrinsic_memos, q->node);
    bool any_patched = job_state_any_patched(state);
    bool unbounded = budget->remaining >= UNBOUNDED;
    bool whole = unbounded && !any_patched && !work->record_observations;
    // A cold solver can record that it read more of a child than it asked, where a frame records
    // all it asked. After an edit the frames around a declined box are worth that.
    // A frame has measured a grid, and a box that it gives a height, before it asks for the
    // layout. The boxes in it then have their final heights, where a cold solver would begin
    // again with their content heights. Without this, a page whose column holds thirteen cards,
    // each a grid, costs a seventh more to resize. No unit test shows it.
    bool given = q->kind.kind == QUESTION_KIND_LAYOUT && q->kind.layout.fixed.at[1].some;
    bool measured = (q->solver == SOLVER_GRID || given) && work->stack.count != 0;
    bool resizes = record_tx_cold && state->deferred.resizes;
    bool hands_over = whole || (unbounded && !any_patched && resizes && !measured);
    bool settles = state->deferred.settling.some && node_key_equal(state->deferred.settling.value, q->node);
    struct fragment_id_option prev_for_node = {};
    if (record_tx_cold) {
        const struct observed_node *observed =
            layout_pages_pages_node_cache_observation(&state->caches, q->node);
        if (observed && !settles)
            prev_for_node = observed_node_accepted(observed);
    } else if (whole) {
        // Asked again in a run that records nothing, a box reuses what its last answer can.
        const struct node_cache *cache =
            layout_pages_pages_node_cache_get(&state->caches, node_key_slot(q->node));
        if (cache)
            prev_for_node = node_cache_latest_answer(cache, tree.epoch(tree.self, q->node));
    }
    bool allow_cold =
        state->builtin_solvers.at[slot] == 2 && work->cold_depth > 0
        && (!work->record_observations || record_tx_cold || own_widths)
        && (q->kind.kind == QUESTION_KIND_INTRINSIC || !node_marks_contains(&work->cold_declined, q->node))
        && !(record_tx_cold && job_state_leaves_out(state, &tree, q, prev_for_node));
    struct fragment_arena arena = fragment_arena_clone(&state->arena);
    struct step_context ctx = {
        .tree = &tree,
        .arena = &arena,
        .node = q->node,
        .key = key,
    };
    // A turn that lays out in slices also applies its records as it goes.
    if (budget->remaining < UNBOUNDED)
        state->deferred.collecting = (struct node_key_option){};
    if (record_tx_cold && allow_cold) {
        job_state_assert_new_runs(state, q->node);
        cold_obs_sink_reset(&work->cold_obs, state->pass_serial);
    } else {
        cold_obs_sink_clear(&work->cold_obs);
    }
    struct layout_pages_pages_leaf_memo leaf_memos =
        REPLACE(&state->leaf_memos, layout_pages_pages_leaf_memo_default());
    struct width_memos intrinsic_memos = REPLACE(&work->intrinsic_memos, width_memos_default());
    struct bool_option may_change;
    if (resizes) {
        may_change = !state->any_general ? (struct bool_option){true, false} : (struct bool_option){};
    } else {
        may_change = (struct bool_option){true, state->any_handed_over};
    }
    struct u64_option known = {};
    if (hands_over && !whole)
        known = tree.natural_gen(tree.self);
    bool any_known = known.some && u64_option_equal(known, state->declined_under);
    struct cold_context cold = {
        .leaf_memos = &leaf_memos,
        .intrinsic_memos = &intrinsic_memos,
        .prev = prev_for_node,
        .recording = record_tx_cold && allow_cold,
        .patches = any_patched,
        .bookmarks = true,
        .registry = self->registry,
        .state = state,
        .work = work,
        .general = hands_over ? cold_general_answer : nullptr,
        .general_context = self,
        .known = known,
        .any_known = any_known,
        .root = q->node,
        .may_change = may_change,
        .enough = LAYOUT_UNIT_MIN,
        .prev_holds_taken = !(record_tx_cold && allow_cold),
    };
    bool used_cold = false;
    struct frame_answer_layout_refusal_result_option inline_res =
        frame->try_answer_inline(frame->self, &q->kind, &ctx, budget);
    if (!inline_res.some && allow_cold) {
        struct frame_answer_layout_refusal_result_option res =
            frame->try_answer_cold_inline(frame->self, &q->kind, &ctx, &cold, budget);
        bool transient = cold_context_take_transient_decline(&cold);
        if (!(res.some && res.value.ok))
            cold_context_truncate_obs(&cold, (struct size_size_size_size_tuple){0, 0, 0, 0});
        if (res.some && res.value.ok) {
            used_cold = true;
            // A box may be placed again as it was, whatever its styles.
            struct declined *declined =
                layout_pages_pages_declined_get_mut(&cold.state->declined, node_key_slot(q->node));
            if (declined) {
                declined->streak = 0;
                declined->left = 0;
            }
        } else if (!res.some && own_widths && !transient) {
            cold_context_refuse_width(&cold, &tree, q->node, true, *budget);
        } else if (!res.some && !transient && cold_can_memo_decline(&q->kind)) {
            cold_context_mark_declined(&cold, q->node);
            if (q->kind.kind == QUESTION_KIND_LAYOUT)
                cold_context_note_known(&cold, q->node, &q->kind.layout);
            if (cold.misfit.some)
                job_state_note_misfit(cold.state, &tree, cold.misfit.value, q->node);
            // The pass that settles a root says nothing of the resizes after it.
            if (cold.recording && !cold.state->deferred.settling.some)
                job_state_note_decline(cold.state, q->node);
        }
        inline_res = res;
    }
    state->leaf_memos = leaf_memos;
    work->intrinsic_memos = intrinsic_memos;
    if (!used_cold) {
        state->any_general = true;
        // The general solver counts on from the runs it numbered for this one.
        if (work->cold_obs.pass_serial > state->pass_serial)
            state->pass_serial = work->cold_obs.pass_serial;
        cold_obs_sink_clear(&work->cold_obs);
    }
    return inline_res;
}
