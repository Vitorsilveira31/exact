// layout/api/src/job/cold.rs
#include "../layout.h"

static struct cold_obs_sink *cold_context_obs_mut(struct cold_context *self);
static void cold_context_forget_kept(struct cold_context *self, size_t from);
static void cold_context_keep_bookmark(
    struct cold_context *self, struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple mark);

// cold.rs:532-553
struct frame_answer_option cold_context_answer_generally(struct cold_context *self, struct node_key node,
                                                         enum solver solver, struct question_kind kind,
                                                         uint8_t depth, struct job_budget *budget) {
    if (!self->general)
        return (struct frame_answer_option){};
    SWAP(self->leaf_memos, &self->state->leaf_memos);
    SWAP(self->intrinsic_memos, &self->work->intrinsic_memos);
    uint8_t levels = REPLACE(&self->work->cold_depth, (uint8_t)(depth > 2 ? depth - 2 : 0));
    struct job_question q = {solver, node, kind};
    struct frame_answer_option answer =
        self->general(self->general_context, self->state, self->work, q, budget);
    if (self->recording)
        self->may_change = (struct bool_option){};
    self->work->cold_depth = levels;
    SWAP(self->leaf_memos, &self->state->leaf_memos);
    SWAP(self->intrinsic_memos, &self->work->intrinsic_memos);
    return answer;
}

// cold.rs:559-573
void cold_context_keep_children(struct cold_context *self, struct layout_tree *tree,
                                struct fragment_id_list solved) {
    if (!cold_context_answers_generally(self))
        return;
    EACH (id, solved) {
        struct node_key node = fragment_arena_get(&self->state->arena, *id)->node;
        if (tree->children(tree->self, node).count)
            cold_context_keep_layout(self, node,
                                     style_display_child_solver(tree->style(tree->self, node)->display), *id);
    }
}

// cold.rs:578-582
void cold_context_note_measured(struct cold_context *self, struct fragment_id id, uint64_t run) {
    if (cold_context_edits(self))
        PUSH(&self->work->cold_obs.measured, {id, run});
}

// cold.rs:586-588
void cold_context_note_content_height(struct cold_context *self) {
    self->work->cold_obs.any_measured = true;
}

// cold.rs:592-600
void cold_context_keep_layout(struct cold_context *self, struct node_key node, enum solver solver,
                              struct fragment_id id) {
    const struct fragment_arena *arena = &self->state->arena;
    struct node_cache *cache = layout_pages_pages_node_cache_cache_for(&self->state->caches, arena, node);
    bool recorded = !self->recording;
    if (!recorded) {
        struct fragment_id_list held = node_cache_held(cache);
        EACH (h, held) {
            if (h->value == id.value) {
                recorded = true;
                break;
            }
        }
    }
    node_cache_store(cache, solver, CACHE_KIND_LAYOUT, id);
    if (!recorded)
        PUSH(&self->work->cold_obs.kept, {node, id});
}

// cold.rs:603-605
const struct cold_obs_sink *cold_context_obs(struct cold_context *self) {
    return self->recording ? &self->work->cold_obs : nullptr;
}

// cold.rs:607-609
static struct cold_obs_sink *cold_context_obs_mut(struct cold_context *self) {
    return self->recording ? &self->work->cold_obs : nullptr;
}

// cold.rs:614-617
struct size_size_pair_option cold_context_bookmark_dirty(struct cold_context *self, struct node_key node,
                                                         struct fragment_id prev) {
    const struct bookmark *mark = self->bookmarks ? bookmarks_get(&self->state->bookmarks, node) : nullptr;
    if (!mark || mark->fragment.value != prev.value)
        return (struct size_size_pair_option){};
    return (struct size_size_pair_option){true, bookmark_dirty_range(mark)};
}

// cold.rs:622-629
struct size_set_option cold_context_bookmark_overlays(struct cold_context *self, struct node_key node,
                                                      struct fragment_id prev) {
    const struct bookmark *mark = self->bookmarks ? bookmarks_get(&self->state->bookmarks, node) : nullptr;
    if (!mark || mark->fragment.value != prev.value)
        return (struct size_set_option){};
    return (struct size_set_option){true, mark->overlays};
}

// cold.rs:633-637
struct fragment_id_option cold_context_patched_fragment(struct cold_context *self, struct node_key node) {
    const struct fragment_id_node_key_list_pair *live = nullptr;
    if (self->patches)
        live = layout_pages_pages_fragment_id_node_key_list_pair_get(&self->state->patched_live,
                                                                     node_key_slot(node));
    if (live)
        return (struct fragment_id_option){true, live->first};
    const struct observed_node *o = layout_pages_pages_node_cache_observation(&self->state->caches, node);
    return o ? observed_node_accepted(o) : (struct fragment_id_option){};
}

// cold.rs:641-644
bool cold_context_has_patched(struct cold_context *self, struct node_key node) {
    return self->patches
           && (layout_pages_pages_fragment_id_node_key_list_pair_contains_key(&self->state->patched_live,
                                                                              node_key_slot(node))
               || job_state_holds_patched(self->state, node));
}

