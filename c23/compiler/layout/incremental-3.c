// layout/api/src/incremental.rs
#include "layout.h"

static bool layout_job_step_until_answer(struct layout_job *self, struct job_budget *budget,
                                         struct revalidation_result *counts, struct frame_answer_option *out,
                                         struct layout_refusal *error);
static struct fragment_id_option layout_job_placed_above(struct layout_job *self, struct node_key node,
                                                         struct node_key_fragment_id_option_map placed);

// Whether `list` holds `key`.
static bool node_key_list_holds(struct node_key_list list, struct node_key key) {
    EACH (item, list) {
        if (node_key_equal(*item, key))
            return true;
    }
    return false;
}

// `a + b` of a count, at most UINT32_MAX.
static uint32_t saturating_add_u32(uint32_t a, uint32_t b) {
    return a > UINT32_MAX - b ? UINT32_MAX : a + b;
}

// The lengths that a removed box and its text give up, counted for `layout_job_txn_remove_begin`.
static void txn_remove_begin_count(void *context, struct simple_tree *tree,
                                   void (*count)(void *, struct use, struct calculations_lengths),
                                   void *count_context) {
    struct node_key key = *(struct node_key *)context;
    count(
        count_context, (struct use){.kind = USE_DETACHED},
        (struct calculations_lengths){.kind = CALCULATIONS_LENGTHS_BOX, .box = simple_tree_style(tree, key)});
    count(count_context, (struct use){.kind = USE_DETACHED},
          (struct calculations_lengths){.kind = CALCULATIONS_LENGTHS_TEXT,
                                        .text = simple_tree_text_style(tree, key)});
}

// incremental.rs:1051-1085
void layout_job_txn_remove_begin(struct layout_job *self, struct node_key key) {
    layout_job_begin_edit(self);
    layout_job_use_calculations(self, txn_remove_begin_count, &key);
    struct node_key_option parent = simple_tree_parent(&self->tree, key);
    struct node_key_list crossed = {};
    struct removed_node removed =
        simple_tree_remove_one_capturing(&self->tree, key, &crossed, self->state.txn.active);
    bookmarks_remove(&self->state.bookmarks, &self->state.arena, key);
    if (parent.some && removed.index.some) {
        struct bookmark *mark = bookmarks_get_mut(&self->state.bookmarks, parent.value);
        if (mark)
            bookmark_changed(mark, removed.index.value, SIZE_MAX);
    }
    struct observed_node *observed = layout_pages_pages_node_cache_take_observation(&self->state.caches, key);
    struct space_id_solver_fragment_id_triple_option accepted_root =
        layout_pages_pages_space_id_solver_fragment_id_triple_remove(&self->state.accepted_roots,
                                                                     node_key_slot(key));
    if (accepted_root.some)
        layout_job_retire_layout(self, accepted_root.value.third);
    if (parent.some)
        txn_state_mark_dirty(&self->state.txn, parent.value);
    self->state.txn.removing = (struct incremental_removing_option){
        true,
        {
            .undo = BOX((struct remove_undo){removed, observed, accepted_root}),
            .crossed = crossed,
        }};
}

// incremental.rs:1088-1120
bool layout_job_txn_remove_step(struct layout_job *self) {
    struct incremental_removing_option taken = TAKE(&self->state.txn.removing);
    if (!taken.some)
        return true;
    struct incremental_removing removing = taken.value;
    EACH (c, simple_tree_orphan_children(&self->tree, &removing.undo->removed)) {
        self->state.txn.moved = true;
        txn_state_mark_dirty(&self->state.txn, *c);
    }
    if (!removed_node_orphaned(&removing.undo->removed)) {
        self->state.txn.removing = (struct incremental_removing_option){true, removing};
        return false;
    }
    struct remove_undo *undo = removing.undo;
    struct node_key key = undo->removed.key;
    if (self->state.txn.active) {
        incremental_chunked_txn_undo_push(&self->state.txn.undo,
                                          (struct txn_undo){.kind = TXN_UNDO_REMOVE, .remove = undo});
        PUSH(&self->state.txn.removed_on_commit, key);
    } else {
        job_state_discard_node_caches(&self->state, key);
        if (undo->observed)
            observed_node_release_all(undo->observed, &self->state.arena);
        if (undo->accepted_root.some) {
            fragment_arena_release_space(&self->state.arena, undo->accepted_root.value.first);
            fragment_arena_release(&self->state.arena, undo->accepted_root.value.third);
        }
    }
    EACH (anc, removing.crossed)
        txn_state_mark_dirty(&self->state.txn, *anc);
    return true;
}

