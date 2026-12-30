// layout/api/src/job/cold.rs
#include "../layout.h"

static struct min_max_sizes_option cold_context_general_widths(struct cold_context *self,
                                                               struct node_key node, enum solver solver,
                                                               struct intrinsic_input input,
                                                               struct job_budget *budget);
static bool cold_context_finds_a_change(struct cold_context *self, struct layout_tree *tree,
                                        struct node_key node);

// cold.rs:14-16
bool layout_checkpoints_unbounded(struct layout_checkpoints *self) {
    return self->value.remaining >= COLD_UNBOUNDED;
}

// cold.rs:59-67
struct solver_registry solver_registry_with_guarded_configured_factory(
    struct solver_registry self, bool (*active)(void *context), void *active_context,
    struct solver_frame_mut_layout_refusal_result_option (*factory)(void *context,
                                                                    const struct job_question *),
    void *factory_context) {
    self.configured = factory;
    self.configured_context = factory_context;
    self.configured_active = active;
    self.configured_active_context = active_context;
    return self;
}

// cold.rs:137-148
void cold_obs_sink_reset(struct cold_obs_sink *self, uint64_t pass_serial) {
    self->records.count = 0;
    self->bookmarks.count = 0;
    self->measured.count = 0;
    self->any_measured = false;
    self->pass_serial = pass_serial;
    self->last_serial = 0;
}

// cold.rs:151-166
void cold_obs_sink_recycle(struct cold_obs_sink *self) {
    self->records.count = 0;
    self->bookmarks.count = 0;
    self->kept.count = 0;
    self->measured.count = 0;
    self->last_serial = 0;
}

// cold.rs:169-179
void cold_obs_sink_release(struct cold_obs_sink *self) {
    self->records.count = 0;
    self->bookmarks.count = 0;
    self->kept.count = 0;
    self->measured.count = 0;
}

// cold.rs:182-188
void cold_obs_sink_clear(struct cold_obs_sink *self) {
    self->records.count = 0;
    self->bookmarks.count = 0;
    self->kept.count = 0;
    self->measured.count = 0;
    self->last_serial = 0;
}

// cold.rs:191-198
struct u32_u32_pair cold_obs_sink_take_counts(struct cold_obs_sink *self) {
    uint32_t questions = TAKE(&self->drained_questions);
    return (struct u32_u32_pair){questions, 0};
}

// The question that `try_widths` asks the cold solvers, as a closure of its context.
struct try_widths_ask {
    enum solver solver;
    struct question_kind question;
    const struct step_context *ctx;
    uint8_t used;
    struct job_budget *budget;
};

static struct frame_answer_layout_refusal_result_option try_widths_answer(void *context,
                                                                          struct cold_context *cold) {
    struct try_widths_ask *ask = context;
    return cold_context_try_answer(cold, ask->solver, &ask->question, ask->ctx, (struct fragment_id_option){},
                                   ask->used, ask->budget);
}

// cold.rs:262-302
struct layout_unit_option cold_context_recorded_width(struct cold_context *self, struct layout_tree *tree,
                                                      struct node_key node, struct env_revision env,
                                                      struct layout_unit_option basis) {
    if (!self->recording)
        return (struct layout_unit_option){};
    const struct observed_node *observed =
        layout_pages_pages_node_cache_observation(&self->state->caches, node);
    if (!observed)
        return (struct layout_unit_option){};
    struct node_info info = tree->node_info(tree->self, node);
    if (!natural_keeps_content_width(tree, &self->state->arena, node))
        return (struct layout_unit_option){};
    struct intrinsic_input raw = {
        .writing = info.style->writing,
        .env = env,
        .percent_basis = {.at = {basis, {}}},
        .epoch = info.epoch,
    };
    struct intrinsic_input input =
        intrinsic_input_normalize_for(&raw, style_display_child_solver(info.style->display), info.deps,
                                      info.hints, info.style, info.has_leaf);
    EACH (question, observed_questions_iter(&observed->questions)) {
        if (question->kind != OBSERVED_ENTRY_INTRINSIC)
            continue;
        struct intrinsic_answer *held = question->intrinsic.second;
        struct intrinsic_input asked = intrinsic_answer_input(held);
        asked.max_content_only = false;
        if (intrinsic_input_equal(&asked, &input))
            return (struct layout_unit_option){true, held->sizes.max_content};
    }
    return (struct layout_unit_option){};
}

