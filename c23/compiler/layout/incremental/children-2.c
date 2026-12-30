// layout/api/src/incremental/children.rs
#include "../layout.h"

enum : size_t { CHILDREN_OVERLAYS = 256 };

static struct bool_option saved_children_read_part(const struct saved_children *self, struct saved *saved);
static void job_state_measure_anew(struct job_state *self, struct layout_tree *tree, struct node_key node);
static bool layout_job_stay_as_wide(struct layout_job *self, struct node_key node, struct node_key above);
static bool layout_job_stays_as_wide_below(struct layout_job *self, struct node_key node,
                                           struct node_key above);

// The index of the first item of `set` that is at least `from`.
static uint32_t overlays_from(struct size_set set, size_t from) {
    uint32_t low = 0, high = set.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (set.at[mid] < from)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

// children.rs:414-431
struct child_resume_option saved_children_placements(const struct saved_children *self) {
    // The read cell holds the saved placements of an earlier call, if one has read a part.
    struct any taken = TAKE(self->read);
    struct saved *saved = taken.at;
    if (!saved)
        saved = saved_children_begin(self);
    if (!saved)
        return (struct child_resume_option){};
    struct bool_option part = saved_children_read_part(self, saved);
    if (!part.some)
        return (struct child_resume_option){};
    if (!part.value) {
        *self->read = (struct any){saved, ANY_SAVED};
        return (struct child_resume_option){};
    }
    struct child_list children = TAKE(&saved->children);
    return (struct child_resume_option){
        true,
        {self->tree, &self->state->arena, self->node, children, saved->first, saved->end},
    };
}

// children.rs:433-463
struct saved *saved_children_begin(const struct saved_children *self) {
    const struct bookmark *mark = self->mark;
    if (mark->scroll)
        return nullptr;
    const struct fragment_arena *arena = &self->state->arena;
    const struct observed_node *obs =
        layout_pages_pages_node_cache_observation(&self->state->caches, self->node);
    if (!obs)
        return nullptr;
    if (!fragment_id_option_equal(observed_node_accepted(obs),
                                  (struct fragment_id_option){true, mark->fragment})
        || obs->run_serial != mark->serial
        || !space_id_equal(fragment_arena_borrow(arena, mark->fragment)->key.first, self->space)
        || mark->first == SIZE_MAX)
        return nullptr;
    size_t len = self->tree->children(self->tree->self, self->node).count;
    size_t first = mark->first < len ? mark->first : len;
    struct child_list old_children =
        child_list_clone(&fragment_arena_borrow(arena, mark->fragment)->children);
    size_t old_len = child_list_len(&old_children);
    // With as many children as it had, a column is written over its kept list, and
    // otherwise after the children that stand before its first change.
    struct child_list children = old_children;
    if (len != old_len) {
        size_t kept = first < old_len ? first : old_len;
        children = child_list_prefix(&old_children, arena, kept);
    }
    return BOX((struct saved){
        .children = children,
        .first = first,
        .end = mark->end < len ? mark->end : len,
        .next = 0,
    });
}

// children.rs:467-512
// Reads a part of the retained overlays. Whether none is left; none where one is no
// child the layout placed there.
static struct bool_option saved_children_read_part(const struct saved_children *self, struct saved *saved) {
    const struct bookmark *mark = self->mark;
    if (!mark->overlays.count)
        return (struct bool_option){true, true};
    struct job_state *state = self->state;
    struct child_list old_children =
        child_list_clone(&fragment_arena_borrow(&state->arena, mark->fragment)->children);
    struct node_key_list children = self->tree->children(self->tree->self, self->node);
    size_t len = children.count;
    size_t suffix = len == child_list_len(&old_children) ? saved->end : len;
    size_t next = saved->next;
    // The overlays from `next` to `first`, then those from `suffix` to the end of the list.
    size_t chunk = SIZE_MAX;
    size_t left = CHILDREN_OVERLAYS;
    for (uint32_t part = 0; part < 2; part++) {
        size_t from = part ? (suffix > next ? suffix : next) : next;
        size_t to = part ? (len > next ? len : next) : (saved->first > next ? saved->first : next);
        for (uint32_t k = overlays_from(mark->overlays, from);
             k < mark->overlays.count && mark->overlays.at[k] < to; k++) {
            size_t i = mark->overlays.at[k];
            if (left == 0) {
                saved->next = i;
                return (struct bool_option){true, false};
            }
            // What one call reads: a chunk the list begins counts as five overlays, the rest as one.
            size_t previous = chunk;
            chunk = i / CHUNK_SIZE;
            size_t cost = previous != chunk ? 5 : 1;
            left = left > cost ? left - cost : 0;
            struct placed_child_option found = child_list_get(&old_children, i);
            if (!found.some)
                return (struct bool_option){};
            struct placed_child placed = found.value;
            struct node_key key = children.at[i];
            if (!node_key_equal(fragment_arena_borrow(&state->arena, placed.fragment)->node, key))
                return (struct bool_option){};
            struct fragment_id_option current = {};
            const struct fragment_id_node_key_list_pair *patched =
                layout_pages_pages_fragment_id_node_key_list_pair_get(&state->patched_live,
                                                                      node_key_slot(key));
            if (patched) {
                current = (struct fragment_id_option){true, patched->first};
            } else {
                const struct observed_node *obs =
                    layout_pages_pages_node_cache_observation(&state->caches, key);
                if (obs
                    && node_key_option_equal(observed_node_parent(obs),
                                             (struct node_key_option){true, self->node})
                    && obs->parent_run == mark->serial)
                    current = observed_node_accepted(obs);
            }
            if (current.some) {
                child_list_replace(&saved->children, &state->arena, i,
                                   (struct placed_child){.offset = placed.offset, .fragment = current.value});
            }
        }
    }
    return (struct bool_option){true, true};
}

// children.rs:519-528
bool job_state_may_resume(struct job_state *self, struct node_key node, struct cache_input input) {
    const struct bookmark *mark = bookmarks_get(&self->bookmarks, node);
    if (!mark || input.kind != CACHE_INPUT_BOX || input.box.first != CACHE_KIND_LAYOUT)
        return false;
    // Only while the box keeps it does the fragment stand.
    if (mark->scroll)
        return true;
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->caches, node);
    struct fragment_id_option accepted = obs ? observed_node_accepted(obs) : (struct fragment_id_option){};
    return fragment_id_option_equal(accepted, (struct fragment_id_option){true, mark->fragment})
           && space_id_equal(fragment_arena_borrow(&self->arena, mark->fragment)->key.first,
                             input.box.second);
}

