// layout/api/src/lines.rs
#include "../layout-block/layout-block.h"

static struct size_option lines_cmp_slice_line_atomic(struct line_atomic_list a, struct line_atomic_list b,
                                                      size_t start, size_t *left);
static struct size_option lines_cmp_slice_line_glyph(struct line_glyph_list a, struct line_glyph_list b,
                                                     size_t start, size_t *left);
static struct size_option lines_cmp_slice_line_text_range(struct line_text_range_list a,
                                                          struct line_text_range_list b, size_t start,
                                                          size_t *left);

// The writes of the Rust `Hash` impls of the layout types, in the order of their fields.
static void hash_size_range(struct default_hasher *h, struct size_range r) {
    default_hasher_write_usize(h, r.start);
    default_hasher_write_usize(h, r.end);
}

static void hash_layout_unit(struct default_hasher *h, struct layout_unit u) {
    default_hasher_write_i32(h, u.value);
}

static void hash_layout_point(struct default_hasher *h, struct layout_point p) {
    hash_layout_unit(h, p.x);
    hash_layout_unit(h, p.y);
}

static void hash_layout_rect(struct default_hasher *h, struct layout_rect r) {
    hash_layout_unit(h, r.x);
    hash_layout_unit(h, r.y);
    hash_layout_unit(h, r.width);
    hash_layout_unit(h, r.height);
}

// `[LayoutUnit; 2]` writes its length, then each element.
static void hash_inline_extent(struct default_hasher *h, struct layout_unit_x2 extent) {
    default_hasher_write_usize(h, 2);
    for (size_t i = 0; i < 2; i++)
        hash_layout_unit(h, extent.at[i]);
}

// `Option<T>` writes its variant as an `isize`, then the value of `Some`.
static void hash_selection_extension(struct default_hasher *h,
                                     const struct line_selection_extension_option *option) {
    default_hasher_write_usize(h, option->some);
    if (!option->some)
        return;
    hash_size_range(h, option->value.source);
    hash_layout_unit(h, option->value.advance);
}

// A glyph writes its six words in three pairs, then its position, then its source.
static void hash_line_glyph(struct default_hasher *h, const struct line_glyph *glyph) {
    struct u32_x6 words = line_glyph_words(glyph);
    uint32_t x = (uint32_t)glyph->position.x.value, y = (uint32_t)glyph->position.y.value;
    default_hasher_write_u64(h, ((uint64_t)words.at[0] << 32) | words.at[1]);
    default_hasher_write_u64(h, ((uint64_t)words.at[2] << 32) | words.at[3]);
    default_hasher_write_u64(h, ((uint64_t)words.at[4] << 32) | words.at[5]);
    default_hasher_write_u64(h, ((uint64_t)x << 32) | y);
    hash_size_range(h, glyph->source);
}

static void hash_line_text_range(struct default_hasher *h, const struct line_text_range *range) {
    default_hasher_write_u32(h, range->character);
    hash_size_range(h, range->source);
    hash_layout_point(h, range->position);
    hash_layout_unit(h, range->width);
}

static void hash_line_atomic(struct default_hasher *h, const struct line_atomic *atomic) {
    default_hasher_write_u32(h, atomic->node.index);
    default_hasher_write_u32(h, atomic->node.generation);
    hash_size_range(h, atomic->source);
    hash_layout_rect(h, atomic->bounds);
}

// The fields of a record that come before its text ranges.
static void hash_line_record_fields(struct default_hasher *h, const struct line_record *record) {
    default_hasher_write_usize(h, record->glyphs.count);
    hash_size_range(h, record->bytes);
    hash_size_range(h, record->source);
    hash_layout_point(h, record->origin);
    hash_layout_unit(h, record->height);
    hash_layout_unit(h, record->baseline);
    hash_layout_unit(h, record->used);
    default_hasher_write_u8(h, record->forced);
    default_hasher_write_usize(h, record->text_ranges.count);
}

static bool selection_extensions_equal(const struct line_selection_extension_option *a,
                                       const struct line_selection_extension_option *b) {
    if (!a->some || !b->some)
        return a->some == b->some;
    return line_selection_extension_equal(&a->value, &b->value);
}