// cold.rs:308-333
struct min_max_sizes_option cold_context_try_widths(struct cold_context *self, enum style_display display,
                                                    struct intrinsic_input input, struct layout_unit enough,
                                                    const struct step_context *ctx, uint8_t used,
                                                    struct job_budget *budget) {
    self->enough = enough;
    enum solver solver = style_display_child_solver(display);
    struct try_widths_ask ask = {
        solver, {.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input}, ctx, used, budget};
    struct frame_answer_layout_refusal_result_option answer =
        cold_context_unrecorded(self, try_widths_answer, &ask);
    self->enough = LAYOUT_UNIT_MIN;
    if (answer.some && answer.value.ok && answer.value.value.kind == FRAME_ANSWER_INTRINSIC)
        return (struct min_max_sizes_option){true, answer.value.value.intrinsic};
    if (answer.some)
        return (struct min_max_sizes_option){};
    if (cold_context_has_builtin(self, solver)
        && ctx->tree->hints(ctx->tree->self, ctx->node).intrinsic_depends_on_block == 0)
        return cold_context_general_widths(self, ctx->node, solver, input, budget);
    return (struct min_max_sizes_option){};
}

// The width memo of a run: it holds for `run` when that is this run or the edit that it lays out.
static bool width_memo_holds(struct cold_context *self, uint32_t run) {
    return run == self->intrinsic_memos->run
           || (run == ~self->intrinsic_memos->run && cold_context_edits(self));
}

// cold.rs:338-348
bool cold_context_width_refused(struct cold_context *self, struct layout_tree *tree, struct node_key node) {
    struct u32_bool_min_max_sizes_pair_option_pair_option found =
        layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_get(&self->intrinsic_memos->pages,
                                                                       node_key_slot(node));
    bool refused = !cold_context_answers_generally(self) && found.some
                   && width_memo_holds(self, found.value.first) && !found.value.second.some;
    struct node_key_option container = tree->parent(tree->self, node);
    if (refused && container.some)
        cold_context_note_misfit(self, container.value);
    return refused;
}

// cold.rs:353-372
void cold_context_refuse_width(struct cold_context *self, struct layout_tree *tree, struct node_key node,
                               bool asked, struct job_budget budget) {
    if (budget.remaining >= COLD_UNBOUNDED) {
        // The pass that settles a root cannot ask the general solver, and its resizes can.
        bool settles = self->state->deferred.settling.some;
        bool of_edit = cold_context_edits(self) && (asked || settles);
        struct width_memos *memos = self->intrinsic_memos;
        // The complement of a run holds for its edit, not for the resizes that keep its widths.
        uint32_t run = of_edit ? ~memos->run : memos->run;
        layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_insert(
            &memos->pages, node_key_slot(node), (struct u32_bool_min_max_sizes_pair_option_pair){run, {}});
        struct node_key_option container = tree->parent(tree->self, node);
        if (container.some)
            cold_context_note_misfit(self, container.value);
    }
}

// cold.rs:375-382
struct layout_unit cold_context_take_enough(struct cold_context *self, const struct intrinsic_input *input) {
    struct layout_unit enough = REPLACE(&self->enough, LAYOUT_UNIT_MIN);
    if (input->max_content_only)
        return LAYOUT_UNIT_MAX;
    return enough;
}

// cold.rs:388-390
bool cold_context_answers_generally(struct cold_context *self) {
    return self->general != nullptr && !self->recording;
}

// cold.rs:395-397
bool cold_context_asks_generally(struct cold_context *self) {
    return self->general != nullptr && !self->general_held;
}

