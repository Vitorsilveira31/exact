// layout/api/src/incremental/observe.rs
#include "../layout.h"

static void observed_node_clear_questions(struct observed_node *self, const struct fragment_arena *arena);
static struct observe_kept observed_node_kept_for(const struct observed_node *self,
                                                  struct observe_caller caller,
                                                  struct epoch_u64_u8_triple_option pending);
static struct fragment_id_option observe_last_layout(struct observed_entry_list asked);
static bool job_state_renew_or_forget(struct job_state *self, struct layout_tree *tree, struct node_key node);
static bool job_state_renew_within(struct job_state *self, struct layout_tree *tree, struct node_key node,
                                   size_t *left);
static void job_state_renew_answers(struct job_state *self, struct layout_tree *tree, struct node_key node,
                                    struct fragment_id_fragment_id_pair arg3, size_t *left);

// observe.rs:543-551
struct observed_node observed_node_clone_retaining(const struct observed_node *self,
                                                   const struct fragment_arena *arena) {
    struct observed_entry_list asked = observed_questions_iter(&self->questions);
    EACH (entry, asked)
        observed_entry_retain(entry, arena);
    struct fragment_id_option accepted = observed_node_accepted(self);
    if (accepted.some)
        fragment_arena_retain(arena, accepted.value);
    return observed_node_clone(self);
}

// observe.rs:552-555
static void observed_node_clear_questions(struct observed_node *self, const struct fragment_arena *arena) {
    observed_questions_drain_from(&self->questions, 0, arena);
    self->standing = 0;
}

// observe.rs:559-587
// What a question of `caller` leaves in the record. `pending` is a run that has asked the first
// of its questions again, in order.
static struct observe_kept observed_node_kept_for(const struct observed_node *self,
                                                  struct observe_caller caller,
                                                  struct epoch_u64_u8_triple_option pending) {
    struct node_key_option parent = observed_node_parent(self);
    if (!parent.some || !node_key_equal(parent.value, caller.node))
        return (struct observe_kept){
            .questions = 0, .same_run = false, .replaced = caller.joined && parent.some};
    struct epoch epoch = pending.some ? pending.value.first : self->parent_epoch;
    uint64_t run = pending.some ? pending.value.second : self->parent_run;
    bool same_epoch = epoch_equal(epoch, caller.epoch);
    bool same_run = run == caller.run && (same_epoch || caller.joined);
    size_t questions;
    if (!same_run && !same_epoch)
        questions = 0;
    else if (!same_run && !caller.measuring)
        questions = self->standing;
    else if (pending.some)
        questions = pending.value.third;
    else
        questions = observed_questions_len(&self->questions);
    return (struct observe_kept){
        .questions = questions,
        .same_run = same_run,
        .replaced = caller.joined && !same_run && (caller.earlier || run == 0 || run > caller.run),
    };
}

// observe.rs:588-594
void observed_node_miss(struct observed_node *self, bool stands) {
    self->missed = self->missed == MISSED_STANDING || stands ? MISSED_STANDING : MISSED_ASKED;
}

// observe.rs:596-598
bool observed_node_made(const struct observed_node *self, struct fragment_id layout) {
    struct fragment_id_option accepted = observed_node_accepted(self);
    if (accepted.some && fragment_id_equal(accepted.value, layout))
        return true;
    if (observed_node_mixed(self))
        return false;
    struct observed_entry_list asked = observed_questions_iter(&self->questions);
    EACH (entry, asked) {
        struct fragment_id_option id = observed_entry_layout(entry);
        if (id.some && fragment_id_equal(id.value, layout))
            return true;
    }
    return false;
}

// observe.rs:601-613
bool observed_node_covers(const struct observed_node *self, struct fragment_id layout) {
    if (self->run_serial == 0 || self->missed != MISSED_NOTHING || observed_node_mixed(self))
        return false;
    struct fragment_id_option accepted = observed_node_accepted(self);
    if (accepted.some && fragment_id_equal(accepted.value, layout))
        return true;
    struct observed_entry_list asked = observed_questions_iter(&self->questions);
    EACH (entry, asked) {
        struct fragment_id_option measured =
            entry->kind == OBSERVED_ENTRY_BOX && entry->box.first == CACHE_KIND_MEASURE
                ? (struct fragment_id_option){true, entry->box.fourth}
                : observed_entry_layout(entry);
        if (measured.some && fragment_id_equal(measured.value, layout))
            return true;
    }
    return false;
}