// children.rs:532-541
// Before `node` is measured. At a new epoch that replaces the records of its children, and the
// next layout must not go on with the run that made the accepted one.
static void job_state_measure_anew(struct job_state *self, struct layout_tree *tree, struct node_key node) {
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->caches, node);
    struct fragment_id_option made = {};
    if (obs && obs->run_serial != 0 && !observed_node_mixed(obs))
        made = observed_node_accepted(obs);
    struct epoch epoch = tree->epoch(tree->self, node);
    if (made.some && !epoch_equal(fragment_arena_borrow(&self->arena, made.value)->key.second, epoch)) {
        job_state_save_observed_for_txn(self, node);
        observed_node_set_mixed(layout_pages_pages_node_cache_observation_mut(&self->caches, node), true);
    }
}

// children.rs:547-591
void job_state_enter(struct job_state *self, struct layout_tree *tree, struct job_work *work) {
    struct active_frame *frame = LAST(work->stack);
    struct node_key node = frame->node;
    if (work->record_observations) {
        frame->joins = frame->caller.some ? job_state_joins(self, node, frame->caller.value) : work->joins;
        if (frame->input.kind == CACHE_INPUT_BOX && frame->input.box.first == CACHE_KIND_LAYOUT) {
            struct space_id space = frame->input.box.second;
            struct u64_option joins = frame->joins;
            const struct bookmark *mark = bookmarks_get(&self->bookmarks, node);
            if (mark && joins.some && joins.value != mark->serial)
                mark = nullptr;
            const struct bookmark *resumed = nullptr;
            if (mark) {
                struct saved_children read = {
                    .tree = tree,
                    .state = self,
                    .mark = mark,
                    .node = node,
                    .space = space,
                    .read = &work->resuming,
                };
                if (frame->solver->resume(frame->solver->self, &read))
                    resumed = mark;
            }
            // Old child questions can carry the previous available height.
            // A later edit must re-enter the resized port before isolation.
            if (resumed && resumed->scroll)
                frame->joins = (struct u64_option){};
            struct u64_option serial = {};
            if (resumed && !resumed->scroll)
                serial = (struct u64_option){true, resumed->serial};
            if (work->resuming.at)
                return;
            if (serial.some) {
                frame->run_serial = serial.value;
            } else if (frame->joins.some) {
                frame->run_serial = frame->joins.value;
            } else {
                job_state_assert_new_runs(self, node);
                uint64_t next = self->pass_serial + 1;
                self->pass_serial = next > 1 ? next : 1;
                frame->run_serial = self->pass_serial;
            }
        } else {
            job_state_measure_anew(self, tree, node);
        }
    }
    bookmarks_remove(&self->bookmarks, &self->arena, node);
    if (!frame->joins.some)
        layout_pages_pages_u64_remove(&self->txn.isolated, node_key_slot(node));
}

// children.rs:600-602
bool observed_node_several_layouts(const struct observed_node *self) {
    struct fragment_id_option accepted = observed_node_accepted(self);
    struct fragment_id_list layouts = observed_node_layouts(self);
    EACH (layout, layouts) {
        if (!fragment_id_option_equal((struct fragment_id_option){true, *layout}, accepted))
            return true;
    }
    return false;
}

