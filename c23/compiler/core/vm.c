// engine/core/src/vm.rs
#include "../core-plan/core-plan.h"

// vm.rs:7-12
bool vm_checked_divide(int64_t lhs, int64_t rhs, int64_t *out, struct core_fault *error) {
    if (rhs == 0) {
        *error = (struct core_fault){.kind = CORE_FAULT_DIV_BY_ZERO};
        return false;
    }
    if (lhs == INT64_MIN && rhs == -1) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    *out = lhs / rhs;
    return true;
}

// The `{:?}` of a `BTreeMap<String, usize>`: `{"key": 1, "other": 2}`.
static struct slice admission_counts_debug(struct slice_size_map counts) {
    struct builder b = {};
    put(&b, TEXT("{"));
    bool first = true;
    EACH (e, counts) {
        if (!first)
            put(&b, TEXT(", "));
        first = false;
        put_text_debug(&b, e->key);
        put_format(&b, ": {}", e->value);
    }
    put(&b, TEXT("}"));
    return built(&b);
}

// vm.rs:24-33
bool vm_admission_require_supported(const struct vm_admission *self, struct slice *error) {
    if (!self->missing.count)
        return true;
    *error = format("implement missing format-7 constructs: {}", admission_counts_debug(self->missing));
    return false;
}

// Adds `count` to the entry of `key`, inserting it when it is new.
static void admission_add(struct slice_size_map *counts, struct slice key, size_t count) {
    size_t *n = slice_size_map_get(*counts, key);
    if (n)
        *n += count;
    else
        vm_admission_set_count(counts, key, count);
}

// vm.rs:35-42
void vm_admission_count(struct vm_admission *self, struct slice key, size_t count, bool supported) {
    if (count > 0) {
        if (!supported)
            admission_add(&self->missing, key, count);
        admission_add(&self->used, key, count);
    }
}

// vm.rs:46-61
void vm_admission_count_str(struct vm_admission *self, struct slice key, size_t count, bool supported) {
    if (count == 0)
        return;
    if (!supported)
        admission_add(&self->missing, key, count);
    admission_add(&self->used, key, count);
}

// vm.rs:65-67
void vm_admission_set_count(struct slice_size_map *counts, struct slice key, size_t count) {
    slice_size_map_put(counts, key, count);
}

// vm.rs:78-81
size_t key_index_mix(unsigned __int128 k) {
    uint64_t x = (uint64_t)k ^ ((uint64_t)(k >> 64) * 0x9e3779b97f4a7c15ULL);
    return (size_t)((x * 0xbf58476d1ce4e5b9ULL) ^ (x >> 31));
}

// vm.rs:84-96
void key_index_grow(struct key_index *self) {
    size_t doubled = (size_t)self->slots.count * 2;
    size_t cap = doubled > 16 ? doubled : 16;
    size_t mask = cap - 1;
    struct u32_list slots = {allocate(cap * sizeof(uint32_t)), (uint32_t)cap, (uint32_t)cap};
    for (uint32_t idx = 0; idx < self->keys.count; idx++) {
        size_t pos = key_index_mix(self->keys.at[idx]) & mask;
        while (slots.at[pos])
            pos = (pos + 1) & mask;
        slots.at[pos] = idx + 1;
    }
    self->slots = slots;
}

// vm.rs:99-101
struct u32_option key_index_lookup(const struct key_index *self, unsigned __int128 key) {
    if (!self->slots.count)
        return (struct u32_option){};
    uint32_t idx;
    size_t pos;
    if (!key_index_probe(self, key, self->slots.count - 1, &idx, &pos))
        return (struct u32_option){};
    return (struct u32_option){true, idx};
}

// vm.rs:105-118
bool key_index_probe(const struct key_index *self, unsigned __int128 key, size_t mask, uint32_t *out,
                     size_t *error) {
    size_t pos = key_index_mix(key) & mask;
    for (;;) {
        uint32_t slot = self->slots.at[pos];
        if (slot == 0) {
            *error = pos;
            return false;
        }
        uint32_t idx = slot - 1;
        if (self->keys.at[idx] == key) {
            *out = idx;
            return true;
        }
        pos = (pos + 1) & mask;
    }
}

