// layout/api/src/job/ask.rs
#include "../layout.h"

// The space of a layout or a measure question; both carry one.
static struct constraint_space *question_space(struct question_kind *kind) {
    return kind->kind == QUESTION_KIND_MEASURE ? &kind->measure : &kind->layout;
}

static struct frame_answer_layout_refusal_result_option answered(struct frame_answer answer) {
    return (struct frame_answer_layout_refusal_result_option){true, {.ok = true, .value = answer}};
}

// ask.rs:14-189
bool asking_simple_tree_ask(struct asking_simple_tree *self, struct job_work *work, struct job_question q,
                            struct job_budget *budget, struct layout_refusal *error) {
    if (!simple_tree_layout_tree_contains(self->tree, q.node)) {
        *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNKNOWN_NODE};
        return false;
    }
    bool root = work->stack.count == 0 && !work->nested;
    if (root && simple_tree_has_unread_keywords(self->tree, q.node)) {
        *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_MISPLACED_FLEX_ITEM_KEYWORDS};
        return false;
    }
    struct writing writing =
        q.kind.kind == QUESTION_KIND_INTRINSIC ? q.kind.intrinsic.writing : question_space(&q.kind)->writing;
    if (types_writing_mode_is_unsupported(writing.mode)) {
        *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNSUPPORTED_WRITING_MODE};
        return false;
    }
    if (!simple_tree_check_subtree(self->tree, q.node, error))
        return false;
    // A column container and the block flow it measures at the same
    // node answer different questions, including on a cache hit.
    struct active_frame *top = LAST(work->stack);
    if (q.solver == SOLVER_BLOCK && style_box_style_establishes_columns(simple_tree_style(self->tree, q.node))
        && !(top && node_key_equal(top->node, q.node)))
        q.solver = SOLVER_COLUMNS;
    struct observe_caller_option caller = {};
    if (work->record_observations && top) {
        bool joined = top->joins.some;
        caller = (struct observe_caller_option){
            true,
            {.node = top->node,
             .solver = top->solver_id,
             .epoch = simple_tree_epoch(self->tree, top->node),
             .run = joined ? top->joins.value : top->run_serial,
             .joined = joined,
             .earlier = joined && top->joins.value <= self->state->txn.run_before,
             .measuring = top->run_serial == 0}};
    }
    enum cache_kind kind = q.kind.kind == QUESTION_KIND_MEASURE ? CACHE_KIND_MEASURE : CACHE_KIND_LAYOUT;
    if (q.kind.kind != QUESTION_KIND_INTRINSIC) {
        struct constraint_space *space = question_space(&q.kind);
        if (!(work->preserve_layout_root && root))
            space->layout_root = root;
        if (self->registry->leaf && simple_tree_has_measured_leaf(self->tree, q.node)) {
            struct layout_tree view = simple_tree_as_layout_tree(self->tree);
            if (!self->registry->leaf->apply_offer(&view, q.node, space, error))
                return false;
        }
    }
    struct epoch epoch = simple_tree_epoch(self->tree, q.node);
    struct cache_input input = {};
    if (q.kind.kind != QUESTION_KIND_INTRINSIC) {
        struct constraint_space *space = question_space(&q.kind);
        struct subtree_deps deps = simple_tree_deps(self->tree, q.node);
        // The grid's row sizing reads the minimum offer even without a percentage.
        if (q.solver == SOLVER_GRID && space->available.at[1].kind == AVAILABLE_MIN_CONTENT)
            deps.available_block = 1;
        constraint_space_normalize_in_place(space, deps, simple_tree_hints(self->tree, q.node));
        bool flex_measure_hit = kind == CACHE_KIND_MEASURE && q.solver == SOLVER_FLEX
                                && asking_simple_tree_has_builtin_solver(self, SOLVER_FLEX);
        struct space_id id = fragment_arena_intern_normalized_space(&self->state->arena, space);
        const struct node_cache *cache = nullptr;
        if (!layout_pages_pages_node_cache_is_empty(&self->state->caches)) {
            cache = layout_pages_pages_node_cache_get(&self->state->caches, node_key_slot(q.node));
            if (cache && !node_cache_may_answer(cache, epoch))
                cache = nullptr;
        }
        if (cache) {
            struct space_id_epoch_pair key = {id, epoch};
            struct fragment_id_height_proof_pair_option hit = node_cache_lookup(cache, q.solver, kind, key);
            enum cache_kind hit_kind = kind;
            if (!hit.some && flex_measure_hit) {
                hit = node_cache_lookup(cache, q.solver, CACHE_KIND_LAYOUT, key);
                hit_kind = CACHE_KIND_MEASURED_BY_LAYOUT;
            }
            if (hit.some) {
                struct frame_answer answer = {.kind = FRAME_ANSWER_LAYOUT, .layout = hit.value.first};
                if (work->record_observations && caller.some) {
                    struct cache_input box = {.kind = CACHE_INPUT_BOX, .box = {hit_kind, id, epoch}};
                    asking_simple_tree_record_observation(self, caller, q.node, q.solver, box, answer,
                                                          (struct u64_option){});
                }
                fragment_arena_release_space(&self->state->arena, id);
                fragment_arena_retain(&self->state->arena, hit.value.first);
                work->answer = answered(answer);
                work->answer_proof = (struct height_proof_option){true, hit.value.second};
                return true;
            }
        }
        input = (struct cache_input){.kind = CACHE_INPUT_BOX, .box = {kind, id, epoch}};
    } else {
        struct intrinsic_input *i = &q.kind.intrinsic;
        i->epoch = epoch;
        *i = intrinsic_input_normalize_for(
            i, q.solver, simple_tree_deps(self->tree, q.node), simple_tree_hints(self->tree, q.node),
            simple_tree_style(self->tree, q.node), simple_tree_has_measured_leaf(self->tree, q.node));
        const struct node_cache *cache =
            layout_pages_pages_node_cache_get(&self->state->caches, node_key_slot(q.node));
        // Asked alone, the box may have to leave records this time.
        bool alone = work->record_observations && !caller.some;
        bool own = work->record_observations && caller.some && node_key_equal(caller.value.node, q.node);
        struct min_max_sizes_bool_pair_option found = {};
        if (cache)
            found = node_cache_widths(cache, q.solver, i);
        if (found.some && found.value.second && alone)
            found = (struct min_max_sizes_bool_pair_option){};
        // Widths that depend on a height are recorded without the height they had.
        if (!found.some) {
            bool height = simple_tree_hints(self->tree, q.node).intrinsic_depends_on_block != 0;
            if (work->record_observations && !alone && !height) {
                const struct observed_node *held =
                    layout_pages_pages_node_cache_observation(&self->state->caches, q.node);
                struct min_max_sizes_option sizes =
                    held ? observed_node_held_widths(held, q.solver, i) : (struct min_max_sizes_option){};
                if (sizes.some)
                    found = (struct min_max_sizes_bool_pair_option){
                        true, {sizes.value, observed_node_unrecorded_widths(held)}};
            }
        }
        if (found.some) {
            bool unrecorded = found.value.second;
            if (own && !asking_simple_tree_note_own_widths(self, q.node, unrecorded) && unrecorded)
                found = (struct min_max_sizes_bool_pair_option){};
        }
        if (own && !found.some)
            asking_simple_tree_note_own_widths(self, q.node, false);
        if (found.some) {
            struct frame_answer answer = {.kind = FRAME_ANSWER_INTRINSIC, .intrinsic = found.value.first};
            bool unrecorded = found.value.second;
            if (work->record_observations && caller.some) {
                struct cache_input box = {.kind = CACHE_INPUT_INTRINSIC, .intrinsic = *i};
                asking_simple_tree_record_observation(self, caller, q.node, q.solver, box, answer,
                                                      (struct u64_option){});
                if (unrecorded && !own)
                    asking_simple_tree_note_unrecorded_widths(self, q.node);
            }
            work->answer = answered(answer);
            return true;
        }
        input = (struct cache_input){.kind = CACHE_INPUT_INTRINSIC, .intrinsic = *i};
    }
    bool started = asking_simple_tree_start(self, work, &q, input, caller, budget, error);
    if (!started)
        cache_input_release(input, &self->state->arena);
    return started;
}