// The fields of `PartialEq for LineRecord` that are not lists, and the lengths of its lists.
static bool line_record_fields_equal(const struct line_record *a, const struct line_record *b) {
    return size_range_equal(a->bytes, b->bytes) && size_range_equal(a->source, b->source)
           && layout_point_equal(a->origin, b->origin) && a->height.value == b->height.value
           && a->baseline.value == b->baseline.value && a->used.value == b->used.value
           && a->forced == b->forced
           && selection_extensions_equal(&a->selection_extension, &b->selection_extension)
           && a->inline_extent.at[0].value == b->inline_extent.at[0].value
           && a->inline_extent.at[1].value == b->inline_extent.at[1].value
           && a->glyphs.count == b->glyphs.count && a->text_ranges.count == b->text_ranges.count
           && a->atomics.count == b->atomics.count;
}

// The first entry of the set with this hash and an id of at least `first`: the set is sorted by hash, then id.
static bool lines_first_at_hash(struct u64_lines_id_pair_set set, uint64_t hash, uint32_t first,
                                struct lines_id *id) {
    size_t lo = 0, hi = set.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        const struct u64_lines_id_pair *at = &set.at[mid];
        bool before = at->first < hash || (at->first == hash && at->second.value < first);
        if (before)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo == set.count || set.at[lo].first != hash)
        return false;
    *id = set.at[lo].second;
    return true;
}

// The entry of a new list, made when the lookup finds no equal list.
struct lines_entry_fresh {
    struct line_record_list records;
    uint64_t hash;
};

static struct lines_entry lines_entry_fresh_make(void *context) {
    struct lines_entry_fresh *fresh = context;
    return (struct lines_entry){BOX(fresh->records), fresh->hash, 1};
}

// lines.rs:132-139
void lines_hash_add_glyphs(struct lines_hash *self, const struct line_record *record, size_t *left) {
    size_t available = record->glyphs.count - self->glyphs;
    size_t n = available < *left ? available : *left;
    for (size_t i = self->glyphs; i < self->glyphs + n; i++)
        hash_line_glyph(&self->hasher, &record->glyphs.at[i]);
    self->glyphs += n;
    *left -= n;
}

// lines.rs:144-184
bool lines_hash_add_part(struct lines_hash *self, const struct line_record *record, size_t *left) {
    lines_hash_add_glyphs(self, record, left);
    if (self->glyphs < record->glyphs.count)
        return false;
    size_t ranges = record->text_ranges.count, atomics = record->atomics.count;
    size_t parts = ranges + atomics + 2;
    while (self->rest < parts && *left > 0) {
        struct default_hasher *h = &self->hasher;
        if (self->rest == 0) {
            hash_line_record_fields(h, record);
        } else if (self->rest < ranges + 1) {
            hash_line_text_range(h, &record->text_ranges.at[self->rest - 1]);
        } else if (self->rest == ranges + 1) {
            hash_selection_extension(h, &record->selection_extension);
            hash_inline_extent(h, record->inline_extent);
            default_hasher_write_usize(h, atomics);
        } else {
            hash_line_atomic(h, &record->atomics.at[self->rest - ranges - 2]);
        }
        self->rest++;
        (*left)--;
    }
    if (self->rest < parts)
        return false;
    self->lines++;
    self->glyphs = 0;
    self->rest = 0;
    return true;
}

// lines.rs:186-188
size_t lines_hash_lines(const struct lines_hash *self) {
    return self->lines;
}

// lines.rs:190-192
bool lines_hash_is_empty(const struct lines_hash *self) {
    return self->lines == 0 && self->glyphs == 0 && self->rest == 0;
}

// lines.rs:193-197
uint64_t lines_hash_finish(const struct lines_hash *self) {
    struct default_hasher hasher = self->hasher;
    default_hasher_write_usize(&hasher, self->lines);
    // DefaultHasher::finish
    return hasher.value ^ (hasher.value >> 32);
}

// lines.rs:216-219
struct line_intern line_intern_new(struct line_record_list records, const struct lines_hash *hash) {
    return line_intern_with(records, lines_hash_finish(hash), nullptr);
}

// lines.rs:228-239
struct line_intern line_intern_with(struct line_record_list records, uint64_t hash,
                                    struct lines_hash *hashing) {
    return (struct line_intern){
        .records = {true, records},
        .hash = hash,
        .hashing = hashing,
    };
}

// lines.rs:243-248
bool line_intern_began_in(struct line_intern *self, struct fragment_storage *arena) {
    if (!self->within)
        self->within = arena;
    return self->within == arena;
}

// lines.rs:252-265
bool line_intern_hash(struct line_intern *self, size_t *left) {
    struct lines_hash *hash = self->hashing;
    if (!hash)
        return true;
    if (!self->records.some)
        UNREACHABLE("finished line lookup");
    struct line_record_list records = self->records.value;
    while (lines_hash_lines(hash) < records.count) {
        if (!lines_hash_add_part(hash, &records.at[lines_hash_lines(hash)], left))
            return false;
    }
    self->hash = lines_hash_finish(hash);
    self->hashing = nullptr;
    return true;
}

