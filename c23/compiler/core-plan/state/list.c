// engine/core-plan/src/state/list.rs
#include "../core-plan.h"
#include "list/selection.h"

// list.rs:143-146
void measured_reads_settle(struct measured_reads *self) {
    self->toggled = (struct size_list){};
    self->reset = false;
}

// list.rs:148-169
void measured_reads_record(struct measured_reads *self, size_t row, struct size_set reads) {
    const struct size_set *same = directory_directory_size_set_shared_get(&self->rows, (uint64_t)row);
    if (same && size_set_equal(*same, reads))
        return;
    measured_reads_forget(self, row);
    if (!reads.count)
        return;
    // A report visits the window in order. Neighbors often read the same cells.
    struct size_set *shared;
    struct size_set *neighbor =
        directory_directory_size_set_shared_get(&self->rows, (uint64_t)(row > 0 ? row - 1 : 0));
    if (neighbor && size_set_equal(*neighbor, reads))
        shared = SHARE(neighbor);
    else
        shared = BOX(size_set_clone(reads));
    directory_directory_size_set_shared_put(&self->rows, (uint64_t)row, shared);
    EACH (cell, reads) {
        struct size_option seen = directory_directory_size_get(&self->cells, (uint64_t)*cell);
        size_t count = seen.some ? seen.value : 0;
        directory_directory_size_put(&self->cells, (uint64_t)*cell, count + 1);
        if (count == 0)
            PUSH(&self->toggled, *cell);
    }
}

// list.rs:171-184
void measured_reads_forget(struct measured_reads *self, size_t row) {
    struct size_set *old = directory_directory_size_set_shared_get(&self->rows, (uint64_t)row);
    if (!old)
        return;
    struct size_set *reads = SHARE(old);
    directory_directory_size_set_shared_remove(&self->rows, (uint64_t)row);
    EACH (cell, *reads) {
        size_t *count = directory_directory_size_get_mut(&self->cells, (uint64_t)*cell);
        if (!count)
            UNREACHABLE("measured reader");
        *count -= 1;
        if (*count == 0) {
            directory_directory_size_remove(&self->cells, (uint64_t)*cell);
            PUSH(&self->toggled, *cell);
        }
    }
}

// list.rs:199-201
void zeroes_arm(struct zeroes *self) {
    if (!self->undo.some)
        self->undo = (struct slice_bool_pair_list_option){.some = true};
}

// list.rs:202-204
void zeroes_disarm(struct zeroes *self) {
    self->undo = (struct slice_bool_pair_list_option){};
}

// list.rs:205-213
void zeroes_rollback(struct zeroes *self) {
    struct slice_bool_pair_list_option undo = TAKE(&self->undo);
    if (!undo.some)
        return;
    EACH_BACK (pair, undo.value) {
        if (pair->second)
            slice_set_add(&self->keys, pair->first);
        else
            slice_set_remove(&self->keys, pair->first);
    }
}

// list.rs:214-216
bool zeroes_contains(const struct zeroes *self, struct slice key) {
    return slice_set_has(self->keys, key);
}

// list.rs:217-223
void zeroes_insert(struct zeroes *self, struct slice key) {
    if (slice_set_add(&self->keys, key) && self->undo.some)
        PUSH(&self->undo.value, ((struct slice_bool_pair){key, false}));
}

// list.rs:224-230
void zeroes_remove(struct zeroes *self, struct slice key) {
    if (slice_set_remove(&self->keys, key) && self->undo.some)
        PUSH(&self->undo.value, ((struct slice_bool_pair){key, true}));
}

// list.rs:232-238
struct slice_list zeroes_take(struct zeroes *self) {
    struct slice_set taken = TAKE(&self->keys);
    struct slice_list keys = {};
    EACH (key, taken)
        PUSH(&keys, *key);
    if (self->undo.some)
        EACH (key, keys)
            PUSH(&self->undo.value, ((struct slice_bool_pair){*key, true}));
    return keys;
}

// list.rs:245-249
struct index_turn index_turn_arm(struct list_list *list) {
    size_index_arm(list->index);
    zeroes_arm(list->zeroes);
    return (struct index_turn){SHARE(list->index), SHARE(list->zeroes)};
}

// list.rs:252-255
void index_turn_drop(struct index_turn *self) {
    size_index_rollback(self->first);
    zeroes_rollback(self->second);
}