// incremental.rs:1122-1128
void layout_job_mark_dirty(struct layout_job *self, struct node_key key) {
    struct asking_simple_tree asking = layout_job_asking(self);
    asking_simple_tree_apply_waiting(&asking);
    bookmarks_remove(&self->state.bookmarks, &self->state.arena, key);
    layout_job_child_changed(self, key);
    txn_state_mark_dirty(&self->state.txn, key);
}

// incremental.rs:1130-1139
void layout_job_touch_local_with_undo(struct layout_job *self, struct node_key key) {
    struct epoch old_epoch = simple_tree_epoch(&self->tree, key);
    struct epoch turn = simple_tree_own_turn(&self->tree);
    if (!epoch_equal(old_epoch, turn)) {
        if (self->state.txn.active)
            incremental_chunked_txn_undo_push(
                &self->state.txn.undo, (struct txn_undo){.kind = TXN_UNDO_EPOCH, .epoch = {key, old_epoch}});
        simple_tree_own_touch_local(&self->tree, key);
    }
}

// incremental.rs:1145-1159
void layout_job_keep_widths_beside(struct layout_job *self, struct node_key leaf) {
    struct epoch turn = simple_tree_own_turn(&self->tree);
    struct job_work *work = self->state.spare_work;
    if (!work)
        return;
    if (work->memos_of.first.value + 1 < turn.value)
        return;
    work->memos_of.first = turn;
    struct node_key_option around = {true, leaf};
    while (around.some) {
        width_memos_set_aside(&work->intrinsic_memos, around.value);
        around = simple_tree_parent(&self->tree, around.value);
    }
}

// incremental.rs:1162-1169
void layout_job_record_root(struct layout_job *self, struct node_key node, enum solver solver,
                            struct space_id space, struct fragment_id id) {
    struct cache_input input = {.kind = CACHE_INPUT_BOX,
                                .box = {CACHE_KIND_LAYOUT, space, simple_tree_epoch(&self->tree, node)}};
    uint64_t serial = self->state.last_root_run_serial;
    struct u64_option run = serial != 0 ? (struct u64_option){true, serial} : (struct u64_option){};
    struct frame_answer answer = {.kind = FRAME_ANSWER_LAYOUT, .layout = id};
    struct asking_simple_tree asking = layout_job_asking(self);
    asking_simple_tree_record_observation(&asking, (struct observe_caller_option){}, node, solver, input,
                                          answer, run);
}

// The step of one poll of an isolated question: what it spends is counted in `counts`.
struct isolated_run {
    struct layout_job *self;
    struct revalidation_result *counts;
};

static struct frame_answer_layout_refusal_result_option isolated_run_step(void *context,
                                                                          struct job_budget *budget) {
    struct isolated_run *run = context;
    uint32_t before = budget->spent;
    struct frame_answer_option answer = {};
    struct layout_refusal refusal = {};
    bool ok = layout_job_step_until_answer(run->self, budget, run->counts, &answer, &refusal);
    run->counts->spent = saturating_add_u32(run->counts->spent, budget->spent - before);
    if (!ok)
        return (struct frame_answer_layout_refusal_result_option){true, {.ok = false, .error = refusal}};
    if (!answer.some)
        return (struct frame_answer_layout_refusal_result_option){};
    return (struct frame_answer_layout_refusal_result_option){true, {.ok = true, .value = answer.value}};
}

