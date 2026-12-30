// scene/src/sides.rs
#include "scene.h"

static bool sides_text_slice(struct u8_list utf8, struct slice_option validated, uint32_t offset,
                             uint32_t count, struct slice *out, struct slice *error);
static bool sides_feed_rows(const struct side *side, struct scene_revision *r, const struct side_map *rows,
                            struct slice *error);
static bool sides_checked_text(const struct side *side, const void *row, struct u8_list utf8,
                               struct slice_option validated, struct slice *out, struct slice *error);

// sides.rs:8-13
bool sides_range_u32(struct u32_list table, uint32_t offset, uint32_t count, struct u32_list *out,
                     struct slice *error) {
    uint64_t end = (uint64_t)offset + count;
    if (end > table.count) {
        *error = TEXT("a record points outside its revision's arena; republish whole");
        return false;
    }
    *out = SUBLIST(table, offset, end);
    return true;
}

// sides.rs:8-13
bool sides_range_u8(struct u8_list table, uint32_t offset, uint32_t count, struct u8_list *out,
                    struct slice *error) {
    uint64_t end = (uint64_t)offset + count;
    if (end > table.count) {
        *error = TEXT("a record points outside its revision's arena; republish whole");
        return false;
    }
    *out = SUBLIST(table, offset, end);
    return true;
}

// sides.rs:16-33
static bool sides_text_slice(struct u8_list utf8, struct slice_option validated, uint32_t offset,
                             uint32_t count, struct slice *out, struct slice *error) {
    struct u8_list bytes;
    TRY(sides_range_u8(utf8, offset, count, &bytes, error));
    if (!bytes.count) {
        *out = (struct slice){};
        return true;
    }
    // Unreferenced bytes may be invalid. In that case validate only the slice.
    uint32_t end = offset + bytes.count;
    if (validated.some) {
        struct slice whole = validated.value;
        if (end > whole.length || !slice_is_boundary(whole, offset) || !slice_is_boundary(whole, end)) {
            *error = TEXT("a string is not UTF-8");
            return false;
        }
        *out = slice_range(whole, offset, end);
        return true;
    }
    struct slice text = {(const char *)bytes.at, bytes.count};
    if (!text_is_utf8(text)) {
        *error = TEXT("a string is not UTF-8");
        return false;
    }
    *out = text;
    return true;
}

// sides.rs:46-51
struct slice sides_texts_at(struct sides_texts self, struct u32_u32_pair arg1) {
    if (arg1.second == 0 || !self.utf8.count)
        return (struct slice){};
    struct slice text, error;
    if (!sides_text_slice(self.utf8, self.validated, arg1.first, arg1.second, &text, &error))
        UNREACHABLE("validated text");
    return text;
}

// sides.rs:54-59
void *sides_texts_pair(const struct side *side, struct sides_texts self, const void *row) {
    char *pair = allocate(side->entry);
    struct slice text = {};
    if (side->has_text)
        text = sides_texts_at(self, side_text(side, row));
    *(uint64_t *)pair = side_key(side, row);
    memcpy(pair + side->row_at, row, side->size);
    side_set_text(side, pair + side->row_at, (struct u32_u32_pair){});
    *(struct slice *)(pair + side->text_at) = text;
    return pair;
}

// sides.rs:62-70
void sides_texts_put(const struct side *side, struct sides_texts self, struct side_map *held,
                     const struct side_rows *rows) {
    // The last of several rows with one key stays: side_insert replaces the entry.
    EACH_ROW(row, side, *rows) {
        const char *pair = sides_texts_pair(side, self, row);
        side_insert(side, held, side_key(side, row), pair + side->row_at,
                    *(const struct slice *)(pair + side->text_at));
    }
}

// sides.rs:116-122
struct u32_u32_pair_list sides_runs_as_slice(const struct sides_runs *self) {
    switch (self->kind) {
    case SIDES_RUNS_EMPTY:
        return (struct u32_u32_pair_list){};
    case SIDES_RUNS_SINGLE:
        return LIST_AT(struct u32_u32_pair_list, self->single.at);
    case SIDES_RUNS_MANY:
        return self->many;
    }
    UNREACHABLE("sides runs kind");
}

// sides.rs:124-140
struct sides_runs sides_runs_from_sorted(struct u32_list ids) {
    if (!ids.count)
        return (struct sides_runs){};
    struct sides_runs runs = {};
    uint32_t start = ids.at[0], prev = ids.at[0];
    for (uint32_t i = 1; i < ids.count; i++) {
        uint32_t id = ids.at[i];
        // A u64 sum keeps `prev + 1` from wrapping at UINT32_MAX.
        if ((uint64_t)id > (uint64_t)prev + 1) {
            sides_runs_push(&runs, (struct u32_u32_pair){start, prev});
            start = id;
        }
        prev = id;
    }
    sides_runs_push(&runs, (struct u32_u32_pair){start, prev});
    return runs;
}

