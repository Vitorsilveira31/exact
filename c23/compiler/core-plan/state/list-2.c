// engine/core-plan/src/state/list.rs
#include "../core-plan.h"
#include "list/selection.h"

static bool list_list_body_reads_any(struct list_list *self, struct size_set changed);

// Whether two sets have no item in common.
static bool size_sets_disjoint(struct size_set a, struct size_set b) {
    EACH (x, a)
        if (size_set_has(b, *x))
            return false;
    return true;
}

// The items of a set, in its order, in memory that the set shares.
static struct size_list size_set_items(struct size_set set) {
    return (struct size_list){set.at, set.count, set.count};
}

// `.map_err(corrupt)?`: the index refused a change, so the turn traps.
static bool list_corrupt_fail(enum index_error e, struct trap *error) {
    *error = list_corrupt(e);
    return false;
}

// list.rs:628-636
bool list_list_reads_any(struct list_list *self, struct size_set cells) {
    return !size_sets_disjoint(*self->subject, cells)
           || (self->options.follow_reader && !size_sets_disjoint(self->options.follow_reader->reads, cells))
           || list_list_body_reads_any(self, cells);
}

// list.rs:638-643
static bool list_list_body_reads_any(struct list_list *self, struct size_set changed) {
    if (!size_sets_disjoint(*self->body_reads, changed))
        return true;
    EACH (c, changed)
        if (directory_directory_size_get(&self->measured_reads.cells, *c).some)
            return true;
    return false;
}

// list.rs:646-655
bool list_list_subscribes(struct list_list *self, size_t cell) {
    return size_set_has(*self->subject, cell)
           || (self->options.follow_reader && size_set_has(self->options.follow_reader->reads, cell))
           || size_set_has(*self->body_reads, cell)
           || directory_directory_size_get(&self->measured_reads.cells, cell).some;
}

// list.rs:657-662
struct size_list list_list_body_cells(struct list_list *self) {
    struct size_list cells = {};
    EACH (c, *self->body_reads)
        PUSH(&cells, *c);
    EACH (m, directory_directory_size_iter(&self->measured_reads.cells))
        PUSH(&cells, m->first);
    return cells;
}

// list.rs:664-726
bool list_list_prepare(struct list_list *self, struct sole_site *site, const struct rows_program *program,
                       const struct plan *p, struct core_eval_scope *scope, struct size_set changed,
                       struct slice_u32_plan_value_map_map writes, struct prepared_list *out,
                       struct trap *error) {
    struct list_list next = list_list_clone(self);
    enum enclosing_change change = site ? list_list_enclosing_change(self, p, site) : ENCLOSING_CHANGE_SAME;
    bool enclosing_changed = enclosing_change_refreshes_rows(change);
    if (site)
        next.site = site;
    if (next.options.follow_reader
        && (change != ENCLOSING_CHANGE_SAME || !size_sets_disjoint(next.options.follow_reader->reads, changed)
            || (writes.count
                && list_list_enclosing_reads(&next, size_set_items(next.options.follow_reader->reads),
                                             writes))))
        TRY(list_list_read_follow(&next, p, scope, error));
#if EXACT_IOS && CORE_PLAN_LIST_SELECTION
    TRY(list_list_read_editing(&next, p, scope, error));
#endif
    bool refresh_all =
        enclosing_changed
        || (writes.count && list_list_enclosing_reads(&next, list_list_body_cells(self), writes));
    bool body_changed = refresh_all || list_list_body_reads_any(self, changed);
    bool subject_changed =
        change == ENCLOSING_CHANGE_MEMBERSHIP || !size_sets_disjoint(*self->subject, changed)
        || (writes.count && list_list_enclosing_reads(&next, size_set_items(*self->subject), writes));
    // Mounted indices name the previous rows until the slot exchange.
    if (subject_changed || body_changed) {
        next.quiet_origin = (struct f64_option){};
        next.retain_rows = false;
        next.passed = (struct size_option){};
    }
    struct index_turn_option index_turn = {};
    if (subject_changed || body_changed)
        index_turn = (struct index_turn_option){true, index_turn_arm(self)};
    struct u64_u64_pair work = {};
    if (subject_changed) {
        if (next.jump_buffer.some && next.jump_buffer.value.kind == JUMP_BUFFER_SHIFT_AT_EDGES)
            next.jump_buffer.value.shift_at_edges.retain = false;
        TRY(list_list_replace(&next, program, p, scope, body_changed, &work, error));
    } else if (body_changed) {
        struct size_index *index = self->index;
        enum index_error ierr = {};
        if (refresh_all) {
            if (!list_list_invalidate(&next, index, &ierr))
                return list_corrupt_fail(ierr, error);
        } else if (!list_list_invalidate_for_changes(&next, self, index, changed, &ierr)) {
            return list_corrupt_fail(ierr, error);
        }
    }
    *out = (struct prepared_list){next, index_turn, work, enclosing_changed};
    return true;
}

