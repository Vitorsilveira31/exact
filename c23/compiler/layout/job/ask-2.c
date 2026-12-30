// layout/api/src/job/ask.rs
#include "../layout.h"

static struct frame_answer_layout_refusal_result_option answered(struct frame_answer answer) {
    return (struct frame_answer_layout_refusal_result_option){true, {.ok = true, .value = answer}};
}

// ask.rs:304-368
void asking_simple_tree_finish_frame(struct asking_simple_tree *self, struct job_work *w,
                                     struct frame_answer answer) {
    job_work_clear_answer(w, &self->state->arena);
    struct active_frame frame = *POP(&w->stack);
    struct node_cache *cache =
        layout_pages_pages_node_cache_cache_for(&self->state->caches, &self->state->arena, frame.node);
    struct estimate_revision_option provisional = frame.provisional;
    struct height_proof_option proof = {};
    if (answer.kind == FRAME_ANSWER_LAYOUT && frame.input.kind == CACHE_INPUT_BOX) {
        struct fragment_id id = answer.layout;
        enum cache_kind kind = frame.input.box.first;
        struct space_id space = frame.input.box.second;
        struct epoch epoch = frame.input.box.third;
        if (!provisional.some) {
            struct height_proof_estimate_revision_option_pair stored =
                node_cache_store_finished(cache, frame.solver_id, kind, id, space, epoch, false);
            proof = (struct height_proof_option){true, stored.first};
            provisional = stored.second;
        } else {
            struct height_proof_estimate_revision_option_frame_answer_triple updated =
                layout_job_finish_provisional(&self->state->arena, cache, frame.solver_id, kind, id, space,
                                              epoch, provisional, false);
            proof = (struct height_proof_option){true, updated.first};
            provisional = updated.second;
            answer = updated.third;
            if (answer.kind != FRAME_ANSWER_LAYOUT)
                UNREACHABLE("internal error: entered unreachable code");
            id = answer.layout;
        }
        active_frame_finished_children(&frame, &self->state->bookmarks, &self->state->arena, id);
        if (!w->stack.count)
            self->state->last_root_run_serial = frame.run_serial;
    } else if (answer.kind == FRAME_ANSWER_INTRINSIC && frame.input.kind == CACHE_INPUT_INTRINSIC) {
        if (!provisional.some)
            node_cache_store_intrinsic(cache, frame.solver_id, frame.input.intrinsic, answer.intrinsic);
    } else {
        UNREACHABLE("solver answered a different question");
    }
    if (w->record_observations && w->stack.count)
        asking_simple_tree_record_observation(self, frame.caller, frame.node, frame.solver_id, frame.input,
                                              answer, (struct u64_option){true, frame.run_serial});
    struct active_frame *parent = LAST(w->stack);
    if (parent)
        parent->provisional = MAX_OF(estimate_revision_option_compare, parent->provisional, provisional);
    if (frame.poolable)
        job_work_recycle_frame(w, frame.solver_id, frame.solver);
    w->answer = answered(answer);
    w->answer_proof = proof;
}

// ask.rs:375-428
struct frame_answer_option asking_simple_tree_answer_recorded(struct asking_simple_tree *self,
                                                              struct job_work *work, struct job_question q,
                                                              struct job_budget *budget) {
    struct node_key node = q.node;
    struct active_frame_list stack = TAKE(&work->stack);
    typeof(work->cold_obs.records) records = TAKE(&work->cold_obs.records);
    typeof(work->cold_obs.bookmarks) bookmarks = TAKE(&work->cold_obs.bookmarks);
    typeof(work->cold_obs.kept) kept = TAKE(&work->cold_obs.kept);
    typeof(work->cold_obs.measured) measured = TAKE(&work->cold_obs.measured);
    bool any_measured = TAKE(&work->cold_obs.any_measured);
    self->state->any_handed_over = true;
    // A box can be answered without a pass of its own, and then takes this for its run.
    work->cold_obs.last_serial = 0;
    uint64_t last_run = TAKE(&self->state->last_root_run_serial);
    // The runs of the fast run are those after the state's count, which stays where it is.
    uint64_t first = work->cold_obs.pass_serial;
    uint64_t base = REPLACE(&self->state->pass_serial, first);
    // General frames take a cached layout as it is, so one that a boundary below has outdated
    // is renewed first. Where the cache is emptied instead, the box's last layout is in the
    // records that wait. Saved rows answer only while the box's record names their layout.
    struct layout_tree tree = simple_tree_as_layout_tree(self->tree);
    if (!job_state_renew(self->state, &tree, node) || job_state_asks_for_rows(self->state, node, &q.kind)) {
        self->state->deferred.collecting = (struct node_key_option){};
        asking_simple_tree_apply_waiting(self);
    }
    // These frames record at once, and the fast run around them may still wait. The records
    // that they read can be older than a resize that waits: an edit then climbs further.
    struct node_key_option collecting = TAKE(&self->state->deferred.collecting);
    self->state->txn.framed |= collecting.some;
    struct frame_answer_option answer = asking_simple_tree_answer_whole(self, work, q, budget);
    self->state->deferred.collecting = collecting;
    uint64_t run = REPLACE(&self->state->last_root_run_serial, last_run);
    struct cold_obs_sink *sink = &work->cold_obs;
    sink->pass_serial = REPLACE(&self->state->pass_serial, base);
    sink->records = records;
    sink->bookmarks = bookmarks;
    sink->kept = kept;
    sink->measured = measured;
    sink->any_measured = any_measured;
    // Without this the box counts as laid out by an unknown run, and an edit inside it does
    // not stop there.
    sink->last_serial = run;
    work->stack = stack;
    return answer;
}