// sides.rs:142-150
struct sides_runs sides_runs_from_removals(struct removal_list removals) {
    struct u32_list ids = {};
    EACH (removed, removals)
        PUSH(&ids, (uint32_t)removed->key);
    bool sorted = true;
    for (uint32_t i = 1; i < ids.count && sorted; i++)
        sorted = ids.at[i - 1] <= ids.at[i];
    if (!sorted)
        SORT(&ids, u32_order);
    return sides_runs_from_sorted(ids);
}

// sides.rs:152-158
void sides_runs_push(struct sides_runs *self, struct u32_u32_pair run) {
    switch (self->kind) {
    case SIDES_RUNS_EMPTY:
        self->kind = SIDES_RUNS_SINGLE;
        self->single.at[0] = run;
        return;
    case SIDES_RUNS_SINGLE:
        self->kind = SIDES_RUNS_MANY;
        self->many = LIST_OF(struct u32_u32_pair_list, self->single.at[0], run);
        return;
    case SIDES_RUNS_MANY:
        PUSH(&self->many, run);
        return;
    }
}

// sides.rs:169-194
struct gone_set gone_set_from_sorted(struct u32_list sorted) {
    if (!sorted.count)
        return (struct gone_set){.sorted = sorted};
    struct sides_runs runs = sides_runs_from_sorted(sorted);
    struct u32_u32_pair_list pieces = sides_runs_as_slice(&runs);
    struct u64_list bits = {};
    if (pieces.count > 1) {
        uint32_t min = pieces.at[0].first, max = pieces.at[pieces.count - 1].second;
        uint32_t span = max - min;
        // Keep the bitset no larger than the id vector for sparse removals.
        if (span <= 65536 && (uint64_t)span < (uint64_t)sorted.count * 32) {
            uint32_t words = (span >> 6) + 1;
            bits.at = allocate(words * sizeof *bits.at);
            bits.count = bits.room = words;
            for (uint32_t i = 0; i < sorted.count; i++) {
                uint32_t off = sorted.at[i] - min;
                bits.at[off >> 6] |= 1ull << (off & 63);
            }
        }
    }
    return (struct gone_set){sorted, runs, bits};
}

// sides.rs:197-199
bool gone_set_is_empty(const struct gone_set *self) {
    return !self->sorted.count;
}

// sides.rs:202-204
size_t gone_set_len(const struct gone_set *self) {
    return self->sorted.count;
}

#if EXACT_CHUNKED_ROWS
// sides.rs:208-210
struct u32_u32_pair_list gone_set_runs(const struct gone_set *self) {
    return sides_runs_as_slice(&self->runs);
}
#endif

// sides.rs:213-215
struct u32_list gone_set_iter(const struct gone_set *self) {
    return self->sorted;
}

// sides.rs:218-236
bool gone_set_contains(const struct gone_set *self, uint32_t node) {
    struct u32_u32_pair_list runs = sides_runs_as_slice(&self->runs);
    if (!runs.count)
        return false;
    uint32_t first = runs.at[0].first, last = runs.at[runs.count - 1].second;
    if (node < first || node > last)
        return false;
    if (runs.count == 1)
        return true;
    if (self->bits.count) {
        uint32_t off = node - first;
        return (self->bits.at[off >> 6] & (1ull << (off & 63))) != 0;
    }
    return sorted_find(self->sorted.at, self->sorted.count, sizeof *self->sorted.at, &node, u32_order)
           != NONE;
}

// sides.rs:240-245
bool sides_in_runs_cursor(struct u32_u32_pair_list runs, size_t *idx, uint64_t key) {
    while (*idx < runs.count && (uint64_t)runs.at[*idx].second < key)
        (*idx)++;
    return *idx < runs.count && key >= (uint64_t)runs.at[*idx].first;
}

// sides.rs:248-257
bool sides_push_side_row(const struct side *side, struct scene_revision *r, const void *row,
                         struct slice text, uint64_t table_bit, struct slice *error) {
    r->header.tables |= table_bit;
    char copy[side->size];
    memcpy(copy, row, side->size);
    if (side->has_text || text.length) {
        uint32_t offset, count;
        TRY(scene_len32(r->utf8.count, &offset, error));
        TRY(scene_len32(text.length, &count, error));
        side_set_text(side, copy, (struct u32_u32_pair){offset, count});
        struct u8_list bytes = {(uint8_t *)text.at, text.length, text.length};
        EXTEND(&r->utf8, bytes);
    }
    side_push(side, side_rows(side, r), copy);
    return true;
}

#if EXACT_CHUNKED_ROWS
// sides.rs:334-336
static bool sides_feed_rows(const struct side *side, struct scene_revision *r, const struct side_map *rows,
                            struct slice *error) {
    // Rows of a table that holds nothing yet, pushed in key order.
    uint64_t bit = scene_header_table_bit(side->table);
    for (uint32_t i = 0; i < rows->count; i++)
        TRY(sides_push_side_row(side, r, side_entry_row(side, rows, i), *side_entry_text(side, rows, i), bit,
                                error));
    return true;
}
#endif