// incremental.rs:1174-1234
bool layout_job_run_isolated(struct layout_job *self, struct node_key node, enum solver solver,
                             struct question_kind kind, struct u64_option joins,
                             struct layout_checkpoints *slices, struct revalidation_result *counts,
                             struct frame_answer *out, struct layout_refusal *error) {
    self->state.last_root_run_serial = 0;
    struct job_work *work = job_state_work(&self->state);
    work->joins = joins;
    work->preserve_layout_root = true;
    // A polled layout records each answer in the step that produced it. A second
    // flush over unrecorded answers must wait for the same settle (LLP 1186.006 D2).
    bool deferred = node_key_list_holds(self->state.deferred.roots, node);
    work->record_observations =
        !deferred
        && (!layout_checkpoints_unbounded(slices)
            || layout_pages_pages_space_id_solver_fragment_id_triple_contains_key(&self->state.accepted_roots,
                                                                                  node_key_slot(node))
            || layout_pages_pages_node_cache_observation(&self->state.caches, node) != nullptr);
    if (!work->record_observations && !deferred)
        PUSH(&self->state.deferred.roots, node);
    struct env_revision env = kind.kind == QUESTION_KIND_INTRINSIC ? kind.intrinsic.env
                              : kind.kind == QUESTION_KIND_MEASURE ? kind.measure.env
                                                                   : kind.layout.env;
    struct epoch turn = simple_tree_own_turn(&self->tree);
    struct epoch made = work->memos_of.first;
    struct env_revision made_env = work->memos_of.second;
    // A turn that only resizes a root changes the content width of no other box.
    bool resizes = self->state.deferred.collecting.some && made.value + 1 == turn.value;
    bool settles = self->state.deferred.settling.some;
    bool kept = !settles && env_revision_equal(env, made_env) && (epoch_equal(made, turn) || resizes);
    job_work_keep_memos(work, &self->state.arena, kept, (struct epoch_env_revision_pair){turn, env});
    if (resizes)
        width_memos_remove(&work->intrinsic_memos, node);
    // Ask before creating the future so it need not hold the question's space.
    struct job_question root_q = {.solver = solver, .node = node, .kind = kind};
    bool asked = true;
    struct layout_refusal asked_error = {};
    if (bookmarks_get(&self->state.bookmarks, node) != nullptr
        && !style_display_is_grid_lanes(simple_tree_style(&self->tree, node)->display))
        asked = layout_job_ask(self, work, root_q, nullptr, &asked_error);
    else
        work->pending_ask = (struct job_question_option){true, root_q};
    if (asked)
        self->state.current = work;
    else
        job_work_drop(work);
    if (!asked) {
        *error = asked_error;
        return false;
    }
    struct isolated_run run = {self, counts};
    return layout_checkpoints_advance_frame_answer_layout_refusal_result(slices, isolated_run_step, &run, out,
                                                                         error);
}

// incremental.rs:1237-1239
struct node_key_layout_refusal_pair_option layout_job_refused(struct layout_job *self) {
    return self->state.refused;
}

// The box whose frame was on top when a step of `w` refused with `refusal`, and why.
static struct node_key_layout_refusal_pair_option refused_by(const struct job_work *w,
                                                             struct layout_refusal refusal) {
    const struct active_frame *last = LAST(w->stack);
    if (!last)
        return (struct node_key_layout_refusal_pair_option){};
    return (struct node_key_layout_refusal_pair_option){true, {last->node, refusal}};
}

// Hands over the answer of an isolated question whose stack is empty, and recycles its `Work`. An
// error is returned with the `Work` dropped.
static bool isolated_answer(struct layout_job *self, struct job_work *w, struct frame_answer_option *out,
                            struct layout_refusal *error) {
    struct frame_answer_layout_refusal_result_option taken = TAKE(&w->answer);
    if (!taken.some)
        UNREACHABLE("isolated question answered");
    if (!taken.value.ok) {
        job_work_drop(w);
        *error = taken.value.error;
        return false;
    }
    job_state_recycle_work(&self->state, w);
    *out = (struct frame_answer_option){true, taken.value.value};
    return true;
}

