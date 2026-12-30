// layout/api/src/incremental/deferred.rs
#include "../layout.h"

static void job_state_drop_answers(struct job_state *self, struct node_key key);
static struct cold_obs_list job_state_replace_records(struct job_state *self, struct deferred_resize older,
                                                      struct deferred_resize *newer);

// deferred.rs:150-152
// The smallest layout among the records of `records` that the older pass made.
static void min_made(struct cold_obs_list records, struct fragment_id_option *first) {
    EACH (rec, records) {
        if (rec->child_run.some && (!first->some || fragment_id_compare(rec->fragment, first->value) < 0))
            *first = (struct fragment_id_option){true, rec->fragment};
    }
}

// deferred.rs:154-159
// The records of `records` at or above `first` that hold no run of their own, with their index in
// the records of the newer pass, which `index` counts on from.
static void reuse_candidates(struct cold_obs_list records, uint64_t *index, struct fragment_id_option first,
                             struct fragment_id_u64_pair_list *reused) {
    EACH (rec, records) {
        if (!rec->child_run.some && first.some && fragment_id_compare(rec->fragment, first.value) >= 0)
            PUSH(reused, {rec->fragment, *index});
        (*index)++;
    }
}

static int by_of_turn(const void *a, const void *b) {
    const struct deferred_resize *x = a, *y = b;
    return (int)x->of_turn - (int)y->of_turn;
}

static int by_fragment_then_index(const void *a, const void *b) {
    const struct fragment_id_u64_pair *x = a, *y = b;
    int by_fragment = fragment_id_compare(x->first, y->first);
    if (by_fragment)
        return by_fragment;
    return (x->second > y->second) - (x->second < y->second);
}

// The first of the resizes that the open turn made, or the count when there is none.
static uint32_t first_of_turn(const struct deferred_resize_list *waiting) {
    uint32_t i = 0;
    while (i < waiting->count && !waiting->at[i].of_turn)
        i++;
    return i;
}

// Removes the resize at `index` and moves the last one into its place, as `Vec::swap_remove` does.
static struct deferred_resize swap_remove_resize(struct deferred_resize_list *waiting, uint32_t index) {
    struct deferred_resize removed = waiting->at[index];
    waiting->at[index] = waiting->at[--waiting->count];
    return removed;
}