// list.rs:289-297
struct tabs_facts_ref_list realized_panel_facts(const struct realized *self, struct list_list *old) {
    struct tabs_facts_ref_list out = {};
    EACH (child, self->children) {
        if (child->third.some) {
            if (child->third.value.facts.panels)
                PUSH(&out, child->third.value.facts.panels);
        } else if (child->second.some) {
            const struct list_mounted *prior = &old->mounted->at[child->second.value];
            if (prior->facts->panels)
                PUSH(&out, prior->facts->panels);
        }
    }
    return out;
}

static void add_rows_rendered(void *context, struct table_counters *count) {
    count->rows_rendered += *(const uint64_t *)context;
}

// list.rs:299-309
void realized_count_superseded(const struct realized *self, const struct table_work_table_work *work) {
    uint64_t rows = 0;
    EACH (child, self->children) {
        if (child->first.kind == CORE_PLAN_LIST_CHILD_ROW && child->third.some)
            rows++;
    }
    table_work_table_work_count(work, add_rows_rendered, &rows);
}

// list.rs:313-318
struct tabs_facts_ref_list list_list_panel_facts(struct list_list *self) {
    struct tabs_facts_ref_list out = {};
    EACH (m, *self->mounted) {
        if (m->facts->panels)
            PUSH(&out, m->facts->panels);
    }
    return out;
}

// list.rs:320-322
struct slice list_list_node_path(struct list_list *self) {
    return self->site->node;
}

static void add_place_work(void *context, struct table_counters *count) {
    const struct u64_u64_pair *work = context;
    count->keys_compared += work->first;
    count->rows_visited += work->second;
}

// list.rs:334-354
bool prepared_list_realize(struct prepared_list *self, struct list_list *old,
                           const struct rows_program *program, const struct plan *p,
                           struct core_eval_scope *scope, struct size_set changed,
                           const struct instances_instances_plan_value *previous,
                           struct slice_u32_plan_value_map_map writes, size_t limit, struct realized *out,
                           struct trap *error) {
    for (;;) {
        struct core_plan_list_child_list window = {};
        TRY(list_list_children(&self->next, &window, error));
        bool enclosing = self->enclosing_changed;
        struct realized realized = {};
        TRY(list_list_realize(&self->next, window, old, program, p, scope, changed, previous, writes,
                              enclosing, limit, &realized, error));
        bool follow;
        enum index_error index_error;
        if (!prepared_list_follow_section(self, old, &realized, &follow, &index_error)) {
            *error = list_corrupt(index_error);
            return false;
        }
        if (!follow) {
            *out = realized;
            return true;
        }
    }
}

// list.rs:356-381
bool prepared_list_place(struct prepared_list self, struct realized realized, struct list_list *old,
                         const struct rows_program *program, struct core_turn *turn, struct slot_id parent,
                         const struct instances_instances_plan_value *previous, struct list_patch *out,
                         struct rows_failure *error) {
    table_work_table_work_count(core_turn_table_work(turn), add_place_work, &self.work);
    // A returning key can bring a measurement from a different wrapper.
    if (!self.next.remeasure) {
        bool stale = false;
        EACH (child, realized.children) {
            if (child->first.kind == CORE_PLAN_LIST_CHILD_ROW && !child->second.some
                && size_index_stale_height(self.next.index, child->first.row).some) {
                stale = true;
                break;
            }
        }
        self.next.remeasure = stale;
    }
    struct list_patch patch = {};
    if (!list_list_place(self.next, old, program, turn, parent, previous, realized, &patch, error)) {
        // Rust drops `self`, and with it the IndexTurn, when `place` refuses.
        if (self.index_turn.some)
            index_turn_drop(&self.index_turn.value);
        return false;
    }
    patch.index_turn = self.index_turn;
    *out = patch;
    return true;
}

// list.rs:384-386
struct trap list_corrupt(enum index_error arg0) {
    (void)arg0;
    return (struct trap){.kind = TRAP_MALFORMED};
}

// list.rs:387-389
struct list_list *list(struct any value) {
    return (struct list_list *)value.at;
}

// list.rs:390-392
struct list_list *list_mut(struct any value) {
    return (struct list_list *)value.at;
}

// list.rs:393-396
bool list_below(struct slice parent, struct slice path) {
    struct slice tail;
    if (!slice_strip_prefix(path, parent, &tail))
        return false;
    return slice_starts(tail, TEXT("/"));
}

// list.rs:398-409
struct region_links list_select(const struct plan *p, uint32_t parent, struct region_links link) {
    if (lists_enabled(p, parent) && link.kept.some)
        link.kept.value.fns = &LIST_FNS;
    return link;
}

// list.rs:410-458
// The closures of `FNS`. Its `describe` entry exists only with debug assertions, which are off.

