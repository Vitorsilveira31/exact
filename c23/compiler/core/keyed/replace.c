// engine/core/src/keyed/replace.rs
#include "../core.h"

static struct slice_option replace_text_key(struct keyed_scalar_list fields, size_t key);

// The changed pairs of an update, in display order.
struct replace_change {
    size_t index;
    struct slot_id id;
};
LIST(replace_change_list, struct replace_change);
LIST(replace_old_entry_list, struct old_entry);

static bool keyed_replace_fault(struct core_fault *error, enum core_fault_kind kind) {
    *error = (struct core_fault){.kind = kind};
    return false;
}

static void keyed_replace_add_keys(void *context, struct table_counters *counts) {
    counts->keys_compared += *(const uint64_t *)context;
}

static void keyed_replace_count_keys(struct core_turn *self, uint64_t keys) {
    table_work_table_work_count(core_turn_table_work(self), keyed_replace_add_keys, &keys);
}

// replace.rs:3-8
static struct slice_option replace_text_key(struct keyed_scalar_list fields, size_t key) {
    if (key < fields.count && fields.at[key].kind == KEYED_SCALAR_UTF8)
        return (struct slice_option){true, fields.at[key].utf8};
    return (struct slice_option){};
}

// The held key must be text equal to the wanted key, or the pair has no match (None). Equal keys
// then decide by their fields.
static struct bool_option keyed_replace_compare(void *context, const struct keyed_row *held,
                                                struct keyed_scalar_list wanted, size_t key) {
    (void)context;
    const struct keyed_scalar *held_key = keyed_row_key(held, key);
    if (!held_key || held_key->kind != KEYED_SCALAR_UTF8)
        return (struct bool_option){};
    struct slice_option wanted_key = replace_text_key(wanted, key);
    if (!wanted_key.some || !slice_equal(held_key->utf8, wanted_key.value))
        return (struct bool_option){};
    return (struct bool_option){true, keyed_row_equals_fields(held, wanted)};
}

static struct keyed_scalar_list keyed_replace_take(void *context, struct keyed_scalar_list *fields) {
    (void)context;
    return TAKE(fields);
}

// replace.rs:21-37
bool core_turn_replace_keyed(struct core_turn *self, struct slot_id parent,
                             struct keyed_scalar_list_list rows, struct core_fault *error) {
    bool matched = false;
    TRY(core_turn_update_matching_keyed_scalar_list(self, parent, &rows, keyed_replace_compare, nullptr,
                                                    keyed_replace_take, nullptr, &matched, error));
    if (matched)
        return true;
    return core_turn_replace_order(self, parent, rows, error);
}

// replace.rs:41-77
bool core_turn_update_matching_core_tree_node_plan_value(
    struct core_turn *self, struct slot_id parent, struct core_tree_node_plan_value_list *rows,
    struct bool_option (*compare)(void *context, const struct keyed_row *,
                                  const struct core_tree_node_plan_value *, size_t),
    void *compare_context,
    struct keyed_scalar_list (*take)(void *context, struct core_tree_node_plan_value *), void *take_context,
    bool *out, struct core_fault *error) {
    const struct keyed_collection *current = core_turn_collection(self, parent);
    if (!current)
        return keyed_replace_fault(error, CORE_FAULT_INVALID_PLAN);
    if (counted_order_tree_len(keyed_collection_order(current)) != rows->count) {
        *out = false;
        return true;
    }
    struct slot_id_list ids = keyed_collection_iter(current);
    struct replace_change_list changed = {};
    // Compare each pair once. A different key (None) needs order reconciliation.
    // Delay taking fields until every key agrees so the fallback sees all rows.
    // Two keys per pair, then the fields of each matching pair.
    for (uint32_t index = 0; index < ids.count && index < rows->count; index++) {
        struct slot_id id = ids.at[index];
        const struct keyed_row *held = keyed_collection_row(current, id);
        if (!held)
            return keyed_replace_fault(error, CORE_FAULT_STALE_BASE);
        keyed_replace_count_keys(self, 2);
        struct bool_option equal =
            compare(compare_context, held, &rows->at[index], current->schema.key_field);
        if (!equal.some) {
            *out = false;
            return true;
        }
        keyed_replace_count_keys(self, 1);
        if (!equal.value)
            PUSH(&changed, ((struct replace_change){index, id}));
    }
    if (changed.count) {
        struct keyed_edit_list edits = {};
        EACH (change, changed) {
            struct core_tree_node_plan_value *row = &rows->at[change->index];
            struct keyed_scalar_list fields = take(take_context, row);
            PUSH(&edits, ((struct keyed_edit){.kind = KEYED_EDIT_UPDATE,
                                              .update = {.id = change->id, .fields = fields}}));
        }
        struct receipt_base base = keyed_collection_base(current);
        TRY(core_turn_apply_keyed(self, (struct keyed_receipt){base, edits}, error));
    }
    *out = true;
    return true;
}

