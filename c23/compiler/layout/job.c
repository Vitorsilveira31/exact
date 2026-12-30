// layout/api/src/job.rs
#include "layout.h"

enum : size_t { MAX_POOLED_FRAMES = 16 };

// job.rs:49-51
void layout_checkpoints_charge(struct layout_checkpoints *self) {
    if (!self->value.remaining)
        UNREACHABLE("a layout checkpoint has no budget left where it cannot wait");
    job_budget_charge(&self->value, 1);
}

// job.rs:53-66
bool layout_checkpoints_advance_frame_answer_layout_refusal_result(
    struct layout_checkpoints *self,
    struct frame_answer_layout_refusal_result_option (*step)(void *context, struct job_budget *),
    void *context, struct frame_answer *out, struct layout_refusal *error) {
    for (;;) {
        struct job_budget budget = self->value;
        if (!budget.remaining)
            UNREACHABLE("a layout checkpoint has no budget left where it cannot wait");
        struct frame_answer_layout_refusal_result_option result = step(context, &budget);
        self->value = budget;
        if (!result.some)
            continue;
        if (!result.value.ok) {
            *error = result.value.error;
            return false;
        }
        *out = result.value.value;
        return true;
    }
}

// job.rs:53-66
struct layout_receipt layout_checkpoints_advance_layout_receipt(
    struct layout_checkpoints *self, struct layout_receipt_option (*step)(void *context, struct job_budget *),
    void *context) {
    for (;;) {
        struct job_budget budget = self->value;
        if (!budget.remaining)
            UNREACHABLE("a layout checkpoint has no budget left where it cannot wait");
        struct layout_receipt_option result = step(context, &budget);
        self->value = budget;
        if (result.some)
            return result.value;
    }
}

// job.rs:53-66
bool layout_checkpoints_advance_layout_receipt_receipt_diff_job_box_result(
    struct layout_checkpoints *self,
    struct layout_receipt_receipt_diff_job_box_result_option (*step)(void *context, struct job_budget *),
    void *context, struct layout_receipt *out, struct receipt_diff_job **error) {
    for (;;) {
        struct job_budget budget = self->value;
        if (!budget.remaining)
            UNREACHABLE("a layout checkpoint has no budget left where it cannot wait");
        struct layout_receipt_receipt_diff_job_box_result_option result = step(context, &budget);
        self->value = budget;
        if (!result.some)
            continue;
        if (!result.value.ok) {
            *error = result.value.error;
            return false;
        }
        *out = result.value.value;
        return true;
    }
}

// job.rs:53-66
void layout_checkpoints_advance_unit(struct layout_checkpoints *self,
                                     bool (*step)(void *context, struct job_budget *), void *context) {
    for (;;) {
        struct job_budget budget = self->value;
        if (!budget.remaining)
            UNREACHABLE("a layout checkpoint has no budget left where it cannot wait");
        bool done = step(context, &budget);
        self->value = budget;
        if (done)
            return;
    }
}

// job.rs:79-88
struct job_budget job_budget_new(uint32_t units) {
    return (struct job_budget){.remaining = units};
}

// job.rs:89-96
bool job_budget_charge(struct job_budget *self, uint32_t units) {
    if (units > self->remaining)
        return false;
    self->remaining -= units;
    self->spent = self->spent > UINT32_MAX - units ? UINT32_MAX : self->spent + units;
    return true;
}

// job.rs:220-225
struct slice layout_refusal_words(struct layout_refusal self) {
    if (self.kind == LAYOUT_REFUSAL_UNSUPPORTED_FRAGMENTATION)
        return self.unsupported_fragmentation;
    return TEXT("");
}

// job.rs:228-230
struct layout_refusal layout_refusal_from_unit_diagnostic(enum unit_diagnostic error) {
    return (struct layout_refusal){.kind = LAYOUT_REFUSAL_INVALID_LENGTH, .invalid_length = error};
}