static bool list_fns_whole(const struct rows_program *program, const struct plan *p, uint32_t region,
                           struct core_eval_scope *scope,
                           const struct instances_instances_plan_value *previous,
                           struct slice_u32_plan_value_map_map writes,
                           struct instances_instances_plan_value *live,
                           struct core_tree_node_plan_value_list_any_pair *out, struct trap *error) {
    struct sole_site *site = BOX(sole_site_root(region));
    struct core_tree_node_plan_value_list_list_list_pair built = {};
    TRY(list_list_new(site, program, p, scope, previous, writes, live, MAX_STRING, &built, error));
    out->first = built.first;
    out->second = (struct any){BOX(built.second), ANY_LIST_LIST};
    return true;
}

static void list_fns_placed(struct any stored, const struct core_turn *turn, struct slot_id parent) {
    list_list_prime(list_mut(stored), turn, parent);
}

static bool list_fns_turn(struct any stored, const struct rows_program *program, const struct plan *p,
                          struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope,
                          struct size_set changed, const struct instances_instances_plan_value *previous,
                          struct slice_u32_plan_value_map_map writes, struct any *out,
                          struct rows_failure *error) {
    struct list_patch patch = {};
    TRY(list_list_stage(list(stored), program, p, turn, parent, scope, changed, previous, writes, &patch,
                        error));
    *out = (struct any){BOX(patch), ANY_LIST_PATCH};
    return true;
}

static void list_fns_install(struct any stored, struct any patch, struct instances_instances_plan_value *live,
                             struct siblings_subscriptions_plan_value *unused) {
    (void)unused;
    list_patch_install(*(struct list_patch *)patch.at, list_mut(stored), live);
}

static const struct instances_instances_plan_value *list_fns_staged(struct any patch) {
    return patch.kind == ANY_LIST_PATCH ? &((struct list_patch *)patch.at)->live : nullptr;
}

static bool list_fns_reads_any(struct any stored, struct size_set cells) {
    return list_list_reads_any(list(stored), cells);
}

const struct fns LIST_FNS = {
    .around = false,
    .whole = list_fns_whole,
    .placed = list_fns_placed,
    .turn = list_fns_turn,
    .install = list_fns_install,
    .staged = list_fns_staged,
    .reads_any = list_fns_reads_any,
};

// list.rs:460-469
void list_patch_install(struct list_patch self, struct list_list *target,
                        struct instances_instances_plan_value *live) {
    if (self.index_turn.some) {
        struct index_turn armed = self.index_turn.value;
        size_index_disarm(armed.first);
        zeroes_disarm(armed.second);
        index_turn_drop(&armed);
    }
    *live = self.live;
    *target = self.list;
    list_list_fold(target);
    measured_reads_settle(&target->measured_reads);
}

// list.rs:476-479
void list_standing_visit(struct list_standing *self) {
    (void)self;
}

// list.rs:483-486
struct slice_option list_standing_identity(struct list_standing *self, size_t index,
                                           const struct plan_value *key) {
    const struct template_keyed *row = list_list_get_row(self->first, index);
    if (!row || !core_eval_equivalent(&row->key, key))
        return (struct slice_option){};
    return (struct slice_option){true, row->identity};
}

// list.rs:487-491
struct size_option list_standing_stands(struct list_standing *self, size_t index,
                                        const struct plan_value *item) {
    const struct template_keyed *row = list_list_get_row(self->first, index);
    if (!row)
        return (struct size_option){};
    list_standing_visit(self);
    if (!row->own || !core_eval_same(&row->item, item))
        return (struct size_option){};
    return (struct size_option){true, row->bytes};
}

// list.rs:492-495
struct slice list_standing_at(struct list_standing *self, size_t index) {
    list_standing_visit(self);
    return list_list_row(self->first, index)->identity;
}

// list.rs:496-498
struct size_option list_standing_unique_len(struct list_standing *self, bool arg1) {
    (void)arg1;
    if (self->first->duplicates)
        return (struct size_option){};
    return (struct size_option){true, list_list_len(self->first)};
}

// list.rs:499-501
struct size_option list_standing_identity_index(struct list_standing *self, struct slice id) {
    return size_index_position(self->second, id);
}

// list.rs:505-514
void list_list_prime(struct list_list *self, const struct core_turn *turn, struct slot_id parent) {
    list_list_placed(self, turn, parent);
    struct generations_walk walk = {};
    OWN(&self->mounts, generations_mounts_clone(self->mounts));
    struct generations_mounts *mounts = self->mounts;
    EACH (m, *self->mounted) {
        if (!m->slot.some)
            UNREACHABLE("mounted row without a slot");
        EACH (id, generations_walk_subtree(&walk, turn, m->slot.value))
            slot_id_u32_map_put(&mounts->live, *id, 1);
    }
}