// observe.rs:614-616
struct fragment_id_list observed_node_layouts(const struct observed_node *self) {
    struct fragment_id_list out = {};
    struct observed_entry_list asked = observed_questions_iter(&self->questions);
    EACH (entry, asked) {
        struct fragment_id_option id = observed_entry_layout(entry);
        if (id.some)
            PUSH(&out, id.value);
    }
    return out;
}

// observe.rs:617-622
void observed_node_release_all(struct observed_node *self, const struct fragment_arena *arena) {
    observed_node_clear_questions(self, arena);
    struct fragment_id_option old = observed_node_replace_accepted(self, (struct fragment_id_option){});
    if (old.some)
        fragment_arena_release(arena, old.value);
}

// observe.rs:626-631
// The layout asked for last, which the parent placed.
static struct fragment_id_option observe_last_layout(struct observed_entry_list asked) {
    EACH_BACK (entry, asked) {
        if (entry->kind == OBSERVED_ENTRY_BOX && entry->box.first == CACHE_KIND_LAYOUT)
            return (struct fragment_id_option){true, entry->box.fourth};
    }
    return (struct fragment_id_option){};
}

// The offsets of the children of two fragments, compared one after the other.
static bool observe_offsets_eq(const struct fragment *a, const struct fragment *b) {
    size_t count = child_list_len(&a->children);
    if (count != child_list_len(&b->children))
        return false;
    for (size_t i = 0; i < count; i++) {
        struct layout_point x = child_list_get(&a->children, i).value.offset;
        struct layout_point y = child_list_get(&b->children, i).value.offset;
        if (!layout_point_equal(x, y))
            return false;
    }
    return true;
}

// observe.rs:634-664
bool observe_parent_summary_eq(const struct style_box_style *style, const struct fragment *a,
                               const struct fragment *b) {
    if (!layout_size_equal(a->size, b->size) || a->index != b->index
        || !baselines_equal(a->baselines, b->baselines))
        return false;
    // A table without a shared baseline has it at the content edge of a cell.
    bool edges_observable =
        (style->part.some && style->part.value == BOX_PART_TABLE_CELL)
        || style->leaf_sizing.kind == LEAF_SIZING_BUTTON
        || (style->display == STYLE_DISPLAY_BLOCK && style->overflow.at[0] == OVERFLOW_VISIBLE
            && style->overflow.at[1] == OVERFLOW_VISIBLE)
        || a->break_token.some || b->break_token.some;
    // A flex column adds the captions of a table to its flex basis or height. One that changes
    // in content of the same height moves the rows, or itself.
    bool captions_observable =
        style->display == STYLE_DISPLAY_TABLE
        && !(length_value_is_auto(style->flex_basis) && length_value_is_auto(style->size.at[1]));
    return layout_rect_equal(fragment_overflow_for_parent(a, style), fragment_overflow_for_parent(b, style))
           && (!captions_observable || observe_offsets_eq(a, b))
           && (!edges_observable
               || (layout_sides_equal(a->padding, b->padding) && layout_sides_equal(a->border, b->border)))
           && layout_unit_option_equal(a->bfc_block_offset, b->bfc_block_offset)
           && a->self_collapsing == b->self_collapsing
           && margin_strut_equal(a->end_margin_strut, b->end_margin_strut)
           && exclusion_space_id_option_equal(a->exclusions_out, b->exclusions_out)
           && break_token_id_option_equal(a->break_token, b->break_token)
           && out_of_flows_equal(&a->out_of_flow, &b->out_of_flow) && a->proof == b->proof
           && estimate_revision_option_equal(a->provisional, b->provisional);
}

// observe.rs:669-680
struct u64_option job_state_saved_by(struct job_state *self, struct layout_tree *tree, struct node_key node,
                                     struct fragment_id layout) {
    const struct bookmark *mark = bookmarks_get(&self->bookmarks, node);
    if (mark && fragment_id_equal(mark->fragment, layout))
        return (struct u64_option){true, mark->serial};
    struct u64_option serial = layout_pages_pages_u64_get(&self->txn.isolated, node_key_slot(node));
    if (!serial.some)
        return (struct u64_option){};
    struct epoch layout_epoch = fragment_arena_get(&self->arena, layout)->key.second;
    if (!epoch_equal(layout_epoch, tree->epoch(tree->self, node)))
        return (struct u64_option){};
    return serial;
}