// cold.rs:647-654
bool cold_context_keeps_rows(struct cold_context *self, struct layout_tree *tree,
                             struct node_key_node_info_ref_pair arg2, const struct constraint_space *space) {
    return arg2.second->children.count >= 16 && job_state_keeps_rows(self->state, tree, arg2, space);
}

// cold.rs:661-668
bool cold_context_outdated(struct cold_context *self, struct node_key node, struct fragment_id fragment) {
    if (self->prev_of_this_run || !self->patches)
        return false;
    if (layout_pages_pages_fragment_id_node_key_list_pair_contains_key(&self->state->patched_live,
                                                                       node_key_slot(node)))
        return true;
    const struct observed_node *o = layout_pages_pages_node_cache_observation(&self->state->caches, node);
    if (!o)
        return false;
    if (observe_held_below(o->held))
        return true;
    if (o->held != OBSERVE_HELD_RENEWED)
        return false;
    struct fragment_id_option accepted = observed_node_accepted(o);
    return !(accepted.some && accepted.value.value == fragment.value);
}

// cold.rs:673-684
bool cold_context_stands(struct cold_context *self, const struct step_context *ctx, struct node_key node,
                         struct fragment_id fragment, struct epoch placed) {
    struct epoch epoch = ctx->tree->epoch(ctx->tree->self, node);
    if (ctx->tree->style_epoch(ctx->tree->self, node).value > placed.value)
        return false;
    if (cold_context_outdated(self, node, fragment))
        return false;
    const struct fragment *f = fragment_arena_get(ctx->arena, fragment);
    return node_key_equal(f->node, node) && f->key.second.value == epoch.value;
}

// cold.rs:688-690
bool cold_context_recording_obs(struct cold_context *self) {
    return self->recording;
}

// cold.rs:694-696
bool cold_context_edits(struct cold_context *self) {
    return self->work->record_observations && !cold_context_resizes(self);
}

// cold.rs:700-705
struct frame_answer_layout_refusal_result_option cold_context_unrecorded(
    struct cold_context *self,
    struct frame_answer_layout_refusal_result_option (*ask)(void *context, struct cold_context *),
    void *context) {
    bool recording = self->recording;
    self->recording = false;
    struct frame_answer_layout_refusal_result_option answer = ask(context, self);
    self->recording = recording;
    return answer;
}

// cold.rs:710-715
struct size_size_size_size_tuple cold_context_obs_mark(struct cold_context *self) {
    const struct cold_obs_sink *s = cold_context_obs(self);
    if (!s)
        return (struct size_size_size_size_tuple){};
    return (struct size_size_size_size_tuple){s->records.count, s->bookmarks.count, s->kept.count,
                                              s->measured.count};
}

// cold.rs:719-728
void cold_context_truncate_obs(struct cold_context *self, struct size_size_size_size_tuple mark) {
    struct cold_obs_sink *s = cold_context_obs_mut(self);
    if (!s)
        return;
    if (s->records.count > mark.first)
        REMOVE(&s->records, mark.first, s->records.count - mark.first);
    if (s->bookmarks.count > mark.second)
        REMOVE(&s->bookmarks, mark.second, s->bookmarks.count - mark.second);
    if (s->measured.count > mark.fourth)
        REMOVE(&s->measured, mark.fourth, s->measured.count - mark.fourth);
    if (s->kept.count > mark.third)
        cold_context_forget_kept(self, mark.third);
}

// cold.rs:734-739
// Takes the layouts kept since `from` out of the caches, as their records are dropped. A later
// run takes a layout it finds there as recorded, so an edit in it would follow older records.
static void cold_context_forget_kept(struct cold_context *self, size_t from) {
    struct node_key_fragment_id_pair_list *kept = &self->work->cold_obs.kept;
    if (from >= kept->count)
        return;
    for (size_t i = from; i < kept->count; i++) {
        struct node_key_fragment_id_pair entry = kept->at[i];
        struct node_cache *cache =
            layout_pages_pages_node_cache_cache_for(&self->state->caches, &self->state->arena, entry.first);
        node_cache_forget(cache, entry.second);
    }
    kept->count = (uint32_t)from;
}

// cold.rs:743-749
uint64_t cold_context_alloc_serial(struct cold_context *self) {
    struct cold_obs_sink *s = cold_context_obs_mut(self);
    if (!s)
        return 0;
    uint64_t next = s->pass_serial + 1;
    s->pass_serial = next ? next : 1;
    return s->pass_serial;
}

// cold.rs:753-759
void cold_context_set_last_serial(struct cold_context *self, uint64_t serial) {
    struct cold_obs_sink *s = cold_context_obs_mut(self);
    if (s)
        s->last_serial = serial;
}

// cold.rs:763-765
uint64_t cold_context_last_serial(struct cold_context *self) {
    const struct cold_obs_sink *s = cold_context_obs(self);
    return s ? s->last_serial : 0;
}