// lines.rs:269-271
struct line_record_list_option line_intern_into_records(struct line_intern self) {
    return self.records;
}

// lines.rs:272-274
struct line_record_list_option line_intern_take_records(struct line_intern *self) {
    return TAKE(&self->records);
}

// lines.rs:276-320
struct bool_option line_intern_own_compare(struct line_intern *self, struct line_record_list other,
                                           size_t *left) {
    if (!self->records.some)
        UNREACHABLE("finished line lookup");
    struct line_record_list records = self->records.value;
    if (other.count != records.count)
        return (struct bool_option){true, false};
    while (self->line < records.count && *left > 0) {
        const struct line_record *a = &records.at[self->line], *b = &other.at[self->line];
        size_t glyph_end = a->glyphs.count;
        size_t range_end = glyph_end + a->text_ranges.count;
        size_t last = range_end + a->atomics.count;
        size_t i = self->field;
        struct size_option step;
        if (i == 0) {
            *left -= 1;
            step = line_record_fields_equal(a, b) ? (struct size_option){true, 1} : (struct size_option){};
        } else if (i <= glyph_end) {
            step = lines_cmp_slice_line_glyph(a->glyphs, b->glyphs, i - 1, left);
        } else if (i <= range_end) {
            step = lines_cmp_slice_line_text_range(a->text_ranges, b->text_ranges, i - glyph_end - 1, left);
        } else {
            step = lines_cmp_slice_line_atomic(a->atomics, b->atomics, i - range_end - 1, left);
        }
        if (!step.some)
            return (struct bool_option){true, false};
        size_t count = step.value;
        if (i + count > last) {
            self->line++;
            self->field = 0;
        } else {
            self->field = i + count;
        }
    }
    if (self->line == records.count)
        return (struct bool_option){true, true};
    return (struct bool_option){};
}

// lines.rs:324-333
static struct size_option lines_cmp_slice_line_atomic(struct line_atomic_list a, struct line_atomic_list b,
                                                      size_t start, size_t *left) {
    size_t n = a.count - start;
    if (n > *left)
        n = *left;
    for (size_t k = 0; k < n; k++) {
        if (!line_atomic_equal(&a.at[start + k], &b.at[start + k])) {
            *left -= k + 1;
            return (struct size_option){};
        }
    }
    *left -= n;
    return (struct size_option){true, n};
}

// lines.rs:324-333
static struct size_option lines_cmp_slice_line_glyph(struct line_glyph_list a, struct line_glyph_list b,
                                                     size_t start, size_t *left) {
    size_t n = a.count - start;
    if (n > *left)
        n = *left;
    for (size_t k = 0; k < n; k++) {
        if (!line_glyph_equal(&a.at[start + k], &b.at[start + k])) {
            *left -= k + 1;
            return (struct size_option){};
        }
    }
    *left -= n;
    return (struct size_option){true, n};
}

// lines.rs:324-333
static struct size_option lines_cmp_slice_line_text_range(struct line_text_range_list a,
                                                          struct line_text_range_list b, size_t start,
                                                          size_t *left) {
    size_t n = a.count - start;
    if (n > *left)
        n = *left;
    for (size_t k = 0; k < n; k++) {
        if (!line_text_range_equal(&a.at[start + k], &b.at[start + k])) {
            *left -= k + 1;
            return (struct size_option){};
        }
    }
    *left -= n;
    return (struct size_option){true, n};
}

// lines.rs:338-343
void line_intern_drop(struct line_intern *self) {
    struct line_record_list_option records = TAKE(&self->records);
    if (records.some && self->within) {
        struct fragment_arena arena = {self->within};
        fragment_arena_retire_values_line_record(&arena, records.value);
    }
}

// lines.rs:370-372
unsigned __int128 lines_id_slot(struct lines_id self) {
    return self.value;
}