// incremental.rs:1248-1346
// Step an isolated `Work` until its root stack finishes and yields `FrameAnswer`.
static bool layout_job_step_until_answer(struct layout_job *self, struct job_budget *budget,
                                         struct revalidation_result *counts, struct frame_answer_option *out,
                                         struct layout_refusal *error) {
    struct layout_tree tree = simple_tree_as_layout_tree(&self->tree);
    while (budget->remaining > 0) {
        struct job_work *w = self->state.current;
        if (!w) {
            *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNSUPPORTED_SPACE};
            return false;
        }
        if (w->pending_ask.some) {
            w = TAKE(&self->state.current);
            struct job_question q = TAKE(&w->pending_ask).value;
            struct layout_refusal refusal = {};
            if (!layout_job_ask(self, w, q, budget, &refusal)) {
                self->state.refused = refused_by(w, refusal);
                job_state_retire(&self->state, w);
                *error = refusal;
                return false;
            }
            struct u32_u32_pair cold = cold_obs_sink_take_counts(&w->cold_obs);
            if (cold.first != 0)
                counts->child_questions = saturating_add_u32(counts->child_questions, cold.first);
            if (!w->stack.count)
                return isolated_answer(self, w, out, error);
            self->state.current = w;
            continue;
        }
        if (!w->stack.count) {
            self->state.current = nullptr;
            return isolated_answer(self, w, out, error);
        }
        // A frame that waits for what its box saved takes a charge for each part read.
        if (w->resuming.at) {
            self->state.current = nullptr;
            job_budget_charge(budget, 1);
            job_state_enter(&self->state, &tree, w);
            self->state.current = w;
            continue;
        }
        struct frame_step next = job_state_step_frame(&self->state, &tree, budget);
        switch (next.kind) {
        case FRAME_STEP_CONTINUE:
            break;
        case FRAME_STEP_ASK: {
            counts->child_questions = saturating_add_u32(counts->child_questions, 1);
            // Consume the previous answer now, even if the next question
            // has to wait for a fresh budget.
            w = self->state.current;
            if (!w)
                UNREACHABLE("isolated question has a frame");
            job_work_clear_answer(w, &self->state.arena);
            w->pending_ask = (struct job_question_option){true, next.ask};
            break;
        }
        case FRAME_STEP_REFUSE: {
            w = TAKE(&self->state.current);
            self->state.refused = refused_by(w, next.refuse);
            job_state_retire(&self->state, w);
            *error = next.refuse;
            return false;
        }
        case FRAME_STEP_SHAPE: {
            w = TAKE(&self->state.current);
            if (layout_job_shape_sync(self, w, next.shape)) {
                self->state.current = w;
            } else {
                job_state_retire(&self->state, w);
                *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER,
                                                 .unlinked_solver = TEXT("shaping")};
                return false;
            }
            break;
        }
        case FRAME_STEP_FINISH: {
            w = TAKE(&self->state.current);
            struct asking_simple_tree asking = layout_job_asking(self);
            asking_simple_tree_finish_frame(&asking, w, next.finish);
            if (!w->stack.count)
                return isolated_answer(self, w, out, error);
            self->state.current = w;
            break;
        }
        }
    }
    *out = (struct frame_answer_option){};
    return true;
}

// incremental.rs:1348-1358
size_t layout_job_depth_of(struct layout_job *self, struct node_key node, struct layout_checkpoints *slices) {
    size_t depth = 0;
    for (;;) {
        struct node_key_option up = simple_tree_parent(&self->tree, node);
        if (!up.some)
            break;
        depth += 1;
        node = up.value;
        if (depth % INCREMENTAL_LEVELS == 0)
            layout_checkpoints_charge(slices);
    }
    return depth;
}

// incremental.rs:1362-1389
void layout_job_mark_patched_ancestors(struct layout_job *self, struct node_key child,
                                       struct node_key_option node, struct layout_checkpoints *slices) {
    // The overlay looks the parent's bookmark up, once.
    struct size_option index = simple_tree_child_index(&self->tree, child);
    if (node.some && index.some)
        bookmarks_overlay(&self->state.bookmarks, node.value, index.value);
    size_t walked = 0;
    while (node.some) {
        struct node_key id = node.value;
        layout_job_child_changed(self, id);
        const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->state.caches, id);
        if (!obs)
            break;
        node = observed_node_parent(obs);
        if (obs->held != OBSERVE_HELD_BELOW) {
            job_state_save_observed_for_txn(&self->state, id);
            self->state.any_patched_descendant = true;
            struct observed_node *mutable_obs =
                layout_pages_pages_node_cache_observation_mut(&self->state.caches, id);
            if (!mutable_obs)
                UNREACHABLE("observation of a box that was just read");
            mutable_obs->held = OBSERVE_HELD_BELOW;
        }
        walked += 1;
        if (walked % INCREMENTAL_LEVELS == 0)
            layout_checkpoints_charge(slices);
    }
}