// The number of entries of `reused` whose layout is at or below `fragment`.
static uint32_t partition_past(struct fragment_id_u64_pair_list reused, struct fragment_id fragment) {
    uint32_t low = 0, high = reused.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (fragment_id_compare(reused.at[middle].first, fragment) <= 0)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

// The sorted entries of `reused`, with a cursor that moves as the layouts come in order.
struct reuse_cursor {
    struct fragment_id_u64_pair_list reused;
    uint32_t end;
};

// deferred.rs:168-177
// Whether `fragment` was reused by the newer pass, and at which index of its records.
static bool reuse_of(struct reuse_cursor *cursor, struct fragment_id fragment, uint64_t *index) {
    struct fragment_id_u64_pair_list reused = cursor->reused;
    if (cursor->end < reused.count && fragment_id_compare(reused.at[cursor->end].first, fragment) <= 0)
        cursor->end = partition_past(reused, fragment);
    while (cursor->end > 0 && fragment_id_compare(reused.at[cursor->end - 1].first, fragment) > 0)
        cursor->end--;
    if (!cursor->end || fragment_id_compare(reused.at[cursor->end - 1].first, fragment) != 0)
        return false;
    *index = reused.at[cursor->end - 1].second;
    return true;
}

// The state of the `keeps` test of `replace_records`.
struct keep_state {
    const struct fragment_arena *arena;
    struct deferred_resize *newer;
    struct reuse_cursor reuse;
    struct u64_set runs;
    // The run of the last record, and whether it is kept.
    uint64_t last_run;
    bool last_kept;
};

// deferred.rs:183-214
// Whether a record of the older pass stays below the newer one. A box's answer is recorded after
// what it asked, so the tests run from the last record to the first.
static bool keep_record(struct keep_state *k, const struct cold_obs *rec) {
    uint64_t i;
    if (rec->child_run.some && reuse_of(&k->reuse, rec->fragment, &i)) {
        struct cold_obs *reuse = i < k->newer->below.count ? &k->newer->below.at[i]
                                                           : &k->newer->records.at[i - k->newer->below.count];
        // Without this the box counts as laid out by an unknown run, and an edit inside
        // it does not stop there.
        reuse->child_run = rec->child_run;
        u64_set_add(&k->runs, rec->child_run.value);
    }
    if (rec->parent_run != k->last_run) {
        k->last_run = rec->parent_run;
        k->last_kept = u64_set_has(k->runs, rec->parent_run);
    }
    if (k->last_kept) {
        if (rec->child_run.some)
            u64_set_add(&k->runs, rec->child_run.value);
    } else if (rec->held) {
        fragment_arena_release(k->arena, rec->fragment);
    }
    return k->last_kept;
}

// deferred.rs:33-40
void deferred_edits_count(struct deferred_edits *self, bool resize) {
    uint8_t *since = &self->value.at[0], *before = &self->value.at[1];
    if (!resize) {
        if (*since < UINT8_MAX)
            (*since)++;
    } else if (*since > 0) {
        *before = *since;
        *since = 0;
    }
}

// deferred.rs:43-45
bool deferred_edits_alternate(const struct deferred_edits *self) {
    return self->value.at[0] == 1 && self->value.at[1] == 1;
}

// deferred.rs:64-66
struct cold_obs_ref_list deferred_resize_records(const struct deferred_resize *self) {
    struct cold_obs_ref_list refs = {};
    EACH (rec, self->below)
        PUSH(&refs, rec);
    EACH (rec, self->records)
        PUSH(&refs, rec);
    return refs;
}

// deferred.rs:68-73
void deferred_resize_release(const struct deferred_resize *self, const struct fragment_arena *arena) {
    fragment_arena_release(arena, self->layout);
    EACH (rec, self->below)
        if (rec->held)
            fragment_arena_release(arena, rec->fragment);
    EACH (rec, self->records)
        if (rec->held)
            fragment_arena_release(arena, rec->fragment);
}

// deferred.rs:85-91
void deferred_runs_insert(struct deferred_runs *self, uint64_t run) {
    if (run > self->base)
        self->new.at[run - self->base - 1] = true;
    else
        u64_set_add(&self->old, run);
}

// deferred.rs:93-99
bool deferred_runs_contains(const struct deferred_runs *self, uint64_t run) {
    if (run > self->base)
        return self->new.at[run - self->base - 1];
    return u64_set_has(self->old, run);
}

// deferred.rs:106-108
bool deferred_deferred_over_waiting(const struct deferred_deferred *self) {
    return self->collecting.some && self->waiting.count > 0;
}

// deferred.rs:112-114
bool deferred_deferred_follows(const struct deferred_deferred *self) {
    if (!self->collecting.some)
        return false;
    EACH (resize, self->waiting)
        if (node_key_equal(resize->root, self->collecting.value))
            return true;
    return false;
}

// deferred.rs:117-121
void deferred_deferred_drop_turn(struct deferred_deferred *self, const struct fragment_arena *arena) {
    for (uint32_t i = first_of_turn(&self->waiting); i < self->waiting.count;
         i = first_of_turn(&self->waiting)) {
        struct deferred_resize resize = swap_remove_resize(&self->waiting, i);
        deferred_resize_release(&resize, arena);
    }
}

// deferred.rs:124-137
bool deferred_deferred_retire_waiting(struct deferred_deferred *self, const struct fragment_arena *arena) {
    struct deferred_resize *resize = LAST(self->waiting);
    if (!resize)
        return false;
    struct cold_obs *rec = POP(&resize->records);
    if (!rec)
        rec = POP(&resize->below);
    if (rec) {
        if (rec->held)
            fragment_arena_release(arena, rec->fragment);
    } else {
        fragment_arena_release(arena, resize->layout);
        POP(&self->waiting);
    }
    return true;
}

// deferred.rs:141-145
static void job_state_drop_answers(struct job_state *self, struct node_key key) {
    struct node_cache *cache = layout_pages_pages_node_cache_get_mut(&self->caches, node_key_slot(key));
    if (cache)
        node_cache_evict_older_epochs(cache, (struct epoch){UINT64_MAX});
}

// deferred.rs:150-226
// Puts `newer`, the root's next pass, in the place of `older`. A layout that `newer` reused keeps
// the run that made it and the records below it. Returns the room of `older`'s records.
static struct cold_obs_list job_state_replace_records(struct job_state *self, struct deferred_resize older,
                                                      struct deferred_resize *newer) {
    struct fragment_id_option first = {};
    min_made(older.below, &first);
    min_made(older.records, &first);
    // The records in `newer` of layouts that `older` can have made, by the layout.
    struct fragment_id_u64_pair_list reused = {};
    uint64_t index = 0;
    reuse_candidates(newer->below, &index, first, &reused);
    reuse_candidates(newer->records, &index, first, &reused);
    if (!reused.count) {
        deferred_resize_release(&older, &self->arena);
        return older.records;
    }
    // Both lists are nearly in the order the layouts were made in, so the next one asked
    // for mostly stands just before the last.
    SORT(&reused, by_fragment_then_index);
    fragment_arena_release(&self->arena, older.layout);
    struct keep_state k = {
        .arena = &self->arena,
        .newer = newer,
        .reuse = {reused, reused.count},
    };
    // A box's answer is recorded after what it asked.
    struct cold_obs_list below = older.below;
    uint32_t from = below.count;
    EACH_BACK (rec, older.records) {
        if (keep_record(&k, rec))
            PUSH(&below, *rec);
    }
    for (uint32_t lo = from, hi = below.count; lo + 1 < hi; lo++, hi--)
        SWAP(&below.at[lo], &below.at[hi - 1]);
    struct bool_list stay = {};
    for (uint32_t i = from; i-- > 0;) {
        bool keep = keep_record(&k, &below.at[i]);
        PUSH(&stay, keep);
    }
    bool dropped = false;
    for (uint32_t i = 0; i < stay.count; i++)
        dropped = dropped || !stay.at[i];
    if (dropped) {
        uint32_t kept = 0;
        for (uint32_t i = 0; i < below.count; i++) {
            bool keep = true;
            if (stay.count)
                keep = stay.at[--stay.count];
            if (keep)
                below.at[kept++] = below.at[i];
        }
        below.count = kept;
    }
    EXTEND(&below, newer->below);
    newer->below = below;
    return older.records;
}

// deferred.rs:230-247
bool job_state_keep_resize_of_turn(struct job_state *self) {
    struct deferred_resize_list *waiting = &self->deferred.waiting;
    uint32_t i = first_of_turn(waiting);
    if (i == waiting->count)
        return false;
    struct deferred_resize resize = swap_remove_resize(waiting, i);
    for (uint32_t j = 0; j < waiting->count; j++) {
        if (node_key_equal(waiting->at[j].root, resize.root)) {
            struct deferred_resize older = swap_remove_resize(waiting, j);
            struct cold_obs_list room = job_state_replace_records(self, older, &resize);
            if (self->spare_work && room.room <= 64) {
                room.count = 0;
                self->spare_work->cold_obs.records = room;
            }
            break;
        }
    }
    resize.of_turn = false;
    PUSH(&self->deferred.waiting, resize);
    return true;
}

// deferred.rs:254-307
void asking_simple_tree_keep_records(struct asking_simple_tree *self, struct node_key root,
                                     struct fragment_id_u64_pair arg2, uint64_t base,
                                     struct cold_obs_list records) {
    struct job_state *state = self->state;
    fragment_arena_retain(&state->arena, arg2.first);
    struct deferred_runs runs = {.base = base};
    for (uint64_t i = 0; i < state->pass_serial - base; i++)
        PUSH(&runs.new, false);
    deferred_runs_insert(&runs, arg2.second);
    uint64_t last_run = 0;
    bool last_kept = false;
    // A box's answer is recorded after what it asked.
    EACH_BACK (rec, records) {
        if (rec->parent_run != last_run) {
            last_run = rec->parent_run;
            last_kept = deferred_runs_contains(&runs, rec->parent_run);
        }
        if (last_kept) {
            if (rec->child_run.some)
                deferred_runs_insert(&runs, rec->child_run.value);
            continue;
        }
        // The parent was laid out again. The next pass does not find what this run
        // asked in the parent's last layout, so the caches keep it.
        rec->held = true;
        fragment_arena_retain(&state->arena, rec->fragment);
        if (rec->child_run.some) {
            struct node_cache *cache =
                layout_pages_pages_node_cache_cache_for(&state->caches, &state->arena, rec->child);
            node_cache_store(cache, rec->child_solver, CACHE_KIND_LAYOUT, rec->fragment);
        }
    }
    struct deferred_resize resize = {
        .root = root,
        .layout = arg2.first,
        .below = {},
        .records = records,
        .of_turn = true,
    };
    struct deferred_resize_list *waiting = &state->deferred.waiting;
    for (uint32_t i = 0; i < waiting->count; i++) {
        if (waiting->at[i].of_turn && node_key_equal(waiting->at[i].root, root)) {
            struct deferred_resize older = swap_remove_resize(waiting, i);
            job_state_replace_records(state, older, &resize);
            break;
        }
    }
    PUSH(&state->deferred.waiting, resize);
}

// deferred.rs:311-331
void asking_simple_tree_apply_waiting(struct asking_simple_tree *self) {
    struct job_state *state = self->state;
    if (!state->deferred.waiting.count)
        return;
    struct deferred_resize_list waiting = TAKE(&state->deferred.waiting);
    SORT(&waiting, by_of_turn);
    bool active = state->txn.active;
    bool framed = active && state->txn.framed;
    EACH (entry, waiting) {
        struct deferred_resize resize = *entry;
        state->txn.active = (active && resize.of_turn) || framed;
        asking_simple_tree_apply_records(self, resize.below, (struct runs_shared){});
        asking_simple_tree_apply_records(self, resize.records, (struct runs_shared){});
        if (framed && !resize.of_turn) {
            struct txn_undo undo = {.kind = TXN_UNDO_RECORDED, .recorded = BOX(resize)};
            incremental_chunked_txn_undo_push(&state->txn.undo, undo);
        } else {
            deferred_resize_release(&resize, &state->arena);
        }
    }
    state->txn.active = active;
}

// deferred.rs:337-344
void layout_job_drop_answers_below(struct layout_job *self, struct node_key node) {
    struct node_key_list below = LIST_OF(struct node_key_list, node);
    struct node_key *next;
    while ((next = POP(&below))) {
        struct node_key key = *next;
        job_state_drop_answers(&self->state, key);
        job_state_drop_answers(&self->state, node_key_anonymous_text(key));
        EXTEND(&below, simple_tree_children(&self->tree, key));
    }
}

// deferred.rs:350-423
void layout_job_settle(struct layout_job *self) {
    bool between = !self->state.txn.active && !layout_job_unfinished(self).some;
    if (!self->state.deferred.roots.count || !between)
        return;
    self->state.placed.count = 0;
    struct node_key_list roots = TAKE(&self->state.deferred.roots);
    EACH (slot, roots) {
        struct node_key node = *slot;
        const struct space_id_solver_fragment_id_triple *accepted =
            layout_pages_pages_space_id_solver_fragment_id_triple_get(&self->state.accepted_roots,
                                                                      node_key_slot(node));
        if (!accepted) {
            // Rolled back, or gone within its turn. The boxes it had may be anywhere.
            struct node_key_node_cache_ref_pair_list nodes =
                layout_pages_pages_node_cache_nodes(&self->state.caches);
            struct node_key_list boxes = {};
            EACH (cached, nodes)
                PUSH(&boxes, cached->first);
            EACH (key, boxes)
                job_state_drop_answers(&self->state, *key);
            continue;
        }
        struct space_id space_id = accepted->first;
        enum solver solver = accepted->second;
        if (!simple_tree_layout_tree_contains(&self->tree, node))
            continue;
        layout_job_drop_answers_below(self, node);
        struct question_kind kind = {
            .kind = QUESTION_KIND_LAYOUT,
            .layout = fragment_arena_space(&self->state.arena, space_id),
        };
        struct layout_checkpoints slices = {};
        struct revalidation_result counts = {};
        self->state.deferred.settling = (struct node_key_option){true, node};
        // The task runs on the whole budget in one call: there is no suspension to wait on.
        slices.value = job_budget_new(UINT32_MAX);
        struct frame_answer answer = {};
        struct layout_refusal refusal = {};
        bool answered = layout_job_run_isolated(self, node, solver, kind, (struct u64_option){}, &slices,
                                                &counts, &answer, &refusal);
        self->state.deferred.settling = (struct node_key_option){};
        if (!answered || answer.kind != FRAME_ANSWER_LAYOUT) {
            layout_job_cancel(self);
            continue;
        }
        // The run's reference to the new layout passes to the accepted roots.
        struct space_id_solver_fragment_id_triple *entry =
            layout_pages_pages_space_id_solver_fragment_id_triple_get_mut(&self->state.accepted_roots,
                                                                          node_key_slot(node));
        if (!entry)
            UNREACHABLE("internal error: entered unreachable code");
        struct fragment_id old_frag = REPLACE(&entry->third, answer.layout);
        if (fragment_id_option_equal(self->state.accepted, (struct fragment_id_option){true, old_frag})) {
            fragment_arena_retain(&self->state.arena, answer.layout);
            self->state.accepted = (struct fragment_id_option){true, answer.layout};
            fragment_arena_release(&self->state.arena, old_frag);
        }
        fragment_arena_release(&self->state.arena, old_frag);
        layout_job_record_root(self, node, solver, space_id, answer.layout);
    }
    // The layouts it replaced, which no host holds.
    (void)job_state_drain_releases(&self->state, SIZE_MAX);
}