// job.rs:233-235
struct frame_step frame_step_from_unit_diagnostic(enum unit_diagnostic error) {
    struct layout_refusal refusal = layout_refusal_from_unit_diagnostic(error);
    return (struct frame_step){.kind = FRAME_STEP_REFUSE, .refuse = refusal};
}

// job.rs:318-322
void cache_input_release(struct cache_input self, const struct fragment_arena *arena) {
    if (self.kind == CACHE_INPUT_BOX)
        fragment_arena_release_space(arena, self.box.second);
}

// job.rs:408-415
void job_work_drop(struct job_work *self) {
    // A frame factory can unwind while its parent cursor is outside the job's current slot.
    struct job_work_box_list *queue = TAKE(&self->release);
    if (queue) {
        struct job_work moved = REPLACE(self, job_work_default());
        PUSH(queue, BOX(moved));
    }
}

// job.rs:419-429
void job_work_keep_memos(struct job_work *self, const struct fragment_arena *arena, bool kept,
                         struct epoch_env_revision_pair of) {
    if (!kept)
        width_memos_forget(&self->intrinsic_memos, arena);
    self->memos_of = of;
}

// job.rs:432-439
struct size_option job_work_pool_slot(enum solver solver) {
    switch (solver) {
    case SOLVER_BLOCK:
        return (struct size_option){true, 0};
    case SOLVER_FLEX:
        return (struct size_option){true, 1};
    case SOLVER_GRID:
        return (struct size_option){true, 2};
    default:
        return (struct size_option){};
    }
}

// job.rs:441-454
struct solver_frame *job_work_pop_pooled_frame(struct job_work *self, enum solver solver,
                                               struct node_key node, const struct question_kind *kind) {
    struct size_option slot = job_work_pool_slot(solver);
    if (!slot.some)
        return nullptr;
    struct solver_frame **popped = POP(&self->frame_pool.at[slot.value]);
    if (!popped)
        return nullptr;
    struct solver_frame *frame = *popped;
    return frame->recycle(frame->self, node, kind) ? frame : nullptr;
}

// job.rs:456-462
void job_work_recycle_frame(struct job_work *self, enum solver solver, struct solver_frame *frame) {
    struct size_option slot = job_work_pool_slot(solver);
    if (!slot.some)
        return;
    struct solver_frame_mut_list *pool = &self->frame_pool.at[slot.value];
    if (pool->count < MAX_POOLED_FRAMES && frame->prepare_for_pool(frame->self))
        PUSH(pool, frame);
}

// job.rs:463-468
void job_work_clear_answer(struct job_work *self, const struct fragment_arena *arena) {
    self->answer_proof = (struct height_proof_option){};
    struct frame_answer_layout_refusal_result_option taken = TAKE(&self->answer);
    if (taken.some && taken.value.ok && taken.value.value.kind == FRAME_ANSWER_LAYOUT)
        fragment_arena_release(arena, taken.value.value.layout);
}

// job.rs:469-493
bool job_work_retire_one(struct job_work *self, const struct fragment_arena *arena) {
    self->pending_ask = (struct job_question_option){};
    struct shape_post *posting = TAKE(&self->posting);
    if (posting)
        posting->close(posting->self, arena);
    struct active_frame *top = LAST(self->stack);
    if (top && POP(&top->shaping))
        return false;
    struct active_frame *frame = POP(&self->stack);
    if (frame) {
        cache_input_release(frame->input, arena);
        return false;
    }
    if (TAKE(&self->diff))
        return false;
    job_work_clear_answer(self, arena);
    struct fragment_id_option root = TAKE(&self->root);
    if (root.some)
        fragment_arena_release(arena, root.value);
    return true;
}

// job.rs:579-595
struct layout_job layout_job_new(uint64_t session, uint64_t generation, struct simple_tree tree,
                                 struct solver_registry registry) {
    struct tree_mutations *edits = simple_tree_mutations(&tree);
    if (edits)
        edits->removed_nodes(edits->self);
    return (struct layout_job){
        .tree = tree, .registry = registry, .state = job_state_new(session, generation)};
}