// The child of the fragment that lays out `node`, as its boundary publishes it.
static struct fragment_id_option placed_child_is(struct layout_job *self, const struct fragment_arena *arena,
                                                 struct node_key node, struct placed_child placed) {
    struct fragment_id child = layout_job_published_child(self, placed.fragment);
    const struct fragment *c = fragment_arena_borrow(arena, child);
    if (!node_key_equal(c->node, node))
        return (struct fragment_id_option){};
    return (struct fragment_id_option){true, child};
}

// The child that lays out `node` in the fragment `fragment`: the children up to `index`, from that
// one down, then all of them in order.
static struct fragment_id_option placed_child_in(struct layout_job *self, const struct fragment_arena *arena,
                                                 struct fragment_id fragment, struct node_key node,
                                                 struct size_option index) {
    const struct fragment *f = fragment_arena_borrow(arena, fragment);
    // Hidden boxes before it are not in the list.
    if (index.some) {
        for (size_t i = index.value + 1; i-- > 0;) {
            struct placed_child_option placed = child_list_get(&f->children, i);
            if (!placed.some)
                continue;
            struct fragment_id_option found = placed_child_is(self, arena, node, placed.value);
            if (found.some)
                return found;
        }
    }
    size_t count = child_list_len(&f->children);
    for (size_t i = 0; i < count; i++) {
        struct placed_child_option placed = child_list_get(&f->children, i);
        if (!placed.some)
            continue;
        struct fragment_id_option found = placed_child_is(self, arena, node, placed.value);
        if (found.some)
            return found;
    }
    return (struct fragment_id_option){};
}

// incremental.rs:1399-1418
struct fragment_id_option layout_job_accepted_fragment(struct layout_job *self, struct node_key node) {
    if (!simple_tree_own_contains(&self->tree, node))
        return (struct fragment_id_option){};
    struct node_key_list path = {};
    struct node_key at = node;
    while (!node_key_fragment_id_option_map_has(self->state.placed, at)) {
        const struct space_id_solver_fragment_id_triple *root =
            layout_pages_pages_space_id_solver_fragment_id_triple_get(&self->state.accepted_roots,
                                                                      node_key_slot(at));
        if (root) {
            node_key_fragment_id_option_map_put(&self->state.placed, at,
                                                (struct fragment_id_option){true, root->third});
            break;
        }
        PUSH(&path, at);
        struct node_key_option up = simple_tree_parent(&self->tree, at);
        if (!up.some)
            return (struct fragment_id_option){};
        at = up.value;
    }
    EACH_BACK (next, path) {
        struct fragment_id_option found = layout_job_placed_above(self, *next, self->state.placed);
        node_key_fragment_id_option_map_put(&self->state.placed, *next, found);
    }
    struct fragment_id_option *found = node_key_fragment_id_option_map_get(self->state.placed, node);
    if (!found)
        UNREACHABLE("the placed layout of a box that was just placed");
    return *found;
}

// incremental.rs:1422-1451
// Finds `node` in the layout of the nearest box above it that has one, or, if it is positioned,
// of any box above it: its containing block places it.
static struct fragment_id_option layout_job_placed_above(struct layout_job *self, struct node_key node,
                                                         struct node_key_fragment_id_option_map placed) {
    const struct fragment_arena *arena = layout_job_arena(self);
    enum style_position position = simple_tree_style(&self->tree, node)->position;
    struct size_option index = simple_tree_child_index(&self->tree, node);
    struct node_key_option above = simple_tree_parent(&self->tree, node);
    while (above.some) {
        struct node_key at = above.value;
        const struct fragment_id_option *placed_at = node_key_fragment_id_option_map_get(placed, at);
        if (placed_at && placed_at->some) {
            struct fragment_id_option found = placed_child_in(self, arena, placed_at->value, node, index);
            if (found.some || !(position == STYLE_POSITION_ABSOLUTE || position == STYLE_POSITION_FIXED))
                return found;
        }
        index = (struct size_option){};
        above = simple_tree_parent(&self->tree, at);
    }
    return (struct fragment_id_option){};
}