// ask.rs:193-301
bool asking_simple_tree_start(struct asking_simple_tree *self, struct job_work *work,
                              const struct job_question *q, struct cache_input input,
                              struct observe_caller_option caller, struct job_budget *budget,
                              struct layout_refusal *error) {
    struct solver_frame *frame = nullptr;
    bool poolable = false;
    struct measure_leaf_mut_option leaf_source = {};
    if (simple_tree_has_leaf_storage(self->tree)
        && (q->solver == SOLVER_BLOCK || q->solver == SOLVER_FLEX || q->solver == SOLVER_GRID))
        leaf_source = simple_tree_leaf_source(self->tree, q->node);
    if (leaf_source.some) {
        const struct leaf_factory *leaf = self->registry->leaf;
        if (!leaf) {
            *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER,
                                             .unlinked_solver = TEXT("measured leaf")};
            return false;
        }
        if (budget && budget->remaining > 0) {
            job_budget_charge(budget, 1);
            struct layout_tree view = simple_tree_as_layout_tree(self->tree);
            struct space_id_epoch_pair_option key = {};
            if (input.kind == CACHE_INPUT_BOX)
                key = (struct space_id_epoch_pair_option){true, {input.box.second, input.box.third}};
            struct step_context ctx = {
                .tree = &view,
                .arena = &self->state->arena,
                .node = q->node,
                .key = key,
            };
            struct frame_answer answer = {};
            if (!leaf->answer(&q->kind, leaf_source.value, &ctx, simple_tree_epoch(self->tree, q->node),
                              &self->state->leaf_memos, budget, &answer, error))
                return false;
            asking_simple_tree_finish_inline_answer(self, work, caller, q->node, q->solver, input, answer);
            return true;
        }
        frame = leaf->frame(&q->kind, SHARE(leaf_source.value));
    } else {
        // The root's cold pass may save what the question asked.
        bool save_root_cold = !budget && work->stack.count == 0 && solver_registry_is_default(self->registry)
                              && !work->record_observations && job_work_pool_slot(q->solver).some;
        if (solver_registry_is_default(self->registry)) {
            if (budget && budget->remaining > 0
                && (!work->record_observations || !job_state_may_resume(self->state, q->node, input)
                    || (q->solver == SOLVER_GRID
                        && style_display_is_grid_lanes(simple_tree_style(self->tree, q->node)->display)))) {
                struct frame_answer_layout_refusal_result_option outcome =
                    asking_simple_tree_try_ask_inline(self, work, q, input, budget);
                if (outcome.some) {
                    if (!outcome.value.ok) {
                        *error = outcome.value.error;
                        return false;
                    }
                    asking_simple_tree_finish_inline_answer(self, work, caller, q->node, q->solver, input,
                                                            outcome.value.value);
                    return true;
                }
            }
        }
        struct solver_frame_mut_layout_refusal_result_option configured =
            solver_registry_configured_frame(self->registry, q);
        if (configured.some) {
            if (!configured.value.ok) {
                *error = configured.value.error;
                return false;
            }
            frame = configured.value.value;
        } else {
            frame = job_work_pop_pooled_frame(work, q->solver, q->node, &q->kind);
            poolable = true;
            if (!frame
                && !solver_registry_factory(self->registry, q->solver, q->node, &q->kind, &frame, error))
                return false;
        }
        if (save_root_cold)
            work->root_cold = (struct question_kind_option){true, question_kind_clone(&q->kind)};
    }
    // Frames read the records of the layout before.
    if (work->record_observations && !work->nested) {
        self->state->deferred.collecting = (struct node_key_option){};
        asking_simple_tree_apply_waiting(self);
    }
    struct active_frame top = {
        .poolable = poolable,
        .solver_id = q->solver,
        .node = q->node,
        .caller = caller,
        .input = input,
        .solver = frame,
    };
    PUSH(&work->stack, top);
    struct layout_tree view = simple_tree_as_layout_tree(self->tree);
    job_state_enter(self->state, &view, work);
    return true;
}