// job.rs:596-598
const struct fragment_arena *layout_job_arena(struct layout_job *self) {
    return &self->state.arena;
}

// job.rs:606-608
struct simple_tree *layout_job_tree(struct layout_job *self) {
    return &self->tree;
}

// job.rs:659-674
void layout_job_retire(struct layout_job *self, struct node_key node) {
    job_state_save_observed_for_txn(&self->state, node);
    struct observed_node *observed = layout_pages_pages_node_cache_observation_mut(&self->state.caches, node);
    if (!observed)
        UNREACHABLE("a node is retired after it was observed");
    observed->held = OBSERVE_HELD_NOTHING;
    struct epoch old_epoch = simple_tree_epoch(&self->tree, node);
    struct tree_mutations *edits = simple_tree_mutations(&self->tree);
    if (!edits)
        UNREACHABLE("patched trees accept writes");
    struct epoch turn = edits->turn(edits->self);
    if (old_epoch.value != turn.value) {
        if (self->state.txn.active) {
            struct txn_undo undo = {.kind = TXN_UNDO_EPOCH, .epoch = {node, old_epoch}};
            incremental_chunked_txn_undo_push(&self->state.txn.undo, undo);
        }
        edits->touch_local(edits->self, node);
    }
}

// job.rs:676-686
bool layout_job_ask(struct layout_job *self, struct job_work *work, struct job_question q,
                    struct job_budget *budget, struct layout_refusal *error) {
    struct layout_tree tree = simple_tree_as_layout_tree(&self->tree);
    if (!job_state_renew(&self->state, &tree, q.node))
        layout_job_retire(self, q.node);
    struct asking_simple_tree asking = layout_job_asking(self);
    return asking_simple_tree_ask(&asking, work, q, budget, error);
}

// job.rs:689-695
struct asking_simple_tree layout_job_asking(struct layout_job *self) {
    return (struct asking_simple_tree){&self->tree, &self->registry, &self->state};
}

// job.rs:697-704
void layout_job_cancel(struct layout_job *self) {
    self->state.deferred.collecting = (struct node_key_option){};
    self->state.deferred.resizes = false;
    struct job_work *work = job_state_abandoned(&self->state);
    if (work) {
        job_state_retire(&self->state, work);
        if (self->state.cancellations < UINT32_MAX)
            self->state.cancellations++;
    }
}

// job.rs:789-822
struct height_proof_estimate_revision_option_frame_answer_triple layout_job_finish_provisional(
    const struct fragment_arena *arena, struct node_cache *cache, enum solver solver_id, enum cache_kind kind,
    struct fragment_id id, struct space_id space, struct epoch epoch,
    struct estimate_revision_option provisional, bool evict_older) {
    struct fragment *f = fragment_arena_get(arena, id);
    struct space_id_epoch_pair key = {space, epoch};
    if (!space_id_epoch_pair_equal(&f->key, &key))
        UNREACHABLE("a fragment is read for the space and epoch it was made for");
    enum height_proof f_proof = f->proof;
    struct estimate_revision_option f_prov = f->provisional;
    provisional = f_prov.some ? f_prov : provisional;
    if (!estimate_revision_option_equal(provisional, f_prov)) {
        struct fragment cloned = fragment_clone(f);
        cloned.provisional = provisional;
        struct fragment_id stamped = fragment_arena_insert(arena, cloned);
        fragment_arena_release(arena, id);
        id = stamped;
    }
    if (evict_older && epoch.value != 0)
        node_cache_evict_older_epochs(cache, epoch);
    node_cache_store(cache, solver_id, kind, id);
    fragment_arena_release_space(arena, space);
    return (struct height_proof_estimate_revision_option_frame_answer_triple){
        f_proof, provisional, {.kind = FRAME_ANSWER_LAYOUT, .layout = id}};
}