// vm.rs:121-134
struct u32_bool_pair key_index_insert(struct key_index *self, unsigned __int128 key) {
    if (((size_t)self->keys.count + 1) * 10 >= (size_t)self->slots.count * 7)
        key_index_grow(self);
    uint32_t idx;
    size_t pos;
    if (key_index_probe(self, key, self->slots.count - 1, &idx, &pos))
        return (struct u32_bool_pair){idx, false};
    idx = self->keys.count;
    PUSH(&self->keys, key);
    self->slots.at[pos] = idx + 1;
    return (struct u32_bool_pair){idx, true};
}

// vm.rs:145-147
struct key_table_type_kind_detail_pair_option key_table_type_kind_detail_pair_option_default(void) {
    return (struct key_table_type_kind_detail_pair_option){};
}

// vm.rs:145-147
struct key_table_u32_option_list key_table_u32_option_list_default(void) {
    return (struct key_table_u32_option_list){};
}

// vm.rs:145-147
struct key_table_u32_option_plan_code_bool_triple_list
key_table_u32_option_plan_code_bool_triple_list_default(void) {
    return (struct key_table_u32_option_plan_code_bool_triple_list){};
}

// vm.rs:151-156
struct key_table_bool key_table_bool_new(void) {
    return (struct key_table_bool){};
}

// vm.rs:151-156
struct key_table_size key_table_size_new(void) {
    return (struct key_table_size){};
}

// vm.rs:151-156
struct key_table_slice_support_lower_option_size_u16_x4_tuple
key_table_slice_support_lower_option_size_u16_x4_tuple_new(void) {
    return (struct key_table_slice_support_lower_option_size_u16_x4_tuple){};
}

// vm.rs:151-156
struct key_table_type_kind_detail_pair_option key_table_type_kind_detail_pair_option_new(void) {
    return (struct key_table_type_kind_detail_pair_option){};
}

// vm.rs:151-156
struct key_table_u32_option_list key_table_u32_option_list_new(void) {
    return (struct key_table_u32_option_list){};
}

// vm.rs:151-156
struct key_table_u32_option_plan_code_bool_triple_list key_table_u32_option_plan_code_bool_triple_list_new(
    void) {
    return (struct key_table_u32_option_plan_code_bool_triple_list){};
}

// vm.rs:159-161
bool key_table_slice_support_lower_option_size_u16_x4_tuple_contains_key(
    const struct key_table_slice_support_lower_option_size_u16_x4_tuple *self, unsigned __int128 key) {
    return key_index_lookup(&self->index, key).some;
}

// vm.rs:164-166
const struct slice_support_lower_option_size_u16_x4_tuple *
key_table_slice_support_lower_option_size_u16_x4_tuple_get(
    const struct key_table_slice_support_lower_option_size_u16_x4_tuple *self, unsigned __int128 key) {
    struct u32_option idx = key_index_lookup(&self->index, key);
    return idx.some ? &self->values.at[idx.value] : nullptr;
}

// vm.rs:164-166
struct u32_option_list_option key_table_u32_option_list_get(const struct key_table_u32_option_list *self,
                                                            unsigned __int128 key) {
    struct u32_option idx = key_index_lookup(&self->index, key);
    if (!idx.some)
        return (struct u32_option_list_option){};
    return (struct u32_option_list_option){true, self->values.at[idx.value]};
}

// vm.rs:164-166
struct u32_option_plan_code_bool_triple_list_option key_table_u32_option_plan_code_bool_triple_list_get(
    const struct key_table_u32_option_plan_code_bool_triple_list *self, unsigned __int128 key) {
    struct u32_option idx = key_index_lookup(&self->index, key);
    if (!idx.some)
        return (struct u32_option_plan_code_bool_triple_list_option){};
    return (struct u32_option_plan_code_bool_triple_list_option){true, self->values.at[idx.value]};
}

// vm.rs:169-171
bool key_table_bool_by_index(const struct key_table_bool *self, uint32_t idx) {
    return self->values.at[idx];
}

// vm.rs:169-171
const struct slice_support_lower_option_size_u16_x4_tuple *
key_table_slice_support_lower_option_size_u16_x4_tuple_by_index(
    const struct key_table_slice_support_lower_option_size_u16_x4_tuple *self, uint32_t idx) {
    return &self->values.at[idx];
}

// vm.rs:169-171
struct type_kind_detail_pair_option key_table_type_kind_detail_pair_option_by_index(
    const struct key_table_type_kind_detail_pair_option *self, uint32_t idx) {
    return self->values.at[idx];
}