// ask.rs:431-496
void asking_simple_tree_finish_inline_answer(struct asking_simple_tree *self, struct job_work *work,
                                             struct observe_caller_option caller, struct node_key node,
                                             enum solver solver, struct cache_input input,
                                             struct frame_answer answer) {
    if (!bookmarks_is_empty(&self->state->bookmarks))
        bookmarks_remove(&self->state->bookmarks, &self->state->arena, node);
    bool layout = input.kind == CACHE_INPUT_BOX && input.box.first == CACHE_KIND_LAYOUT;
    struct u64_option joins = work->joins;
    if (caller.some)
        joins = layout ? job_state_joins(self->state, node, caller.value) : (struct u64_option){};
    if (layout && !joins.some && !layout_pages_pages_u64_is_empty(&self->state->txn.isolated))
        layout_pages_pages_u64_remove(&self->state->txn.isolated, node_key_slot(node));
    if (answer.kind == FRAME_ANSWER_LAYOUT && input.kind == CACHE_INPUT_BOX) {
        struct node_cache *cache =
            layout_pages_pages_node_cache_cache_for(&self->state->caches, &self->state->arena, node);
        struct height_proof_estimate_revision_option_pair stored = node_cache_store_finished(
            cache, solver, input.box.first, answer.layout, input.box.second, input.box.third,
            !self->state->txn.active && !work->record_observations);
        if (work->record_observations) {
            struct fragment_id_cache_kind_pair id_kind = {answer.layout, input.box.first};
            uint64_t serial = asking_simple_tree_drain_cold_observations(self, work, id_kind, joins);
            if (!work->stack.count)
                self->state->last_root_run_serial = serial;
            else
                asking_simple_tree_record_observation(self, caller, node, solver, input, answer,
                                                      (struct u64_option){true, serial});
        }
        struct active_frame *parent = LAST(work->stack);
        if (parent)
            parent->provisional =
                MAX_OF(estimate_revision_option_compare, parent->provisional, stored.second);
        work->answer = answered(answer);
        work->answer_proof = (struct height_proof_option){true, stored.first};
    } else if (answer.kind == FRAME_ANSWER_INTRINSIC && input.kind == CACHE_INPUT_INTRINSIC) {
        struct intrinsic_input k = input.intrinsic;
        bool unrecorded = work->record_observations && simple_tree_children(self->tree, node).count > 0;
        // A question for more than a height has no room for the mark.
        struct layout_unit_option_x2 none = {};
        if (!unrecorded || layout_unit_option_x2_equal(&k.stretch_fit, &none)) {
            struct node_cache *cache =
                layout_pages_pages_node_cache_cache_for(&self->state->caches, &self->state->arena, node);
            node_cache_store_widths(cache, solver, k, answer.intrinsic, unrecorded);
        }
        if (work->record_observations && work->stack.count)
            asking_simple_tree_record_observation(self, caller, node, solver, input, answer,
                                                  (struct u64_option){true, 0});
        if (unrecorded && caller.some && node_key_equal(caller.value.node, node))
            asking_simple_tree_note_own_widths(self, node, true);
        else if (unrecorded)
            asking_simple_tree_note_unrecorded_widths(self, node);
        work->answer = answered(answer);
    } else {
        UNREACHABLE("solver answered a different question");
    }
}

// ask.rs:502-550
struct frame_answer_option asking_simple_tree_answer_whole(struct asking_simple_tree *self,
                                                           struct job_work *work, struct job_question q,
                                                           struct job_budget *budget) {
    uint32_t base = work->stack.count;
    bool outer = REPLACE(&work->nested, true);
    bool provisional = false;
    bool has_next = true;
    struct job_question next = q;
    for (;;) {
        bool refused = false;
        if (has_next) {
            has_next = false;
            struct layout_refusal error;
            refused = !asking_simple_tree_ask(self, work, next, budget, &error);
        } else if (work->stack.count == base) {
            break;
        } else {
            struct layout_tree tree = simple_tree_as_layout_tree(self->tree);
            struct frame_step step = job_state_step_top(self->state, work, &tree, budget);
            switch (step.kind) {
            case FRAME_STEP_CONTINUE:
                break;
            case FRAME_STEP_ASK:
                job_work_clear_answer(work, &self->state->arena);
                next = step.ask;
                has_next = true;
                break;
            case FRAME_STEP_FINISH:
                provisional = work->stack.at[base].provisional.some;
                asking_simple_tree_finish_frame(self, work, step.finish);
                break;
            case FRAME_STEP_SHAPE:
            case FRAME_STEP_REFUSE:
                refused = true;
                break;
            }
        }
        if (refused) {
            job_work_clear_answer(work, &self->state->arena);
            while (work->stack.count > base) {
                struct active_frame frame = *POP(&work->stack);
                cache_input_release(frame.input, &self->state->arena);
            }
            break;
        }
    }
    work->nested = outer;
    work->answer_proof = (struct height_proof_option){};
    struct frame_answer_layout_refusal_result_option taken = TAKE(&work->answer);
    if (!taken.some || !taken.value.ok)
        return (struct frame_answer_option){};
    struct frame_answer answer = taken.value.value;
    if (answer.kind == FRAME_ANSWER_LAYOUT) {
        provisional = fragment_arena_get(&self->state->arena, answer.layout)->provisional.some;
        if (provisional)
            fragment_arena_release(&self->state->arena, answer.layout);
    }
    if (provisional)
        return (struct frame_answer_option){};
    return (struct frame_answer_option){true, answer};
}

// ask.rs:557-563
void job_state_assert_new_runs(struct job_state *self, struct node_key _node) {
    // The check runs only in debug builds.
    (void)self;
    (void)_node;
}