// cold.rs:769-773
void cold_context_record_obs(struct cold_context *self, struct cold_obs obs) {
    struct cold_obs_sink *s = cold_context_obs_mut(self);
    if (s)
        PUSH(&s->records, obs);
}

// cold.rs:777-779
void cold_context_record_bookmark(struct cold_context *self, struct node_key node,
                                  struct fragment_id fragment, uint64_t serial) {
    cold_context_keep_bookmark(
        self, (struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple){node, fragment,
                                                                                        serial, nullptr});
}

// cold.rs:783-793
void cold_context_record_scroll_bookmark(struct cold_context *self, struct node_key node,
                                         struct fragment_id fragment, uint64_t serial,
                                         struct scroll_content content, struct baselines baselines) {
    struct scroll_content_baselines_pair *rows =
        BOX((struct scroll_content_baselines_pair){content, baselines});
    cold_context_keep_bookmark(
        self, (struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple){node, fragment,
                                                                                        serial, rows});
}

// cold.rs:796-800
static void cold_context_keep_bookmark(
    struct cold_context *self, struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple mark) {
    struct cold_obs_sink *s = cold_context_obs_mut(self);
    if (s && mark.third != 0)
        PUSH(&s->bookmarks, mark);
}

// cold.rs:804-806
bool cold_context_records_anew(struct cold_context *self) {
    return self->prev_of_this_run || deferred_deferred_over_waiting(&self->state->deferred);
}

// cold.rs:812-824
struct u64_option cold_context_prev_serial(struct cold_context *self, struct node_key node) {
    if (cold_context_records_anew(self))
        return (struct u64_option){};
    struct u64_option joins = self->work->stack.count ? (struct u64_option){} : self->work->joins;
    const struct observed_node *o = layout_pages_pages_node_cache_observation(&self->state->caches, node);
    if (!o)
        return (struct u64_option){};
    struct fragment_id_option accepted = observed_node_accepted(o);
    bool same = accepted.some == self->prev.some
                && (!accepted.some || accepted.value.value == self->prev.value.value);
    if (!same || observed_node_mixed(o) || observed_node_left(o))
        return (struct u64_option){};
    uint64_t serial = o->run_serial;
    if (serial == 0 || (joins.some && joins.value != serial))
        return (struct u64_option){};
    return (struct u64_option){true, serial};
}

// cold.rs:828-856
bool cold_context_observed(struct cold_context *self, const struct cold_obs *obs) {
    if (!obs->ineligible && !obs->intrinsic_sizes.some && !obs->measure_unconstrained_block)
        return true;
    const struct observed_node *o =
        layout_pages_pages_node_cache_observation(&self->state->caches, obs->child);
    if (!o || observed_node_several_layouts(o))
        return false;
    if (o->missed != MISSED_NOTHING)
        return true;
    if (obs->ineligible)
        return false;
    struct observed_entry_list questions = observed_questions_iter(&o->questions);
    if (obs->measure_unconstrained_block) {
        bool asked = false;
        EACH (q, questions) {
            if (q->kind == OBSERVED_ENTRY_BOX && q->box.first == CACHE_KIND_MEASURE) {
                asked = true;
                break;
            }
        }
        if (!asked)
            return false;
    }
    if (!obs->intrinsic_sizes.some)
        return true;
    struct min_max_sizes_option limits = obs->allows ? obs->intrinsic_sizes : (struct min_max_sizes_option){};
    EACH (q, questions) {
        if (q->kind == OBSERVED_ENTRY_INTRINSIC
            && (obs->max_content_only || !intrinsic_answer_input(q->intrinsic.second).max_content_only))
            return true;
        if (q->kind == OBSERVED_ENTRY_ALLOWS && limits.some
            && observe_within(q->allows.second->sizes, limits.value))
            return true;
    }
    return false;
}

// cold.rs:860-862
bool cold_context_has_caches(struct cold_context *self) {
    return !layout_pages_pages_node_cache_is_empty(&self->state->caches);
}

// cold.rs:866-868
bool cold_context_has_cache(struct cold_context *self, struct node_key node) {
    return cold_context_has_caches(self)
           && layout_pages_pages_node_cache_contains_key(&self->state->caches, node_key_slot(node));
}

// cold.rs:873-885
struct fragment_id_option cold_context_lookup_cached(struct cold_context *self,
                                                     const struct step_context *ctx,
                                                     struct node_key_node_info_ref_pair arg2,
                                                     const struct constraint_space *space) {
    const struct fragment_arena *arena = ctx->arena;
    struct node_key node = arg2.first;
    const struct node_info *info = arg2.second;
    job_state_renew(self->state, ctx->tree, node);
    const struct node_cache *cache =
        layout_pages_pages_node_cache_get(&self->state->caches, node_key_slot(node));
    if (!cache)
        return (struct fragment_id_option){};
    struct fragment_id_option id =
        node_cache_layout_in(cache, style_display_child_solver(info->style->display), info, space);
    if (!id.some)
        return (struct fragment_id_option){};
    fragment_arena_retain(arena, id.value);
    return id;
}