// list.rs:516-626
bool list_list_new(struct sole_site *site, const struct rows_program *program, const struct plan *p,
                   struct core_eval_scope *scope, const struct instances_instances_plan_value *previous,
                   struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live,
                   size_t limit, struct core_tree_node_plan_value_list_list_list_pair *out,
                   struct trap *error) {
    if (!p->regions.at[site->region].parent.some) {
        *error = (struct trap){.kind = TRAP_MALFORMED};
        return false;
    }
    uint32_t parent = p->regions.at[site->region].parent.value;
    struct lists_options options = {};
    struct slice refusal = {};
    if (!lists_options_read(p, parent, ADMISSION_HOST_CURRENT,
                            (struct follow){.kind = FOLLOW_MOUNT, .mount = program->bodies}, &options,
                            &refusal)) {
        *error = (struct trap){.kind = TRAP_MALFORMED};
        return false;
    }
    struct size_index index = {};
    enum index_error index_error;
    if (!size_index_new(options.estimate, &index, &index_error)) {
        *error = list_corrupt(index_error);
        return false;
    }
    struct core_plan_placement_placement placement = core_plan_placement_placement_new(&options);
    struct list_list list = {
        .site = site,
        .options = options,
        .section_space = cells_section_spacing(program->program, parent),
#if !EXACT_CORE_PRODUCT
        .keep_initial_page = false,
#endif
        .items = BOX((struct template_keyed_list){}),
        .prefix = BOX((struct template_keyed_list){}),
        .suffix = BOX((struct template_keyed_list){}),
        .fresh = {},
        .staged_prefix = {},
        .staged_suffix = {},
        .staged_pop_front = 0,
        .staged_pop_back = 0,
        .duplicates = false,
        .index = BOX(index),
        .sections = sections_new(p, parent),
        .subject = BOX((struct size_set){}),
        .subject_props = BOX((struct u32_set){}),
        .subject_enclosing = false,
        .row_enclosing = false,
        .body_reads = BOX((struct size_set){}),
        .measured_reads = measured_reads_default(),
        .bytes = 0,
        .zeroes = BOX((struct zeroes){}),
        .mounted = BOX((struct list_mounted_list){}),
        .port = {},
        .offset = 0,
        .quiet_origin = {},
        .observed_offset = 0,
        .anchor_shift = 0,
        .placement = placement,
        .start_armed = true,
        .edge_armed = true,
        .remeasure = false,
        .mounts = BOX((struct generations_mounts){}),
        .pending_reorder_drop = {},
        .opening_reserve = {},
        .jump_buffer = {},
        .lead_mult = {.at = {1.0, 1.0}},
        .nearby_images = {},
        .retain_rows = false,
        .passed = {},
    };
#if EXACT_IOS && CORE_PLAN_LIST_SELECTION
    TRY(list_list_read_editing(&list, p, scope, error));
#endif
    if (!list_list_read_follow(&list, p, scope, error))
        return false;
    struct u64_u64_pair replaced = {};
    if (!list_list_replace(&list, program, p, scope, false, &replaced, error))
        return false;
    list_list_fold(&list);
    struct core_plan_list_child_list window = {};
    if (!list_list_children(&list, &window, error))
        return false;
    struct core_tree_node_plan_value_list nodes = {};
    struct list_mounted_list mounted = {};
#if CORE_PLAN_LIST_SELECTION
    struct size_set_option initial = {};
#endif
    EACH (child, window) {
        size_t left = limit > list.bytes ? limit - list.bytes : 0;
        struct rendered_child r = {};
        if (!list_list_render(&list, *child, program, p, scope, previous, writes, live, left,
#if CORE_PLAN_LIST_SELECTION
                              &initial,
#endif
                              &r, error))
            return false;
        OWN(&list.body_reads, size_set_clone(*list.body_reads));
        struct size_set reads = row_facts_reads(&r.facts);
        EACH (cell, reads)
            size_set_add(list.body_reads, *cell);
        size_t bytes = 0;
        if (!list_list_charge_row(&list, list.bytes, r.facts.bytes, limit, &bytes, error))
            return false;
        list.bytes = bytes;
        if (child->kind == CORE_PLAN_LIST_CHILD_ROW)
            list_list_take_section(&list, child->row, r.section);
        PUSH(&nodes, r.node);
        struct list_mounted row = {.child = *child, .slot = {}, .facts = BOX(r.facts)};
        PUSH(&mounted, row);
    }
    list.mounted = BOX(mounted);
    out->first = nodes;
    out->second = list;
    return true;
}