// observe.rs:683-696
struct u64_option job_state_joins(struct job_state *self, struct node_key node,
                                  struct observe_caller caller) {
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->caches, node);
    if (!obs)
        return (struct u64_option){};
    struct epoch_u64_u8_triple_option pending = pending_questions_get(&self->txn.pending_obs, node);
    size_t kept = observed_node_kept_for(obs, caller, pending).questions;
    struct observed_entry_list asked = observed_questions_iter(&obs->questions);
    bool any_layout = false;
    for (size_t i = 0; i < kept && i < asked.count && !any_layout; i++)
        any_layout = observed_entry_layout(&asked.at[i]).some;
    if (observed_node_mixed(obs) || obs->run_serial == 0 || obs->missed != MISSED_NOTHING || !any_layout)
        return (struct u64_option){};
    return (struct u64_option){true, obs->run_serial};
}

// observe.rs:704-707
bool job_state_renew(struct job_state *self, struct layout_tree *tree, struct node_key node) {
    return !(self->any_patched_descendant && job_state_holds_patched(self, node))
           || job_state_renew_or_forget(self, tree, node);
}

// observe.rs:710-719
static bool job_state_renew_or_forget(struct job_state *self, struct layout_tree *tree,
                                      struct node_key node) {
    size_t left = RENEWED_CHILDREN;
    bool renewed = job_state_renew_within(self, tree, node, &left);
    if (!renewed
        && layout_pages_pages_node_cache_observation(&self->caches, node)->held == OBSERVE_HELD_BELOW) {
        job_state_save_observed_for_txn(self, node);
        layout_pages_pages_node_cache_observation_mut(&self->caches, node)->held = OBSERVE_HELD_FORGOTTEN;
        struct node_cache *cache = layout_pages_pages_node_cache_cache_for(&self->caches, &self->arena, node);
        node_cache_evict_older_epochs(cache, (struct epoch){UINT64_MAX});
    }
    return renewed;
}

// observe.rs:722-724
bool job_state_holds_patched(struct job_state *self, struct node_key node) {
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->caches, node);
    return obs && observe_held_below(obs->held);
}

// observe.rs:727-737
// `left` counts the children still to visit; a box or a child that changes takes 16.
static bool job_state_renew_within(struct job_state *self, struct layout_tree *tree, struct node_key node,
                                   size_t *left) {
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->caches, node);
    struct fragment_id_option accepted = {};
    if (obs && obs->held != OBSERVE_HELD_FORGOTTEN)
        accepted = observed_node_accepted(obs);
    if (!accepted.some)
        return false;
    struct fragment_id_option renewed = job_state_renewed(self, tree, accepted.value, left);
    if (!renewed.some)
        return false;
    job_state_renew_answers(self, tree, node,
                            (struct fragment_id_fragment_id_pair){accepted.value, renewed.value}, left);
    return true;
}

// observe.rs:741-801
// Puts `new` in place of the accepted layout `old` of `node`, and renews its other answers.
static void job_state_renew_answers(struct job_state *self, struct layout_tree *tree, struct node_key node,
                                    struct fragment_id_fragment_id_pair arg3, size_t *left) {
    struct fragment_id old = arg3.first, fresh = arg3.second;
    const struct fragment_arena *arena = &self->arena;
    job_state_save_observed_for_txn(self, node);
    struct node_cache *cache = layout_pages_pages_node_cache_cache_for(&self->caches, arena, node);
    node_cache_evict_older_epochs(cache, (struct epoch){UINT64_MAX});
    enum solver solver = style_display_child_solver(tree->style(tree->self, node)->display);
    node_cache_store(cache, solver, CACHE_KIND_LAYOUT, fresh);
    size_t count = observed_questions_len(&cache->observed->questions);
    for (size_t i = 0; i < count; i++) {
        cache = layout_pages_pages_node_cache_cache_for(&self->caches, arena, node);
        struct observed_entry entry = observed_questions_as_slice(&cache->observed->questions).at[i];
        if (entry.kind == OBSERVED_ENTRY_INTRINSIC) {
            if (observed_node_unrecorded_widths(cache->observed))
                continue;
            struct intrinsic_answer *answer = entry.intrinsic.second;
            node_cache_store_intrinsic(cache, entry.intrinsic.first, intrinsic_answer_input(answer),
                                       answer->sizes);
            continue;
        }
        if (entry.kind == OBSERVED_ENTRY_ALLOWS)
            continue;
        enum cache_kind kind = entry.box.first;
        enum solver entry_solver = entry.box.second;
        struct fragment_id asked = entry.box.fourth;
        struct space_id space = observe_asked_space(entry.box.third, arena, asked);
        // Nobody reads the boxes inside a measure.
        bool measure = kind == CACHE_KIND_MEASURE;
        struct fragment_id answer;
        if (fragment_id_equal(asked, old) || measure) {
            answer = fragment_id_equal(asked, old) ? fresh : asked;
            fragment_arena_retain(arena, answer);
        } else {
            struct fragment_id_option renewed = job_state_renewed(self, tree, asked, left);
            if (!renewed.some)
                continue;
            answer = renewed.value;
        }
        cache = layout_pages_pages_node_cache_cache_for(&self->caches, arena, node);
        node_cache_store(cache, entry_solver, measure ? kind : CACHE_KIND_LAYOUT, answer);
        struct observe_asked recorded = observe_asked_new(arena, space, answer);
        struct observed_entry replacement = {
            .kind = OBSERVED_ENTRY_BOX,
            .box = {kind, entry_solver, recorded, answer},
        };
        fragment_arena_retain(arena, answer);
        struct observed_entry replaced =
            observed_questions_replace_at(&cache->observed->questions, i, replacement);
        observed_entry_release(&replaced, arena);
        fragment_arena_release(arena, answer);
    }
    struct observed_node *obs = layout_pages_pages_node_cache_observation_mut(&self->caches, node);
    observed_node_set_accepted(obs, arena, fresh);
    obs->held = OBSERVE_HELD_RENEWED;
    fragment_arena_release(arena, fresh);
    struct bookmark *mark = bookmarks_get_mut(&self->bookmarks, node);
    if (mark && fragment_id_equal(mark->fragment, old))
        mark->fragment = fresh;
}