// The closure of `stage`: the prepare, realize and place of the list, in that order.
struct list_stage {
    struct list_list *self;
    const struct rows_program *program;
    const struct plan *p;
    struct core_turn *turn;
    struct slot_id parent;
    struct size_set changed;
    const struct instances_instances_plan_value *previous;
    struct slice_u32_plan_value_map_map writes;
};

static bool list_stage_body(void *context, struct core_eval_scope *scope, struct list_patch *out,
                            struct rows_failure *error) {
    struct list_stage *c = context;
    struct list_list *self = c->self;
    struct trap trapped = {};
    struct prepared_list prepared = {};
    if (!list_list_prepare(self, nullptr, c->program, c->p, scope, c->changed, c->writes, &prepared,
                           &trapped)) {
        *error = rows_failure_from_trap(trapped);
        return false;
    }
    struct realized realized = {};
    if (!prepared_list_realize(&prepared, self, c->program, c->p, scope, c->changed, c->previous, c->writes,
                               MAX_STRING, &realized, &trapped)) {
        *error = rows_failure_from_trap(trapped);
        return false;
    }
    return prepared_list_place(prepared, realized, self, c->program, c->turn, c->parent, c->previous, out,
                               error);
}

// list.rs:728-746
bool list_list_stage(struct list_list *self, const struct rows_program *program, const struct plan *p,
                     struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope,
                     struct size_set changed, const struct instances_instances_plan_value *previous,
                     struct slice_u32_plan_value_map_map writes, struct list_patch *out,
                     struct rows_failure *error) {
    struct list_stage c = {self, program, p, turn, parent, changed, previous, writes};
    return template_within_list_patch_rows_failure_result(self->site->frames, scope, list_stage_body, &c, out,
                                                          error);
}

// list.rs:748-754
void list_list_apply_anchor(struct list_list *self, struct placement_restored to) {
    self->offset = to.offset;
    self->anchor_shift += to.shift;
    if (PLACEMENT_PLACES)
        core_plan_placement_placement_displace(&self->placement, to.displacement);
}

// list.rs:756-762
size_t list_list_len(struct list_list *self) {
    return self->staged_prefix.count + (self->prefix->count - self->staged_pop_front) + self->items->count
           + (self->suffix->count - self->staged_pop_back) + self->staged_suffix.count;
}

// list.rs:763-784
const struct template_keyed *list_list_get_row(struct list_list *self, size_t index) {
    uint32_t found =
        sorted_find(self->fresh.at, self->fresh.count, sizeof *self->fresh.at, &index, size_order);
    if (found != NONE)
        return &self->fresh.at[found].second;
    size_t sp = self->staged_prefix.count;
    if (index < sp)
        return &self->staged_prefix.at[sp - 1 - index];
    size_t at = index - sp, p = self->prefix->count - self->staged_pop_front;
    if (at < p)
        return &self->prefix->at[p - 1 - at];
    at -= p;
    if (at < self->items->count)
        return &self->items->at[at];
    at -= self->items->count;
    size_t s = self->suffix->count - self->staged_pop_back;
    if (at < s)
        return &self->suffix->at[at];
    return at - s < self->staged_suffix.count ? &self->staged_suffix.at[at - s] : nullptr;
}