// sides.rs:362-367
void sides_feed_side(const struct side *side, struct sides_feed *self) {
    const struct side_map *rows = side_of(side, self->second);
    if (!rows->count || !self->third.ok)
        return;
    struct slice error;
    if (!sides_feed_rows(side, self->first, rows, &error))
        self->third = (struct unit_slice_result){.ok = false, .error = error};
}

// sides.rs:370-383
static bool sides_checked_text(const struct side *side, const void *row, struct u8_list utf8,
                               struct slice_option validated, struct slice *out, struct slice *error) {
    if (side->validate && !side->validate(row, error))
        return false;
    if (!side->has_text) {
        *out = (struct slice){};
        return true;
    }
    struct u32_u32_pair at = side_text(side, row);
    struct slice text;
    TRY(sides_text_slice(utf8, validated, at.first, at.second, &text, error));
    if (side->validate_text && !side->validate_text(row, text, error))
        return false;
    *out = text;
    return true;
}

// sides.rs:435-437
bool sides_accepts_side(enum scene_table table) {
    // The text root is off, so every table is accepted.
    (void)table;
    return true;
}

// sides.rs:440-489
void validate_sides_side(const struct side *side, struct validate_sides *self) {
    struct side_rows *rows = side_rows(side, self->revision);
    if (!rows->count)
        return;
    if (!sides_accepts_side((enum scene_table)side->table)) {
        self->result = (struct unit_slice_result){
            .ok = false, .error = TEXT("unexpected side table for a fixed text root")};
        return;
    }
    self->present_mask |= scene_header_table_bit(side->table);
    struct u8_list utf8 = self->revision->utf8;
    struct slice_option utf8_str = self->utf8_str;

    bool has_prev = false, sorted = true;
    uint64_t prev_key = 0;
    struct unit_slice_result saved_err = self->result;
    struct slice text, error;
    EACH_ROW(row, side, *rows) {
        if (!sides_checked_text(side, row, utf8, utf8_str, &text, &error)) {
            self->result = (struct unit_slice_result){.ok = false, .error = error};
            continue;
        }
        uint64_t key = side_key(side, row);
        if (has_prev) {
            if (key == prev_key) {
                self->result = (struct unit_slice_result){
                    .ok = false, .error = sides_duplicate((enum scene_table)side->table, key)};
                continue;
            }
            if (key < prev_key) {
                sorted = false;
                break;
            }
        }
        has_prev = true;
        prev_key = key;
    }
    if (sorted)
        return;
    // Unsorted rows only occur in synthetic inputs; replay with an ordered set so
    // duplicate detection and last-error precedence match `Decode` exactly.
    self->result = saved_err;
    struct u64_set seen = {};
    EACH_ROW(row, side, *rows) {
        if (!sides_checked_text(side, row, utf8, utf8_str, &text, &error)) {
            self->result = (struct unit_slice_result){.ok = false, .error = error};
            continue;
        }
        uint64_t key = side_key(side, row);
        if (!u64_set_add(&seen, key))
            self->result = (struct unit_slice_result){
                .ok = false, .error = sides_duplicate((enum scene_table)side->table, key)};
    }
}

// sides.rs:493-495
struct slice sides_duplicate(enum scene_table table, uint64_t key) {
    return format("{} {} has two rows", scene_table_name(table), key);
}

// sides.rs:500-510
bool sides_decode_nodes(const struct scene_revision *r, struct u32_list_scene_item_list_pair *out,
                        struct slice *error) {
    struct u32_list roots;
    TRY(sides_range_u32(r->children, 0, r->header.roots, &roots, error));
    out->first = COPY(roots);
    out->second = (struct scene_item_list){};
    EACH (n, r->nodes) {
        struct u32_list span;
        TRY(sides_range_u32(r->children, n->children_offset, n->children_count, &span, error));
        struct scene_item item = {};
        item.node = *n;
        item.node.children_offset = 0;
        item.node.children_count = 0;
        if (span.count)
            item.children = COPY(span);
        PUSH(&out->second, item);
    }
    return true;
}

// sides.rs:520-531
bool sides_validate_sides(const struct scene_revision *r,
                          struct u64_u64_scene_entry_slice_pair_map_slice_option_triple *out,
                          struct slice *error) {
    struct slice bytes = {(const char *)r->utf8.at, r->utf8.count};
    struct slice_option utf8_str =
        text_is_utf8(bytes) ? (struct slice_option){true, bytes} : (struct slice_option){};
    struct validate_sides check = {.revision = r, .utf8_str = utf8_str, .result = {.ok = true}};
    EACH_SIDE(side)
    validate_sides_side(side, &check);
    if (!check.result.ok) {
        *error = check.result.error;
        return false;
    }
    const struct side *entry = nullptr;
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_ENTRY)
            entry = side;
    }
    out->first = check.present_mask;
    out->second = (struct u64_scene_entry_slice_pair_map){};
    out->third = utf8_str;
    sides_texts_put(entry, (struct sides_texts){}, (struct side_map *)&out->second, side_rows(entry, r));
    return true;
}
