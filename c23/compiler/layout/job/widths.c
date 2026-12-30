// layout/api/src/job/widths.rs
#include "../layout.h"

// widths.rs:17-20
struct bool_min_max_sizes_pair_option width_memos_get(struct width_memos *self, struct node_key node) {
    struct u32_bool_min_max_sizes_pair_option_pair_option entry =
        layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_get(&self->pages, node_key_slot(node));
    if (!entry.some || entry.value.first != self->run)
        return (struct bool_min_max_sizes_pair_option){};
    return entry.value.second;
}

// widths.rs:22-25
bool width_memos_refused(struct width_memos *self, struct node_key node) {
    struct u32_bool_min_max_sizes_pair_option_pair_option found =
        layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_get(&self->pages, node_key_slot(node));
    return found.some && !found.value.second.some
           && (found.value.first == self->run || found.value.first == ~self->run);
}

// widths.rs:27-29
void width_memos_insert(struct width_memos *self, struct node_key node, bool max_only,
                        struct min_max_sizes sizes) {
    struct bool_min_max_sizes_pair_option value = {true, {max_only, sizes}};
    layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_insert(
        &self->pages, node_key_slot(node),
        (struct u32_bool_min_max_sizes_pair_option_pair){self->run, value});
}

// widths.rs:30-32
void width_memos_remove(struct width_memos *self, struct node_key node) {
    layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_remove(&self->pages, node_key_slot(node));
}

// widths.rs:34-40
void width_memos_set_aside(struct width_memos *self, struct node_key node) {
    struct u32_bool_min_max_sizes_pair_option_pair *memo =
        layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_get_mut(&self->pages, node_key_slot(node));
    if (!memo)
        return;
    if (memo->first == self->run && memo->second.some)
        memo->first = ~self->run;
    else
        width_memos_remove(self, node);
}

// widths.rs:41-45
void width_memos_hold_again(struct width_memos *self, struct node_key node) {
    struct u32_bool_min_max_sizes_pair_option_pair *memo =
        layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_get_mut(&self->pages, node_key_slot(node));
    if (memo && memo->first == ~self->run)
        memo->first = self->run;
}

// widths.rs:46-49
struct bool_min_max_sizes_pair_option width_memos_before_edit(struct width_memos *self,
                                                              struct node_key node) {
    struct u32_bool_min_max_sizes_pair_option_pair_option entry =
        layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_get(&self->pages, node_key_slot(node));
    if (!entry.some || entry.value.first != ~self->run)
        return (struct bool_min_max_sizes_pair_option){};
    return entry.value.second;
}

// widths.rs:51-56
void width_memos_forget(struct width_memos *self, const struct fragment_arena *arena) {
    self->run = self->run + 1;
    if (self->run == 0
        || layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_len(&self->pages) > WIDTH_MEMOS_KEPT)
        width_memos_retire(self, arena);
}

// widths.rs:57-59
void width_memos_retire(struct width_memos *self, const struct fragment_arena *arena) {
    struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair pages =
        REPLACE(&self->pages, layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_default());
    layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_retire(pages, arena);
}

// widths.rs:67-85
struct min_max_sizes_option cold_context_kept_widths(
    struct cold_context *self, struct node_key child, struct layout_unit enough, bool widest,
    struct min_max_sizes_option (*find)(void *context, struct cold_context *), void *context) {
    struct bool_min_max_sizes_pair_option found = width_memos_get(self->intrinsic_memos, child);
    if (found.some
        && (!found.value.first || layout_unit_compare(found.value.second.min_content, enough) <= 0))
        return (struct min_max_sizes_option){true, found.value.second};
    struct min_max_sizes_option sizes = find(context, self);
    if (!sizes.some)
        return (struct min_max_sizes_option){};
    if (widest)
        sizes.value = min_max_sizes_fixed(sizes.value.max_content);
    bool max_only = widest || layout_unit_compare(sizes.value.min_content, enough) <= 0;
    width_memos_insert(self->intrinsic_memos, child, max_only, sizes.value);
    return sizes;
}

// widths.rs:92-98
bool asking_simple_tree_answers_unrecorded(const struct asking_simple_tree *self, struct job_work *work,
                                           struct node_key node) {
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->state->caches, node);
    struct active_frame *asker = LAST(work->stack);
    if (asker && node_key_equal(asker->node, node))
        return obs && !observed_node_own_widths(obs);
    return work->stack.count != 0 || (obs && observed_node_unrecorded_widths(obs));
}

// widths.rs:102-112
bool asking_simple_tree_note_own_widths(struct asking_simple_tree *self, struct node_key node,
                                        bool unrecorded) {
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->state->caches, node);
    if (!obs)
        return false;
    if (observed_node_own_widths(obs) != unrecorded) {
        job_state_save_observed_for_txn(self->state, node);
        struct observed_node *mut = layout_pages_pages_node_cache_observation_mut(&self->state->caches, node);
        observed_node_set_own_widths(mut, unrecorded);
    }
    return true;
}

// widths.rs:115-119
void asking_simple_tree_note_unrecorded_widths(struct asking_simple_tree *self, struct node_key node) {
    struct observed_node *obs = layout_pages_pages_node_cache_observation_mut(&self->state->caches, node);
    if (obs)
        observed_node_set_unrecorded_widths(obs);
}

// widths.rs:125-159
struct min_max_sizes_option layout_job_widths_alone(struct layout_job *self, struct node_key node,
                                                    enum solver solver, struct intrinsic_input input,
                                                    bool keep) {
    input.epoch = simple_tree_epoch(&self->tree, node);
    struct epoch turn = self->tree.turn;
    struct job_work *work = job_state_work(&self->state);
    work->keeps_widths = keep;
    work->record_observations = true;
    struct epoch_env_revision_pair of = {turn, input.env};
    bool kept = epoch_env_revision_pair_equal(work->memos_of, of);
    job_work_keep_memos(work, &self->state.arena, kept, of);
    struct question_kind kind = {.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input};
    struct job_question q = {.solver = solver, .node = node, .kind = kind};
    struct job_budget budget = job_budget_new(UINT32_MAX);
    struct cache_input cache = {.kind = CACHE_INPUT_INTRINSIC, .intrinsic = input};
    struct asking_simple_tree asking = layout_job_asking(self);
    struct frame_answer_layout_refusal_result_option answer =
        asking_simple_tree_try_ask_inline(&asking, work, &q, cache, &budget);
    struct min_max_sizes_option sizes = {};
    if (answer.some && answer.value.ok && answer.value.value.kind == FRAME_ANSWER_INTRINSIC)
        sizes = (struct min_max_sizes_option){true, answer.value.value.intrinsic};
    work->keeps_widths = false;
    if (keep && sizes.some)
        width_memos_insert(&work->intrinsic_memos, node, false, sizes.value);
    self->state.txn.spent_alone += budget.spent;
    job_state_recycle_work(&self->state, work);
    return sizes;
}