// cold.rs:402-429
struct fragment_id_u64_pair_option cold_context_or_general(struct cold_context *self,
                                                           struct node_key_node_info_ref_pair arg1,
                                                           const struct constraint_space *space,
                                                           struct fragment_id_u64_pair_option solved,
                                                           uint8_t used, struct job_budget *budget) {
    if (solved.some || !cold_context_asks_generally(self))
        return solved;
    struct node_key node = arg1.first;
    const struct node_info *info = arg1.second;
    cold_context_note_known(self, node, space);
    enum solver solver = style_display_child_solver(info->style->display);
    struct question_kind kind = {.kind = QUESTION_KIND_LAYOUT, .layout = *space};
    uint8_t depth = cold_context_depth(self);
    struct frame_answer_option answer =
        cold_context_answer_generally(self, node, solver, kind, depth > used ? depth - used : 0, budget);
    if (!answer.some || answer.value.kind != FRAME_ANSWER_LAYOUT)
        return (struct fragment_id_u64_pair_option){};
    self->answers_taken += 1;
    return (struct fragment_id_u64_pair_option){true, {answer.value.layout, cold_context_last_serial(self)}};
}

// cold.rs:436-448
// The general solver's widths for a box whose own solver declines them. They depend on no width
// around the box but the basis of `input`, so one that is not yet given does not matter.
static struct min_max_sizes_option cold_context_general_widths(struct cold_context *self,
                                                               struct node_key node, enum solver solver,
                                                               struct intrinsic_input input,
                                                               struct job_budget *budget) {
    struct question_kind kind = {.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input};
    struct frame_answer_option answer =
        cold_context_answer_generally(self, node, solver, kind, cold_context_depth(self), budget);
    if (!answer.some || answer.value.kind != FRAME_ANSWER_INTRINSIC)
        return (struct min_max_sizes_option){};
    return (struct min_max_sizes_option){true, answer.value.intrinsic};
}

// cold.rs:453-457
bool cold_context_hold_general(struct cold_context *self, bool hold) {
    bool outer = self->general_held;
    self->general_held |= hold;
    return outer;
}

// cold.rs:463-467
void cold_context_note_misfit(struct cold_context *self, struct node_key node) {
    if (self->recording && cold_context_resizes(self) && self->general == nullptr)
        self->misfit = (struct node_key_option){true, node};
}

// cold.rs:472-476
bool cold_context_only_places(struct cold_context *self, struct layout_tree *tree, struct node_key child) {
    if (!self->recording || layout_pages_pages_declined_is_empty(&self->state->declined))
        return false;
    struct node_key_option parent = tree->parent(tree->self, child);
    return parent.some && job_state_is_misfit(self->state, tree, parent.value);
}

// cold.rs:481-490
bool cold_context_may_change(struct cold_context *self, struct layout_tree *tree, struct node_key node) {
    bool may = !self->may_change.some || self->may_change.value;
    return may && cold_context_finds_a_change(self, tree, node);
}

// cold.rs:493-509
static bool cold_context_finds_a_change(struct cold_context *self, struct layout_tree *tree,
                                        struct node_key node) {
    const struct fragment_arena *arena = &self->state->arena;
    if (!self->may_change.some) {
        struct u64_option gen = tree->natural_gen(tree->self);
        struct node_key_u64_pair_option of = {gen.some, {self->root, gen.value}};
        struct node_key_u64_pair_option unchanging = self->state->unchanging;
        bool kept = of.some && unchanging.some && node_key_equal(unchanging.value.first, of.value.first)
                    && unchanging.value.second == of.value.second;
        bool found = !kept && natural_may_change_at_content_height(tree, arena, self->root);
        if (!found)
            self->state->unchanging = of;
        self->may_change = (struct bool_option){true, found};
    }
    return self->may_change.value && natural_may_change_at_content_height(tree, arena, node);
}

// cold.rs:513-515
bool cold_context_resizes(struct cold_context *self) {
    return self->state->deferred.resizes;
}

// cold.rs:519-521
bool cold_context_resizes_at_once(struct cold_context *self) {
    return cold_context_resizes(self) && !self->state->deferred.collecting.some;
}

// cold.rs:525-527
uint8_t cold_context_depth(struct cold_context *self) {
    return self->work->cold_depth;
}