// replace.rs:41-77
bool core_turn_update_matching_keyed_scalar_list(
    struct core_turn *self, struct slot_id parent, struct keyed_scalar_list_list *rows,
    struct bool_option (*compare)(void *context, const struct keyed_row *, struct keyed_scalar_list, size_t),
    void *compare_context, struct keyed_scalar_list (*take)(void *context, struct keyed_scalar_list *),
    void *take_context, bool *out, struct core_fault *error) {
    const struct keyed_collection *current = core_turn_collection(self, parent);
    if (!current)
        return keyed_replace_fault(error, CORE_FAULT_INVALID_PLAN);
    if (counted_order_tree_len(keyed_collection_order(current)) != rows->count) {
        *out = false;
        return true;
    }
    struct slot_id_list ids = keyed_collection_iter(current);
    struct replace_change_list changed = {};
    // Compare each pair once. A different key (None) needs order reconciliation.
    // Delay taking fields until every key agrees so the fallback sees all rows.
    // Two keys per pair, then the fields of each matching pair.
    for (uint32_t index = 0; index < ids.count && index < rows->count; index++) {
        struct slot_id id = ids.at[index];
        const struct keyed_row *held = keyed_collection_row(current, id);
        if (!held)
            return keyed_replace_fault(error, CORE_FAULT_STALE_BASE);
        keyed_replace_count_keys(self, 2);
        struct bool_option equal = compare(compare_context, held, rows->at[index], current->schema.key_field);
        if (!equal.some) {
            *out = false;
            return true;
        }
        keyed_replace_count_keys(self, 1);
        if (!equal.value)
            PUSH(&changed, ((struct replace_change){index, id}));
    }
    if (changed.count) {
        struct keyed_edit_list edits = {};
        EACH (change, changed) {
            struct keyed_scalar_list fields = take(take_context, &rows->at[change->index]);
            PUSH(&edits, ((struct keyed_edit){.kind = KEYED_EDIT_UPDATE,
                                              .update = {.id = change->id, .fields = fields}}));
        }
        struct receipt_base base = keyed_collection_base(current);
        TRY(core_turn_apply_keyed(self, (struct keyed_receipt){base, edits}, error));
    }
    *out = true;
    return true;
}

// replace.rs:79-85
bool core_turn_replace_order(struct core_turn *self, struct slot_id parent,
                             struct keyed_scalar_list_list rows, struct core_fault *error) {
    return core_turn_replace_sites(self, parent, rows, (struct slot_id_list_u32_list_pair_option){}, error);
}

// replace.rs:89-107
bool core_turn_populate(struct core_turn *self, struct receipt_base base, struct keyed_scalar_list_list rows,
                        struct keyed_edit_list *edits, struct slot_id_list *inserted,
                        struct core_fault *error) {
    // Insert every row into an empty collection, keeping the edit buffer for the next parent.
    if (!rows.count)
        return true;
    keyed_replace_count_keys(self, 2 * (uint64_t)rows.count);
    for (uint32_t i = 0; i < rows.count; i++)
        PUSH(edits,
             ((struct keyed_edit){.kind = KEYED_EDIT_INSERT, .insert = {.at = i, .fields = rows.at[i]}}));
    return core_turn_apply_batch(self, base, edits, inserted, (struct inline_style_option){}, error);
}

// Keys in byte order; equal keys keep their display order.
static int keyed_replace_entry_order(const void *a, const void *b) {
    const struct old_entry *x = a, *y = b;
    int by_key = slice_compare(x->key, y->key);
    if (by_key)
        return by_key;
    return (x->index > y->index) - (x->index < y->index);
}

