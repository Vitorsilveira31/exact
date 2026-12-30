// engine/core-plan/src/state/list/invalidation.rs
#include "../../core-plan.h"

// The values of a component prop, or of a frame's value, are the same when the evaluator
// says so, or when both are the same text.
static bool invalidation_same_value(void *context, const struct plan_value *a, const struct plan_value *b) {
    (void)context;
    return core_eval_same(a, b)
           || (a->kind == PLAN_VALUE_STR && b->kind == PLAN_VALUE_STR && slice_equal(a->str, b->str));
}

// Whether a frame of the enclosing call changed.
static bool invalidation_frame_moved(const struct enclosing *a, const struct enclosing *b) {
    if (a->index.some != b->index.some || (a->index.some && a->index.value != b->index.value))
        return true;
    if (a->value.some != b->value.some)
        return true;
    return a->value.some && !core_eval_same(&a->value.value, &b->value.value);
}

static bool invalidation_frames_moved(struct enclosing_list a, struct enclosing_list b) {
    if (a.count != b.count)
        return true;
    for (uint32_t i = 0; i < a.count; i++)
        if (invalidation_frame_moved(&a.at[i], &b.at[i]))
            return true;
    return false;
}

static bool invalidation_sets_disjoint(struct size_set a, struct size_set b) {
    EACH (item, a)
        if (size_set_has(b, *item))
            return false;
    return true;
}

// Forgets the section whose key is the identity in the context.
static bool invalidation_identity_is(void *context, struct slice key) {
    return slice_equal(key, *(const struct slice *)context);
}

static bool invalidation_forget_all(void *context, struct slice key) {
    (void)context;
    (void)key;
    return true;
}

// invalidation.rs:12-14
bool enclosing_change_refreshes_rows(enum enclosing_change self) {
    return self == ENCLOSING_CHANGE_MEMBERSHIP || self == ENCLOSING_CHANGE_ROWS;
}

// invalidation.rs:18-33
bool list_list_enclosing_reads(struct list_list *self, struct size_list reads,
                               struct slice_u32_plan_value_map_map writes) {
    EACH (slot, reads) {
        struct slice_plan_value_ref_pair_option owner =
            instances_context_plan_value_owner_slot(&self->site->context, (uint32_t)*slot);
        if (!owner.some)
            continue;
        struct u32_plan_value_map *slots = slice_u32_plan_value_map_map_get(writes, owner.value.first);
        if (slots && u32_plan_value_map_has(*slots, (uint32_t)*slot))
            return true;
    }
    return false;
}

// invalidation.rs:35-70
enum enclosing_change list_list_enclosing_change(struct list_list *self, const struct plan *p,
                                                 const struct sole_site *site) {
    bool moved = invalidation_frames_moved(site->frames, self->site->frames);
    if (moved && self->subject_enclosing)
        return ENCLOSING_CHANGE_MEMBERSHIP;
    // Formatting can rebuild equal text on every parent render.
    const struct instances_context_plan_value *old = &self->site->context;
    const struct instances_context_plan_value *next = &site->context;
    bool props_changed =
        p->component_defs.count != 0
        && !instances_context_plan_value_same_component_props(old, next, invalidation_same_value, nullptr);
    EACH (id, *self->subject_props) {
        const struct plan_value *a = instances_context_plan_value_component_prop(old, *id);
        const struct plan_value *b = instances_context_plan_value_component_prop(next, *id);
        if (a && b && invalidation_same_value(nullptr, a, b))
            continue;
        // A lazy argument records its own cells. Its other inputs are
        // the enclosing item and the values captured by outer calls.
        if (!a && !b && ((!props_changed && !moved) || sole_site_literal_argument(self->site, p, *id)))
            continue;
        return ENCLOSING_CHANGE_MEMBERSHIP;
    }
    if (props_changed || (moved && self->row_enclosing))
        return ENCLOSING_CHANGE_ROWS;
    if (moved)
        return ENCLOSING_CHANGE_CONTEXT;
    return ENCLOSING_CHANGE_SAME;
}

// Invalidate only the mounted rows that read a changed cell when a strict subset
// of mounted rows depend on `changed` and no offscreen measured row reads `changed`
// (e.g. a streaming tail message or inline widget cell), avoiding O(N) whole-index
// invalidation (`LLP 1210.000` D6.3, S1).
// invalidation.rs:76-130
bool list_list_invalidate_for_changes(struct list_list *self, struct list_list *old, struct size_index *index,
                                      struct size_set changed, enum index_error *error) {
    size_t mounted_rows = 0;
    struct size_list dirty_indices = {};
    EACH (m, *old->mounted) {
        if (m->child.kind == CORE_PLAN_LIST_CHILD_ROW) {
            mounted_rows++;
            if (!invalidation_sets_disjoint(row_facts_reads(m->facts), changed))
                PUSH(&dirty_indices, m->child.row);
        }
    }
    bool offscreen_depends = false;
    EACH (cell, changed) {
        struct size_option total_option =
            directory_directory_size_get(&old->measured_reads.cells, (uint64_t)*cell);
        size_t total = total_option.some ? total_option.value : 0;
        if (total == 0)
            continue;
        size_t mounted_measured = 0;
        EACH (m, *old->mounted) {
            if (m->child.kind != CORE_PLAN_LIST_CHILD_ROW)
                continue;
            const struct size_set *reads =
                directory_directory_size_set_shared_get(&old->measured_reads.rows, (uint64_t)m->child.row);
            if (reads && size_set_has(*reads, *cell))
                mounted_measured++;
        }
        if (total > mounted_measured) {
            offscreen_depends = true;
            break;
        }
    }
    if (mounted_rows > 1 && !offscreen_depends && dirty_indices.count != 0
        && dirty_indices.count < mounted_rows) {
        EACH (i, dirty_indices) {
            measured_reads_forget(&self->measured_reads, *i);
            struct slice id = list_list_row(old, *i)->identity;
            TRY(list_list_invalidate_row(self, index, id, error));
            sections_forget(&self->sections, invalidation_identity_is, &id);
        }
        return true;
    }
    return list_list_invalidate(self, index, error);
}

// invalidation.rs:132-138
bool list_list_invalidate_row(struct list_list *self, struct size_index *index, struct slice id,
                              enum index_error *error) {
    if (zeroes_contains(self->zeroes, id)) {
        zeroes_remove(self->zeroes, id);
        TRY(size_index_restore_estimate(index, id, error));
    }
    struct measurement_token token;
    return size_index_invalidate_row(index, id, &token, error);
}

// invalidation.rs:140-155
bool list_list_invalidate(struct list_list *self, struct size_index *index, enum index_error *error) {
    struct measured_reads reads = measured_reads_default();
    reads.reset = true;
    self->measured_reads = reads;
    struct slice_list keys = zeroes_take(self->zeroes);
    EACH (key, keys) {
        TRY(size_index_restore_estimate(index, *key, error));
    }
    sections_forget(&self->sections, invalidation_forget_all, nullptr);
    return size_index_invalidate_all(index, error);
}