// job.rs:824-826
size_t layout_job_drain_releases(struct layout_job *self, size_t limit) {
    return job_state_drain_releases(&self->state, limit);
}

// job.rs:1059-1064
struct job_work *job_state_work(struct job_state *self) {
    struct job_work *work = TAKE(&self->spare_work);
    if (!work)
        work = BOX(job_work_default());
    work->release = SHARE(self->retired);
    work->cold_depth = COLD_DEPTH;
    return work;
}

// job.rs:1065-1094
void job_state_recycle_work(struct job_state *self, struct job_work *work) {
    work->release = nullptr;
    work->answer_proof = (struct height_proof_option){};
    work->root_cold = (struct question_kind_option){};
    work->joins = (struct u64_option){};
    work->preserve_layout_root = false;
    work->record_observations = false;
    work->stack.count = 0;
    for (size_t i = 0; i < 3; i++) {
        struct solver_frame_mut_list *slot = &work->frame_pool.at[i];
        if (slot->count > 4)
            slot->count = 4;
    }
    node_marks_reclaim(&work->cold_declined, &self->arena);
    cold_obs_sink_recycle(&work->cold_obs);
    work->next_run = 0;
    work->requested = 0;
    work->received = 0;
    self->spare_work = work;
    if (!self->txn.active)
        job_state_trim_post_burst(self);
}

// job.rs:1095-1098
void job_state_retire(struct job_state *self, struct job_work *work) {
    work->release = nullptr;
    PUSH(self->retired, work);
}

// job.rs:1101-1106
struct frame_step job_state_step_frame(struct job_state *self, struct layout_tree *tree,
                                       struct job_budget *budget) {
    struct job_work *w = TAKE(&self->current);
    if (!w)
        UNREACHABLE("a frame is stepped with no work in progress");
    struct frame_step next = job_state_step_top(self, w, tree, budget);
    self->current = w;
    return next;
}

// job.rs:1109-1146
struct frame_step job_state_step_top(struct job_state *self, struct job_work *w, struct layout_tree *tree,
                                     struct job_budget *budget) {
    struct active_frame *frame = LAST(w->stack);
    if (!frame)
        UNREACHABLE("a frame is stepped with an empty stack");
    struct space_id_epoch_pair_option key = {};
    if (frame->input.kind == CACHE_INPUT_BOX)
        key = (struct space_id_epoch_pair_option){true, {frame->input.box.second, frame->input.box.third}};
    struct child_answers_option prior = {};
    if (w->record_observations)
        prior = (struct child_answers_option){true, {frame->run_serial, &self->caches}};
    struct step_context ctx = {
        .prior = prior,
        .tree = tree,
        .arena = &self->arena,
        .node = frame->node,
        .key = key,
        .child = w->answer,
        .child_proof = w->answer_proof,
        .provisional = frame->provisional,
        .shaping = frame->shaping,
        .inline_cache = &self->inline_cache,
    };
    uint32_t remaining = budget->remaining;
    struct frame_step next = frame->solver->step(frame->solver->self, &ctx, budget);
    if (remaining == budget->remaining)
        job_budget_charge(budget, 1);
    return next;
}

// job.rs:1147-1153
struct job_state job_state_new(uint64_t session, uint64_t generation) {
    struct job_state state = job_state_default();
    state.session = session;
    state.generation = generation;
    return state;
}

// job.rs:1154-1167
size_t job_state_drain_releases(struct job_state *self, size_t limit) {
    size_t spent = 0;
    struct job_work_box_list *retired = self->retired;
    while (spent < limit) {
        struct job_work **front = FIRST(*retired);
        if (!front)
            break;
        if (job_work_retire_one(*front, &self->arena))
            (void)POP_FRONT(retired);
        spent++;
    }
    return spent + fragment_arena_drain_releases_direct(&self->arena, limit - spent);
}