// list.rs:786-788
const struct template_keyed *list_list_row(struct list_list *self, size_t index) {
    const struct template_keyed *row = list_list_get_row(self, index);
    if (!row)
        UNREACHABLE("list row in bounds");
    return row;
}

// Writes the end's pending removals and additions into its own memory, as `fold` does.
static void list_fold_end(struct template_keyed_list **end, size_t *removed,
                          struct template_keyed_list *added) {
    if (*removed > 0 || added->count) {
        OWN(end, template_keyed_list_clone(**end));
        struct template_keyed_list *rows = *end;
        rows->count -= (uint32_t)*removed;
        *removed = 0;
        EXTEND(rows, *added);
        *added = (struct template_keyed_list){};
    }
}

// list.rs:791-820
void list_list_fold(struct list_list *self) {
    list_fold_end(&self->prefix, &self->staged_pop_front, &self->staged_prefix);
    list_fold_end(&self->suffix, &self->staged_pop_back, &self->staged_suffix);
    size_t p = self->prefix->count, mid = self->items->count;
    struct size_template_keyed_pair_list fresh = TAKE(&self->fresh);
    EACH (pair, fresh) {
        if (pair->first < p) {
            OWN(&self->prefix, template_keyed_list_clone(*self->prefix));
            self->prefix->at[p - 1 - pair->first] = pair->second;
        } else if (pair->first < p + mid) {
            OWN(&self->items, template_keyed_list_clone(*self->items));
            self->items->at[pair->first - p] = pair->second;
        } else {
            OWN(&self->suffix, template_keyed_list_clone(*self->suffix));
            self->suffix->at[pair->first - p - mid] = pair->second;
        }
    }
}

// One surviving run of rows: where it was, where it is now, and how many rows it has.
struct run_map {
    size_t old_start, new_start, count;
};

// The place of a row of the run in the new list, for an anchor that keeps its row.
static struct size_option run_map_resolve(void *context, size_t old) {
    const struct run_map *run = context;
    if (!run->count)
        return (struct size_option){};
    return (struct size_option){true, run->new_start + (old - run->old_start)};
}

// The row of the run that an old position keeps, clamped into the run.
static struct size_option run_map_retarget(void *context, size_t old) {
    const struct run_map *run = context;
    if (!run->count)
        return (struct size_option){};
    size_t low = run->old_start, high = run->old_start + run->count - 1;
    return (struct size_option){true, old < low ? low : old > high ? high : old};
}

// Every old row keeps its place.
static struct size_option index_some(void *context, size_t i) {
    (void)context;
    return (struct size_option){true, i};
}

// The position of an old row's key in the index now.
struct restore_position {
    struct list_list *self;
    const struct size_index *index;
};

static struct size_option restore_position_at(void *context, size_t old) {
    const struct restore_position *r = context;
    return size_index_position(r->index, list_list_row(r->self, old)->identity);
}

// The window's reads of the subject, as `window_inputs` reports them.
struct replace_reads {
    struct u32_set props;
    bool enclosing;
};

static void replace_record(void *context, struct window_read read) {
    struct replace_reads *seen = context;
    if (read.kind == WINDOW_READ_PROP)
        u32_set_add(&seen->props, read.prop);
    else
        seen->enclosing = true;
}

struct replace_occurrences_call {
    const struct rows_program *program;
    const struct plan *p;
    uint32_t region;
    struct list_standing *kept;
};

static bool replace_occurrences(void *context, struct core_eval_scope *scope, struct occurrences *out,
                                struct trap *error) {
    const struct replace_occurrences_call *call = context;
    struct template_kept kept = list_standing_as_template_kept(call->kept);
    return rows_program_occurrences(call->program, call->p, call->region, scope, &kept, out, error);
}