// lines.rs:377-422
struct lines_id_option interned_lines_poll(struct interned_lines *self, struct line_intern *lookup,
                                           struct job_budget *budget) {
    if (!job_budget_charge(budget, 1))
        return (struct lines_id_option){};
    size_t left = 256;
    if (!line_intern_hash(lookup, &left))
        return (struct lines_id_option){};
    while (left > 0) {
        if (!lookup->candidate.some) {
            left--;
            uint32_t first = lookup->after.some ? lookup->after.value.value + 1 : 0;
            uint64_t hash = lookup->hash;
            struct lines_id found;
            if (!lines_first_at_hash(self->by_hash, hash, first, &found)) {
                struct lines_id id = {self->next};
                if (self->next == UINT32_MAX)
                    UNREACHABLE("line table exhausted");
                self->next++;
                struct line_record_list_option taken = TAKE(&lookup->records);
                if (!taken.some)
                    UNREACHABLE("finished line lookup");
                u64_lines_id_pair_set_add(&self->by_hash, (struct u64_lines_id_pair){hash, id});
                struct lines_entry_fresh fresh = {taken.value, hash};
                layout_pages_pages_lines_entry_get_or_insert_with(&self->values, lines_id_slot(id),
                                                                  lines_entry_fresh_make, &fresh);
                return (struct lines_id_option){true, id};
            }
            lookup->after = (struct lines_id_option){true, found};
            lookup->candidate = (struct lines_id_option){true, found};
            lookup->line = 0;
            lookup->field = 0;
        }
        struct lines_id id = lookup->candidate.value;
        struct lines_entry *entry = layout_pages_pages_lines_entry_get_mut(&self->values, lines_id_slot(id));
        if (entry) {
            struct bool_option same = line_intern_own_compare(lookup, *entry->records, &left);
            if (!same.some)
                break;
            if (same.value) {
                entry->references++;
                return (struct lines_id_option){true, id};
            }
        }
        lookup->candidate = (struct lines_id_option){};
    }
    return (struct lines_id_option){};
}

// lines.rs:423-427
struct line_record_list *interned_lines_records(struct interned_lines *self, uint32_t id) {
    const struct lines_entry *entry =
        layout_pages_pages_lines_entry_get(&self->values, lines_id_slot((struct lines_id){id}));
    return entry ? SHARE(entry->records) : nullptr;
}

// lines.rs:428-433
void interned_lines_retain(struct interned_lines *self, uint32_t id) {
    struct lines_entry *entry =
        layout_pages_pages_lines_entry_get_mut(&self->values, lines_id_slot((struct lines_id){id}));
    if (!entry)
        UNREACHABLE("unknown lines");
    entry->references++;
}

// lines.rs:434-446
struct fragment_steps *interned_lines_release(struct interned_lines *self, uint32_t id) {
    struct lines_id key = {id};
    struct lines_entry *entry = layout_pages_pages_lines_entry_get_mut(&self->values, lines_id_slot(key));
    if (!entry)
        UNREACHABLE("unknown lines");
    entry->references--;
    if (entry->references != 0)
        return nullptr;
    u64_lines_id_pair_set_remove(&self->by_hash, (struct u64_lines_id_pair){entry->hash, key});
    struct lines_entry_option removed =
        layout_pages_pages_lines_entry_remove(&self->values, lines_id_slot(key));
    if (!removed.some)
        return nullptr;
    // A reader that still holds the list frees it.
    struct line_record_list *records = removed.value.records;
    if (is_shared(records))
        return nullptr;
    return fragment_steps_of_line_record(*records);
}

// lines.rs:463-470
struct prepared_core_shared_option inline_cache_slot_with_if_present(
    const struct inline_cache_slot *self,
    struct prepared_core *(*f)(void *context, struct prepared_core_cache *), void *context) {
    struct inline_cache_table *table = self->value;
    if (!table)
        return (struct prepared_core_shared_option){};
    struct any value = table->as_any_mut(table->self);
    if (value.kind != ANY_PREPARED_CORE_CACHE)
        return (struct prepared_core_shared_option){};
    return (struct prepared_core_shared_option){true, f(context, value.at)};
}

// lines.rs:472-484
struct prepared_core_shared_list inline_cache_slot_with_or_init(
    const struct inline_cache_slot *self, struct prepared_core_cache (*init)(void *context),
    void *init_context, struct prepared_core_shared_list (*f)(void *context, struct prepared_core_cache *),
    void *f_context) {
    struct inline_cache_table *table = self->value;
    if (!table) {
        struct prepared_core_cache *cache = BOX(init(init_context));
        table = BOX(prepared_core_cache_as_inline_cache_table(cache));
        // The step borrows this slot through a shared view of the job's mutable RefCell.
        ((struct inline_cache_slot *)self)->value = table;
    }
    struct any value = table->as_any_mut(table->self);
    if (value.kind != ANY_PREPARED_CORE_CACHE)
        UNREACHABLE("mismatched inline cache table type");
    return f(f_context, value.at);
}