// vm.rs:174-176
struct slice_support_lower_option_size_u16_x4_tuple *
key_table_slice_support_lower_option_size_u16_x4_tuple_by_index_mut(
    struct key_table_slice_support_lower_option_size_u16_x4_tuple *self, uint32_t idx) {
    return &self->values.at[idx];
}

// vm.rs:174-176
struct type_kind_detail_pair_option *key_table_type_kind_detail_pair_option_by_index_mut(
    struct key_table_type_kind_detail_pair_option *self, uint32_t idx) {
    return &self->values.at[idx];
}

// vm.rs:174-176
struct u32_option_list *key_table_u32_option_list_by_index_mut(struct key_table_u32_option_list *self,
                                                               uint32_t idx) {
    return &self->values.at[idx];
}

// vm.rs:174-176
struct u32_option_plan_code_bool_triple_list *key_table_u32_option_plan_code_bool_triple_list_by_index_mut(
    struct key_table_u32_option_plan_code_bool_triple_list *self, uint32_t idx) {
    return &self->values.at[idx];
}

// vm.rs:179-185
struct u32_bool_pair key_table_bool_get_or_insert_with(struct key_table_bool *self, unsigned __int128 key,
                                                       bool (*value)(void *context), void *context) {
    struct u32_bool_pair entry = key_index_insert(&self->index, key);
    if (entry.second)
        PUSH(&self->values, value(context));
    return entry;
}

// vm.rs:179-185
struct u32_bool_pair key_table_slice_support_lower_option_size_u16_x4_tuple_get_or_insert_with(
    struct key_table_slice_support_lower_option_size_u16_x4_tuple *self, unsigned __int128 key,
    struct slice_support_lower_option_size_u16_x4_tuple (*value)(void *context), void *context) {
    struct u32_bool_pair entry = key_index_insert(&self->index, key);
    if (entry.second)
        PUSH(&self->values, value(context));
    return entry;
}

// vm.rs:179-185
struct u32_bool_pair key_table_type_kind_detail_pair_option_get_or_insert_with(
    struct key_table_type_kind_detail_pair_option *self, unsigned __int128 key,
    struct type_kind_detail_pair_option (*value)(void *context), void *context) {
    struct u32_bool_pair entry = key_index_insert(&self->index, key);
    if (entry.second)
        PUSH(&self->values, value(context));
    return entry;
}

// vm.rs:179-185
struct u32_bool_pair key_table_u32_option_list_get_or_insert_with(
    struct key_table_u32_option_list *self, unsigned __int128 key,
    struct u32_option_list (*value)(void *context), void *context) {
    struct u32_bool_pair entry = key_index_insert(&self->index, key);
    if (entry.second)
        PUSH(&self->values, value(context));
    return entry;
}

// vm.rs:179-185
struct u32_bool_pair key_table_u32_option_plan_code_bool_triple_list_get_or_insert_with(
    struct key_table_u32_option_plan_code_bool_triple_list *self, unsigned __int128 key,
    struct u32_option_plan_code_bool_triple_list (*value)(void *context), void *context) {
    struct u32_bool_pair entry = key_index_insert(&self->index, key);
    if (entry.second)
        PUSH(&self->values, value(context));
    return entry;
}

// vm.rs:188-190
struct slice_support_lower_option_size_u16_x4_tuple_list
key_table_slice_support_lower_option_size_u16_x4_tuple_values(
    const struct key_table_slice_support_lower_option_size_u16_x4_tuple *self) {
    return self->values;
}

// vm.rs:188-190
struct u32_option_list_list key_table_u32_option_list_values(const struct key_table_u32_option_list *self) {
    return self->values;
}

// vm.rs:195-203
void key_table_size_bump_pair(struct key_table_size *self, uint32_t hi, uint32_t lo) {
    unsigned __int128 key = ((unsigned __int128)hi << 32) | lo;
    struct u32_bool_pair entry = key_index_insert(&self->index, key);
    if (entry.second)
        PUSH(&self->values, 1);
    else
        self->values.at[entry.first] += 1;
}

// vm.rs:206-212
struct u32_u32_size_triple_list key_table_size_iter_pairs(const struct key_table_size *self) {
    struct u32_u32_size_triple_list pairs = {};
    for (uint32_t i = 0; i < self->index.keys.count && i < self->values.count; i++) {
        unsigned __int128 raw = self->index.keys.at[i];
        struct u32_u32_size_triple pair = {(uint32_t)(raw >> 32), (uint32_t)raw, self->values.at[i]};
        PUSH(&pairs, pair);
    }
    return pairs;
}