// list.rs:824-1066
bool list_list_replace(struct list_list *self, const struct rows_program *program, const struct plan *p,
                       struct core_eval_scope *scope, bool body_changed, struct u64_u64_pair *out,
                       struct trap *error) {
    enum index_error ierr = {};
    struct size_set_option earlier = {};
    struct size_set *taken = scope->reads(scope->self);
    if (taken)
        earlier = (struct size_set_option){true, TAKE(taken)};
    struct size_index *geometry = SHARE(self->index);
    struct size_index *index = geometry;
    struct list_standing kept = {self, index, 0};
    struct replace_reads seen = {};
    struct replace_occurrences_call occurrences_call = {program, p, self->site->region, &kept};
    struct occurrences found = {};
    if (!template_window_inputs_occurrences_trap_result(&self->site->context, scope, replace_record, &seen,
                                                        replace_occurrences, &occurrences_call, &found,
                                                        error))
        return false;
    uint64_t visits = kept.third;
    if (!u32_set_equal(*self->subject_props, seen.props))
        self->subject_props = BOX(seen.props);
    self->subject_enclosing = seen.enclosing;
    struct size_set *now = scope->reads(scope->self);
    if (now) {
        if (!size_set_equal(*self->subject, *now))
            self->subject = BOX(size_set_clone(*now));
        if (earlier.some)
            EACH (item, earlier.value)
                size_set_add(now, *item);
    }
    bool has_anchor = self->port.some;
    struct anchor anchor = {};
    if (has_anchor
        && !size_index_capture_anchor(index, self->offset, self->port.value.first,
                                      list_list_follow_anchor(self), &anchor, &ierr))
        return list_corrupt_fail(ierr, error);
    size_t old_len = list_list_len(self);
    // A single surviving run can grow or shrink at one end without a rebuild.
    if (found.runs.some && found.runs.value.count == 1) {
        struct size_size_size_triple run = found.runs.value.at[0];
        size_t old_start = run.first, new_start = run.second, run_len = run.third;
        size_t added = found.len > old_len ? found.len - old_len : 0;
        size_t removed = old_len > found.len ? old_len - found.len : 0;
        bool grows =
            added > 0 && run_len == old_len && old_start == 0 && (new_start == 0 || new_start == added);
        bool trims =
            removed > 0 && run_len == found.len && new_start == 0
            && ((old_start == 0 && removed <= self->suffix->count - self->staged_pop_back)
                || (old_start == removed && removed <= self->prefix->count - self->staged_pop_front));
        if (grows || trims) {
            bool front = old_start != 0 || new_start != 0;
            if (trims || body_changed || front)
                list_list_remember_rows(self, index, self->offset);
            if (has_anchor) {
                struct run_map map = {old_start, new_start, run_len};
                size_index_retarget_anchor(index, &anchor, run_map_retarget, &map);
            }
            uint64_t ran = grows ? found.keyed.count : 0;
            if (trims) {
                for (size_t row = found.len; row < old_len; row++) {
                    size_index_pop(index, front);
                    if (!front)
                        measured_reads_forget(&self->measured_reads, row);
                }
                struct template_keyed_list **buf = front ? &self->prefix : &self->suffix;
                size_t *popped = front ? &self->staged_pop_front : &self->staged_pop_back;
                *popped += removed;
                size_t rem = (*buf)->count - *popped;
                if (state_compact_after_trim((*buf)->room, rem)) {
                    struct template_keyed_list kept_rows = COPY(SUBLIST(**buf, 0, rem));
                    *buf = BOX(kept_rows);
                    *popped = 0;
                }
                if (!size_index_compact_after_trim(index, &ierr))
                    return list_corrupt_fail(ierr, error);
            } else if (front) {
                EACH_BACK (pair, found.keyed) {
                    if (!size_index_push_front(index, pair->second.identity, &ierr))
                        return list_corrupt_fail(ierr, error);
                    PUSH(&self->staged_prefix, pair->second);
                }
                self->start_armed = true;
            } else {
                EACH (pair, found.keyed) {
                    if (!size_index_push_back(index, pair->second.identity, &ierr))
                        return list_corrupt_fail(ierr, error);
                    PUSH(&self->staged_suffix, pair->second);
                }
                self->edge_armed = true;
            }
            // Front edits shift every surviving position and its measured reads.
            if (body_changed
                || (front
                    && (program->positions
                        || !directory_directory_size_set_shared_is_empty(&self->measured_reads.rows)))) {
                if (!list_list_invalidate(self, index, &ierr))
                    return list_corrupt_fail(ierr, error);
            } else if (run_len > 0) {
                size_t ats[] = {0, run_len - 1};
                for (size_t k = 0; k < 2; k++) {
                    size_t at = ats[k];
                    if (list_list_changed_edge(self, (struct size_size_pair){old_start + at, old_len},
                                               (struct size_size_pair){new_start + at, found.len})) {
                        struct slice identity = list_list_row(self, new_start + at)->identity;
                        if (!list_list_invalidate_row(self, index, identity, &ierr))
                            return list_corrupt_fail(ierr, error);
                    }
                }
            }
            if (has_anchor) {
                struct run_map map = {old_start, new_start, run_len};
                struct placement_restored restored = {};
                if (!list_list_restore_edit(self, index, self->offset, self->port.value.first, &anchor,
                                            run_map_resolve, &map, &restored, &ierr))
                    return list_corrupt_fail(ierr, error);
                list_list_apply_anchor(self, restored);
            }
            *out = (struct u64_u64_pair){ran, visits};
            return true;
        }
    }
    // The keys and their order stand: the index holds them already, and only a row
    // whose key ran can hold another item.
    bool stands = found.len == old_len && !found.runs.some;
    if (stands) {
        EACH (pair, found.keyed)
            if (!slice_equal(pair->second.identity, list_list_row(self, pair->first)->identity)) {
                stands = false;
                break;
            }
    }
    if (stands) {
        if (body_changed || found.keyed.count)
            list_list_remember_rows(self, index, self->offset);
        if (found.len == 0) {
            self->start_armed = true;
            self->edge_armed = true;
        }
        if (body_changed) {
            if (!list_list_invalidate(self, index, &ierr))
                return list_corrupt_fail(ierr, error);
        } else {
            EACH (pair, found.keyed) {
                if (!core_eval_equivalent(&list_list_row(self, pair->first)->item, &pair->second.item)) {
                    measured_reads_forget(&self->measured_reads, pair->first);
                    if (!list_list_invalidate_row(self, index, pair->second.identity, &ierr))
                        return list_corrupt_fail(ierr, error);
                }
            }
        }
        if (has_anchor) {
            struct placement_restored restored = {};
            if (!list_list_restore_edit(self, index, self->offset, self->port.value.first, &anchor,
                                        index_some, nullptr, &restored, &ierr))
                return list_corrupt_fail(ierr, error);
            list_list_apply_anchor(self, restored);
        }
        uint64_t ran = found.keyed.count;
        self->fresh = found.keyed;
        *out = (struct u64_u64_pair){ran, visits};
        return true;
    }
    // Fill gaps between fresh keys from the surviving runs. Without a
    // reorder every retained item stands at its original index.
    struct template_keyed_list items = {};
    uint32_t next_keyed = 0;
    size_t next_run = 0;
    while (items.count < found.len) {
        size_t at = items.count;
        if (next_keyed < found.keyed.count && found.keyed.at[next_keyed].first == at) {
            PUSH(&items, found.keyed.at[next_keyed].second);
            next_keyed++;
            continue;
        }
        size_t start, end;
        if (found.runs.some) {
            if (next_run >= found.runs.value.count)
                UNREACHABLE("missing retained run");
            struct size_size_size_triple run = found.runs.value.at[next_run++];
            if (run.second != at)
                UNREACHABLE("retained run at its place");
            start = run.first;
            end = run.first + run.third;
        } else {
            start = at;
            end = next_keyed < found.keyed.count ? found.keyed.at[next_keyed].first : found.len;
        }
        visits += end - start;
        for (size_t i = start; i < end; i++)
            PUSH(&items, template_keyed_clone(list_list_row(self, i)));
    }
    list_list_remember_rows(self, index, self->offset);
    struct slice_list keys = {};
    EACH (item, items)
        PUSH(&keys, item->identity);
    struct replace_summary summary = {};
    if (!size_index_replace_key_strs(index, keys, has_anchor ? &anchor : nullptr, &summary, &ierr))
        return list_corrupt_fail(ierr, error);
    size_t survived = summary.survived;
    struct size_option old_last = {};
    if (old_len > 0)
        old_last = size_index_position(index, list_list_row(self, old_len - 1)->identity);
    self->start_armed |= items.count == 0 || summary.start_paged;
    self->edge_armed |=
        items.count == 0 || (old_last.some && (old_last.value + 1 < items.count || items.count > old_len));
    bool prefix_same = survived == old_len;
    for (size_t i = 0; prefix_same && i < old_len; i++)
        prefix_same = slice_equal(list_list_row(self, i)->identity, items.at[i].identity);
    if (body_changed
        || (!prefix_same && !directory_directory_size_set_shared_is_empty(&self->measured_reads.rows))) {
        if (!list_list_invalidate(self, index, &ierr))
            return list_corrupt_fail(ierr, error);
    } else if (survived == 0) {
        zeroes_take(self->zeroes);
    } else if (summary.survived_measured.count) {
        EACH (pair, summary.survived_measured) {
            const struct template_keyed *old = list_list_row(self, pair->first);
            if (list_list_changed_edge(self, (struct size_size_pair){pair->first, old_len},
                                       (struct size_size_pair){pair->second, items.count})
                || !core_eval_equivalent(&old->item, &items.at[pair->second].item)) {
                if (!list_list_invalidate_row(self, index, old->identity, &ierr))
                    return list_corrupt_fail(ierr, error);
                if (prefix_same)
                    measured_reads_forget(&self->measured_reads, pair->first);
            }
        }
    }
    if (has_anchor) {
        bool moved = false;
        struct slice_set_option pending = TAKE(&self->pending_reorder_drop);
        if (pending.some) {
            struct slice_set rows = pending.value;
            for (size_t i = 0; !moved && i < old_len; i++) {
                struct slice key = list_list_row(self, i)->identity;
                if (slice_set_remove(&rows, key)) {
                    struct size_option at = size_index_position(index, key);
                    moved = !at.some || at.value != i;
                }
            }
            if (!moved) {
                EACH (key, rows)
                    if (size_index_position(index, *key).some) {
                        moved = true;
                        break;
                    }
            }
        }
        if (moved) {
            self->placement.shown = (struct slice_f64_bool_triple_list_option){};
            self->placement.moves = false;
            double low = -size_index_leading(index);
            double high = size_index_max_offset(index, self->port.value.first);
            if (self->offset < low)
                self->offset = low;
            else if (self->offset > high)
                self->offset = high;
        } else {
            struct restore_position where = {self, index};
            struct placement_restored restored = {};
            if (!list_list_restore_edit(self, index, self->offset, self->port.value.first, &anchor,
                                        restore_position_at, &where, &restored, &ierr))
                return list_corrupt_fail(ierr, error);
            list_list_apply_anchor(self, restored);
        }
    }
    uint64_t keys_count = items.count;
    bool duplicates = false;
    EACH (item, items)
        if (slice_starts(item->identity, TEXT("d"))) {
            duplicates = true;
            break;
        }
    self->duplicates = duplicates;
    self->items = BOX(items);
    self->prefix = BOX((struct template_keyed_list){});
    self->suffix = BOX((struct template_keyed_list){});
    self->staged_prefix = (struct template_keyed_list){};
    self->staged_suffix = (struct template_keyed_list){};
    self->staged_pop_front = 0;
    self->staged_pop_back = 0;
    *out = (struct u64_u64_pair){keys_count, visits};
    return true;
}