// children.rs:627-657
bool layout_job_isolates(struct layout_job *self, struct node_key node, struct layout_checkpoints *slices) {
    const struct observed_node *obs = layout_pages_pages_node_cache_observation(&self->state.caches, node);
    if (!obs)
        return false;
    struct node_key_observed_node_ref_bool_triple at = {node, obs, observed_node_several_layouts(obs)};
    size_t walked = 0;
    // The nearest box whose widths were read without a record of the boxes inside.
    struct node_key_option widths_of = {};
    bool asked = false;
    for (;;) {
        struct node_key_observed_node_ref_bool_triple above;
        bool error = false;
        if (!layout_job_asked_above(self, at, true, &above, &error)) {
            asked = error;
            break;
        }
        at = above;
        if (!widths_of.some && observed_node_unrecorded_widths(at.second))
            widths_of = (struct node_key_option){true, at.first};
        walked++;
        if (walked % INCREMENTAL_LEVELS == 0)
            layout_checkpoints_charge(slices);
    }
    if (!asked || (self->state.txn.moved && !layout_job_contained(self, node, slices)))
        return false;
    if (!widths_of.some)
        return true;
    return layout_job_hides_widths(self, node, widths_of.value, slices) || layout_job_keeps_widths(self, node)
           || layout_job_stay_as_wide(self, node, widths_of.value);
}

// children.rs:663-670
// Whether the boxes from `above` up whose widths were read without a record of the boxes inside
// are as wide as before the turn's edit, for all that asked them. The edit then ends at a box
// below them that gives its own answers again, as at any other: its record names each question it
// was asked but those. A turn asks once.
static bool layout_job_stay_as_wide(struct layout_job *self, struct node_key node, struct node_key above) {
    if (self->state.txn.as_wide == AS_WIDE_ASK) {
        bool stay = layout_job_stays_as_wide_below(self, node, above);
        if (!stay) {
            struct bool_option asks = layout_job_asks_as_wide(self, above);
            stay = asks.some && asks.value;
        }
        self->state.txn.as_wide = stay ? AS_WIDE_YES : AS_WIDE_NO;
    }
    return self->state.txn.as_wide == AS_WIDE_YES;
}

// children.rs:674-710
// Whether a box between `node` and `above` has the content widths it had before the edit: those
// around it then keep theirs. Each is asked before the boxes beside it are read.
static bool layout_job_stays_as_wide_below(struct layout_job *self, struct node_key node,
                                           struct node_key above) {
    struct epoch turn = simple_tree_own_turn(&self->tree);
    struct node_key_option next = simple_tree_parent(&self->tree, node);
    for (;;) {
        struct job_work *work = self->state.spare_work;
        if (work && !epoch_equal(work->memos_of.first, turn))
            work = nullptr;
        if (!work || !next.some || node_key_equal(next.value, above))
            return false;
        struct node_key at = next.value;
        next = simple_tree_parent(&self->tree, at);
        struct env_revision env = work->memos_of.second;
        struct bool_min_max_sizes_pair_option known = width_memos_before_edit(&work->intrinsic_memos, at);
        // The box around an only child tells what it would.
        bool asks = simple_tree_children(&self->tree, at).count > 1
                    && layout_job_has_one_question_of_widths(self, at);
        // A minimum that is only a bound does not tell: a box above can have read it exactly.
        if (!known.some || !asks || known.value.first)
            continue;
        struct min_max_sizes was = known.value.second;
        struct intrinsic_input input = {.env = env};
        enum solver solver = style_display_child_solver(simple_tree_style(&self->tree, at)->display);
        struct min_max_sizes_option alone = layout_job_widths_alone(self, at, solver, input, true);
        if (alone.some && min_max_sizes_equal(alone.value, was))
            break;
    }
    while (next.some) {
        struct job_work *work = self->state.spare_work;
        width_memos_hold_again(&work->intrinsic_memos, next.value);
        next = simple_tree_parent(&self->tree, next.value);
    }
    return true;
}

// children.rs:714-725
bool layout_job_has_one_question_of_widths(struct layout_job *self, struct node_key node) {
    struct node_info info = simple_tree_node_info(&self->tree, node);
    const struct style_box_style *s = info.style;
    // Other parents than a block may leave out an item's own width and its bounds.
    bool whole = (s->size.at[0].kind == LENGTH_VALUE_AUTO && s->min_size.at[0].kind == LENGTH_VALUE_AUTO
                  && s->max_size.at[0].kind == LENGTH_VALUE_AUTO);
    if (!whole) {
        struct node_key_option above = simple_tree_parent(&self->tree, node);
        whole = above.some && simple_tree_style(&self->tree, above.value)->display == STYLE_DISPLAY_BLOCK;
    }
    return whole && !style_box_style_uses_stretch(s, 0)
           && !(subtree_deps_reads_basis(info.deps, 0, false)
                || subtree_deps_reads_basis(info.deps, 1, false))
           && info.hints.intrinsic_depends_on_block == 0;
}