// replace.rs:112-271
bool core_turn_replace_sites(struct core_turn *self, struct slot_id parent,
                             struct keyed_scalar_list_list rows,
                             struct slot_id_list_u32_list_pair_option selected, struct core_fault *error) {
    // Each root site has its own key prefix, so matches and moves never cross sites. A partial
    // render supplies the old slots in order and the absolute new positions for just the sites.
    const struct keyed_collection *current = core_turn_collection(self, parent);
    if (!current)
        return keyed_replace_fault(error, CORE_FAULT_INVALID_PLAN);
    size_t key_field = current->schema.key_field;
    bool all_keyed = true;
    EACH (row, rows) {
        if (!replace_text_key(*row, key_field).some) {
            all_keyed = false;
            break;
        }
    }
    if (!selected.some && counted_order_tree_is_empty(keyed_collection_order(current)) && all_keyed) {
        struct keyed_edit_list edits = {};
        return core_turn_populate(self, keyed_collection_base(current), rows, &edits, nullptr, error);
    }

    struct slot_id_list ids = selected.some ? selected.value.first : keyed_collection_iter(current);
    size_t old_count = selected.some ? ids.count : counted_order_tree_len(keyed_collection_order(current));
    struct replace_old_entry_list entries = {};
    bool sorted = true;
    for (uint32_t index = 0; index < ids.count; index++) {
        struct slot_id id = ids.at[index];
        const struct keyed_row *row = keyed_collection_row(current, id);
        if (!row)
            return keyed_replace_fault(error, CORE_FAULT_STALE_BASE);
        const struct keyed_scalar *scalar = keyed_row_key(row, key_field);
        if (!scalar || scalar->kind != KEYED_SCALAR_UTF8)
            return keyed_replace_fault(error, CORE_FAULT_TYPE_MISMATCH);
        struct slice key = scalar->utf8;
        sorted = sorted && (!entries.count || slice_compare(entries.at[entries.count - 1].key, key) <= 0);
        PUSH(&entries, ((struct old_entry){.key = key, .index = index, .id = id, .row = row, .claimed = 0}));
    }
    // Charge the held keys and both matching and placing the wanted rows.
    keyed_replace_count_keys(self, entries.count + 2 * (uint64_t)rows.count);

    if (!rows.count) {
        if (!entries.count)
            return true;
        struct keyed_edit_list edits = {};
        EACH (entry, entries)
            PUSH(&edits, ((struct keyed_edit){.kind = KEYED_EDIT_DELETE, .delete = entry->id}));
        struct receipt_base base = keyed_collection_base(current);
        return core_turn_apply_keyed(self, (struct keyed_receipt){base, edits}, error);
    }

    if (!entries.count) {
        struct keyed_edit_list edits = {};
        for (uint32_t i = 0; i < rows.count; i++) {
            if (!replace_text_key(rows.at[i], key_field).some)
                return keyed_replace_fault(error, CORE_FAULT_TYPE_MISMATCH);
            uint32_t at = selected.some ? selected.value.second.at[i] : i;
            PUSH(&edits, ((struct keyed_edit){.kind = KEYED_EDIT_INSERT,
                                              .insert = {.at = at, .fields = rows.at[i]}}));
        }
        struct receipt_base base = keyed_collection_base(current);
        return core_turn_apply_keyed(self, (struct keyed_receipt){base, edits}, error);
    }

    if (!sorted)
        SORT(&entries, keyed_replace_entry_order);
    // Each old position has one bit until its row is placed. Most sites fit on the stack.
    uint64_t inline_words[4] = {};
    size_t words = (old_count + 63) / 64;
    uint64_t *remaining = inline_words;
    if (words > 4)
        remaining = allocate(words * sizeof *remaining);

    // Match the nth requested occurrence to the nth held occurrence. No valid
    // index can reach u32::MAX because the collection length fits in a u32.
    struct u32_list matched = {};
    size_t kept = 0;
    for (uint32_t i = 0; i < rows.count; i++) {
        struct slice_option wanted = replace_text_key(rows.at[i], key_field);
        if (!wanted.some)
            return keyed_replace_fault(error, CORE_FAULT_TYPE_MISMATCH);
        struct slice key = wanted.value;
        size_t start = 0, end = entries.count;
        while (start < end) {
            size_t middle = start + (end - start) / 2;
            if (slice_compare(entries.at[middle].key, key) < 0)
                start = middle + 1;
            else
                end = middle;
        }
        uint32_t found = UINT32_MAX;
        if (start < entries.count && slice_equal(entries.at[start].key, key)) {
            size_t next = start + entries.at[start].claimed;
            if (next < entries.count && slice_equal(entries.at[next].key, key)) {
                size_t index = entries.at[next].index;
                remaining[index / 64] |= UINT64_C(1) << (index % 64);
                entries.at[start].claimed++;
                kept++;
                found = (uint32_t)next;
            }
        }
        PUSH(&matched, found);
    }
    struct keyed_edit_list edits = {};
    if (kept < old_count) {
        // Retire in display order without sorting or looking up the old rows again.
        for (uint32_t i = 0; i < ids.count; i++) {
            if (!(remaining[i / 64] & (UINT64_C(1) << (i % 64))))
                PUSH(&edits, ((struct keyed_edit){.kind = KEYED_EDIT_DELETE, .delete = ids.at[i]}));
        }
    }
    size_t word = 0;
    for (uint32_t i = 0; i < rows.count; i++) {
        uint32_t at = selected.some ? selected.value.second.at[i] : i;
        uint32_t index = matched.at[i];
        if (index < entries.count) {
            struct old_entry *entry = &entries.at[index];
            while (remaining[word] == 0)
                word++;
            size_t first = word * 64 + (size_t)__builtin_ctzll(remaining[word]);
            if (first != entry->index)
                PUSH(&edits, ((struct keyed_edit){.kind = KEYED_EDIT_MOVE,
                                                  .move = {.id = entry->id, .dest_after_removal = at}}));
            remaining[entry->index / 64] &= ~(UINT64_C(1) << (entry->index % 64));
            if (!keyed_row_equals_fields(entry->row, rows.at[i]))
                PUSH(&edits, ((struct keyed_edit){.kind = KEYED_EDIT_UPDATE,
                                                  .update = {.id = entry->id, .fields = rows.at[i]}}));
        } else {
            PUSH(&edits, ((struct keyed_edit){.kind = KEYED_EDIT_INSERT,
                                              .insert = {.at = at, .fields = rows.at[i]}}));
        }
    }
    if (!edits.count)
        return true;
    struct receipt_base base = keyed_collection_base(current);
    return core_turn_apply_keyed(self, (struct keyed_receipt){base, edits}, error);
}