// observe.rs:805-853
struct fragment_id_option job_state_renewed(struct job_state *self, struct layout_tree *tree,
                                            struct fragment_id layout, size_t *left) {
    const struct fragment_arena *arena = &self->arena;
    const struct fragment *f = fragment_arena_get(arena, layout);
    size_t cost = 16 + child_list_len(&f->children);
    if (*left < cost)
        return (struct fragment_id_option){};
    *left -= cost;
    bool stands = epoch_equal(f->key.second, tree->epoch(tree->self, f->node)) && !f->provisional.some;
    if (!stands)
        return (struct fragment_id_option){};
    struct child_list children = child_list_clone(&f->children);
    bool changed = false;
    size_t count = child_list_len(&children);
    for (size_t i = 0; i < count; i++) {
        struct placed_child placed = child_list_get(&children, i).value;
        const struct fragment *placed_fragment = fragment_arena_get(arena, placed.fragment);
        struct node_key child = placed_fragment->node;
        struct space_id space = placed_fragment->key.first;
        const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->caches, child);
        if (!obs)
            continue;
        if (observe_held_below(obs->held) && !job_state_renew_within(self, tree, child, left))
            return (struct fragment_id_option){};
        const struct node_cache *cache =
            layout_pages_pages_node_cache_get(&self->caches, node_key_slot(child));
        if (!cache)
            return (struct fragment_id_option){};
        obs = cache->observed;
        if (!obs)
            return (struct fragment_id_option){};
        struct fragment_id_option accepted = observed_node_accepted(obs);
        if (!accepted.some)
            return (struct fragment_id_option){};
        if (fragment_id_equal(accepted.value, placed.fragment))
            continue;
        struct space_id_epoch_pair key = {space, tree->epoch(tree->self, child)};
        const struct fragment *accepted_fragment = fragment_arena_get(arena, accepted.value);
        struct fragment_id fragment = accepted.value;
        if (!(space_id_epoch_pair_equal(&accepted_fragment->key, &key) && accepted_fragment->index == 0)) {
            enum solver solver = style_display_child_solver(tree->style(tree->self, child)->display);
            struct fragment_id_height_proof_pair_option found =
                node_cache_lookup(cache, solver, CACHE_KIND_LAYOUT, key);
            if (!found.some)
                return (struct fragment_id_option){};
            fragment = found.value.first;
        }
        if (!fragment_id_equal(fragment, placed.fragment)) {
            changed = true;
            if (*left < 16)
                return (struct fragment_id_option){};
            *left -= 16;
            placed.fragment = fragment;
            child_list_replace(&children, arena, i, placed);
        }
    }
    if (changed)
        return (struct fragment_id_option){true,
                                           fragment_arena_insert_with_children(arena, layout, children)};
    fragment_arena_retain(arena, layout);
    return (struct fragment_id_option){true, layout};
}

// observe.rs:859-870
void asking_simple_tree_record_observation(struct asking_simple_tree *self,
                                           struct observe_caller_option caller, struct node_key node,
                                           enum solver solver, struct cache_input kind,
                                           struct frame_answer answer, struct u64_option node_run) {
    asking_simple_tree_record_observation_inner(self, caller, node, solver, kind, answer, node_run,
                                                OBSERVE_READS_ANSWER);
}
