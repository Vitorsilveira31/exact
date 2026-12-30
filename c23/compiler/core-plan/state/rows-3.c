// engine/core-plan/src/state/rows.rs
#include "../core-plan.h"

LIST(rows_find_queue, struct slot_id_slot_id_pair);

// rows.rs:1189-1212
bool core_plan_rows_rows_charged(const struct core_plan_rows_rows *self, struct rows_patch *patch,
                                 struct slice_rows_kept_pair_list inserted, struct rows_failure *error) {
    size_t gone = 0, fresh = 0;
    EACH (entry, patch->kept) {
        const struct rows_kept *old = core_plan_rows_rows_get(self, entry->first);
        if (old)
            gone += old->bytes;
        if (entry->second.some)
            fresh += entry->second.value.bytes;
    }
    EACH (entry, inserted)
        fresh += entry->second.bytes;
    EACH (nested, patch->nested) {
        size_t at = core_plan_rows_rows_position(self, nested->first);
        gone += self->kept.at[at].nested.at[nested->second].rows.bytes;
        fresh += nested->third.bytes;
    }
    if (gone > self->bytes) {
        *error = rows_failure_from_core_fault((struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW});
        return false;
    }
    size_t kept = self->bytes - gone, total;
    if (__builtin_add_overflow(kept, fresh, &total)) {
        *error = rows_failure_from_core_fault((struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW});
        return false;
    }
    if (total > self->limit) {
        *error = rows_failure_from_trap(
            trap_at((struct trap){.kind = TRAP_VALUE_TOO_LARGE, .value_too_large = {.pc = 0}},
                    (struct read_site){.kind = READ_SITE_REGION, .region = self->region}));
        return false;
    }
    patch->bytes = total;
    return true;
}

// rows.rs:1275-1282
void rows_nested_placed(const struct core_turn *turn, struct slot_id parent, struct slot_id_list slots,
                        struct nested_list *nested) {
    EACH (n, *nested) {
        n->parent = rows_find(turn, parent, slots, n->node);
        if (n->parent.some)
            core_plan_rows_rows_placed(&n->rows, turn, n->parent.value);
    }
}

// rows.rs:1285-1305
struct slot_id_option rows_find(const struct core_turn *turn, struct slot_id parent,
                                struct slot_id_list slots, struct slice path) {
    struct rows_find_queue queue = {};
    EACH (id, slots)
        PUSH(&queue, {parent, *id});
    while (queue.count) {
        struct slot_id_slot_id_pair top = *POP(&queue);
        const struct keyed_collection *collection = core_turn_collection(turn, top.first);
        const struct keyed_row *row = collection ? keyed_collection_row(collection, top.second) : nullptr;
        const struct keyed_scalar *key = row ? keyed_row_key(row, 0) : nullptr;
        if (!key || key->kind != KEYED_SCALAR_UTF8)
            continue;
        if (slice_equal(key->utf8, path))
            return (struct slot_id_option){true, top.second};
        if (slice_starts(path, key->utf8)) {
            const struct keyed_collection *children = core_turn_collection(turn, top.second);
            if (children) {
                struct slot_id_list kids = keyed_collection_iter(children);
                EACH (child, kids)
                    PUSH(&queue, {top.second, *child});
            }
        }
    }
    return (struct slot_id_option){};
}

// rows.rs:1308-1313
void rows_collect_dropped(const struct rows_patch *patch, struct slot_id_list *out) {
    EXTEND(out, patch->dropped);
    EACH (nested, patch->nested)
        rows_collect_dropped(&nested->third, out);
}

// rows.rs:1315-1323
bool rows_same_fields(struct properties_field_plan_value_option_pair_list old,
                      struct properties_field_plan_value_option_pair_list new) {
    if (old.count != new.count)
        return false;
    for (uint32_t i = 0; i < old.count; i++) {
        const struct properties_field_plan_value_option_pair *a = &old.at[i], *b = &new.at[i];
        if (!properties_field_equal(a->first, b->first))
            return false;
        bool same = (a->second.some && b->second.some)
                        ? core_eval_equivalent(&a->second.value, &b->second.value)
                        : (!a->second.some && !b->second.some);
        if (!same)
            return false;
    }
    return true;
}

// rows.rs:1327-1336
void rows_subtree(const struct core_turn *turn, struct slot_id id, struct slot_id_list *out) {
    size_t at = out->count;
    PUSH(out, id);
    while (at < out->count) {
        const struct keyed_collection *c = core_turn_collection(turn, out->at[at]);
        if (c)
            EXTEND(out, keyed_collection_iter(c));
        at++;
    }
}

// rows.rs:1354-1357
const struct plan_value *rows_compared(struct recurring *kept, const struct rows_kept *old) {
    recurring_visit(kept);
    return &old->item;
}
