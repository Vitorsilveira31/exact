// scene/src/compact_map.rs
#include "scene.h"

const uint32_t U32_EMPTY = UINT32_MAX;

// The empty marker of [f64; 2]. scene.h declares ARRAY_EMPTY as struct f64_list, which is not
// its type, so the constant is written here under its own name.
static const struct f64_x2 F64_X2_EMPTY = {{NAN, NAN}};

static size_t compact_map_dense_limit(size_t count);

static bool f64_x2_occupied(struct f64_x2 self) {
    return isfinite(self.at[0]);
}

// compact_map.rs:13-15
bool u32_occupied(uint32_t self) {
    return self != U32_EMPTY;
}

// compact_map.rs:32-34
static size_t compact_map_dense_limit(size_t count) {
    if (count > (SIZE_MAX - 64) / 2)
        return SIZE_MAX;
    return count * 2 + 64;
}

// The overflow map's insert, which returns the value it replaces.
static struct u32_option u32_overflow_put(struct u32_u32_map *map, uint32_t key, uint32_t value) {
    bool fresh;
    uint32_t *slot = u32_u32_map_entry(map, key, &fresh);
    struct u32_option old = fresh ? (struct u32_option){} : (struct u32_option){true, *slot};
    *slot = value;
    return old;
}

static struct u32_option u32_overflow_take(struct u32_u32_map *map, uint32_t key) {
    uint32_t value;
    if (u32_u32_map_remove(map, key, &value))
        return (struct u32_option){true, value};
    return (struct u32_option){};
}

static struct f64_x2_option f64_overflow_put(struct u32_f64_x2_map *map, uint32_t key, struct f64_x2 value) {
    bool fresh;
    struct f64_x2 *slot = u32_f64_x2_map_entry(map, key, &fresh);
    struct f64_x2_option old = fresh ? (struct f64_x2_option){} : (struct f64_x2_option){true, *slot};
    *slot = value;
    return old;
}

static struct f64_x2_option f64_overflow_take(struct u32_f64_x2_map *map, uint32_t key) {
    struct f64_x2 value;
    if (u32_f64_x2_map_remove(map, key, &value))
        return (struct f64_x2_option){true, value};
    return (struct f64_x2_option){};
}

// compact_map.rs:38-40
size_t compact_map_f64_x2_len(const struct compact_map_f64_x2 *self) {
    return self->occupied + self->overflow.count;
}

// compact_map.rs:38-40
size_t compact_map_len(const struct compact_map *self) {
    return self->occupied + self->overflow.count;
}

// compact_map.rs:52-59
const struct f64_x2 *compact_map_f64_x2_get(const struct compact_map_f64_x2 *self, uint32_t key) {
    if (key < self->dense.count && f64_x2_occupied(self->dense.at[key]))
        return &self->dense.at[key];
    return u32_f64_x2_map_get(self->overflow, key);
}

// compact_map.rs:52-59
struct u32_option compact_map_get(const struct compact_map *self, uint32_t key) {
    if (key < self->dense.count && u32_occupied(self->dense.at[key]))
        return (struct u32_option){true, self->dense.at[key]};
    uint32_t *value = u32_u32_map_get(self->overflow, key);
    return value ? (struct u32_option){true, *value} : (struct u32_option){};
}

// compact_map.rs:62-64
bool compact_map_contains_key(const struct compact_map *self, uint32_t key) {
    return compact_map_get(self, key).some;
}

// compact_map.rs:62-64
bool compact_map_f64_x2_contains_key(const struct compact_map_f64_x2 *self, uint32_t key) {
    return compact_map_f64_x2_get(self, key) != nullptr;
}

// compact_map.rs:66-90
struct f64_x2_option compact_map_f64_x2_insert(struct compact_map_f64_x2 *self, uint32_t key,
                                               struct f64_x2 value) {
    if (!f64_x2_occupied(value)) {
        struct f64_x2_option old = compact_map_f64_x2_remove(self, key);
        u32_f64_x2_map_put(&self->overflow, key, value);
        return old;
    }
    size_t k = key;
    if (k >= self->dense.count) {
        if (k > compact_map_dense_limit(compact_map_f64_x2_len(self)))
            return f64_overflow_put(&self->overflow, key, value);
        while (self->dense.count < k + 1)
            PUSH(&self->dense, F64_X2_EMPTY);
    }
    struct f64_x2 old = self->dense.at[k];
    self->dense.at[k] = value;
    if (f64_x2_occupied(old))
        return (struct f64_x2_option){true, old};
    self->occupied++;
    // The vector may have grown past a key that was originally sparse.
    if (!self->overflow.count)
        return (struct f64_x2_option){};
    return f64_overflow_take(&self->overflow, key);
}

// compact_map.rs:66-90
struct u32_option compact_map_insert(struct compact_map *self, uint32_t key, uint32_t value) {
    if (!u32_occupied(value)) {
        struct u32_option old = compact_map_remove(self, key);
        u32_u32_map_put(&self->overflow, key, value);
        return old;
    }
    size_t k = key;
    if (k >= self->dense.count) {
        if (k > compact_map_dense_limit(compact_map_len(self)))
            return u32_overflow_put(&self->overflow, key, value);
        while (self->dense.count < k + 1)
            PUSH(&self->dense, U32_EMPTY);
    }
    uint32_t old = self->dense.at[k];
    self->dense.at[k] = value;
    if (u32_occupied(old))
        return (struct u32_option){true, old};
    self->occupied++;
    // The vector may have grown past a key that was originally sparse.
    if (!self->overflow.count)
        return (struct u32_option){};
    return u32_overflow_take(&self->overflow, key);
}

// compact_map.rs:92-100
struct f64_x2_option compact_map_f64_x2_remove(struct compact_map_f64_x2 *self, uint32_t key) {
    if (key < self->dense.count && f64_x2_occupied(self->dense.at[key])) {
        self->occupied--;
        struct f64_x2 old = self->dense.at[key];
        self->dense.at[key] = F64_X2_EMPTY;
        return (struct f64_x2_option){true, old};
    }
    return f64_overflow_take(&self->overflow, key);
}

// compact_map.rs:92-100
struct u32_option compact_map_remove(struct compact_map *self, uint32_t key) {
    if (key < self->dense.count && u32_occupied(self->dense.at[key])) {
        self->occupied--;
        uint32_t old = self->dense.at[key];
        self->dense.at[key] = U32_EMPTY;
        return (struct u32_option){true, old};
    }
    return u32_overflow_take(&self->overflow, key);
}

// compact_map.rs:102-106
void compact_map_clear(struct compact_map *self) {
    self->dense.count = 0;
    self->occupied = 0;
    self->overflow.count = 0;
}

// compact_map.rs:102-106
void compact_map_f64_x2_clear(struct compact_map_f64_x2 *self) {
    self->dense.count = 0;
    self->occupied = 0;
    self->overflow.count = 0;
}

// The end of the dense store for a whole scene: the largest id that fits the dense limit, or 0
// when the ids reach so far that a dense store would be mostly empty.
static size_t compact_map_whole_end(size_t count, struct u32_list ids) {
    size_t limit = compact_map_dense_limit(count);
    size_t end = 0, dense_count = 0;
    EACH (id, ids) {
        if (*id <= limit) {
            end = (size_t)*id + 1 > end ? (size_t)*id + 1 : end;
            dense_count++;
        }
    }
    return end > compact_map_dense_limit(dense_count) + 1 ? 0 : end;
}

// compact_map.rs:110-136
void compact_map_f64_x2_reset_for_whole(struct compact_map_f64_x2 *self, size_t count, struct u32_list ids) {
    compact_map_f64_x2_clear(self);
    size_t end = compact_map_whole_end(count, ids);
    while (self->dense.count < end)
        PUSH(&self->dense, F64_X2_EMPTY);
}

// compact_map.rs:110-136
void compact_map_reset_for_whole(struct compact_map *self, size_t count, struct u32_list ids) {
    compact_map_clear(self);
    size_t end = compact_map_whole_end(count, ids);
    while (self->dense.count < end)
        PUSH(&self->dense, U32_EMPTY);
}

// compact_map.rs:138-161
void compact_map_f64_x2_maybe_shrink(struct compact_map_f64_x2 *self) {
    if (self->occupied == 0) {
        self->dense = (struct f64_x2_list){};
    } else {
        while (self->dense.count && !f64_x2_occupied(self->dense.at[self->dense.count - 1]))
            self->dense.count--;
        size_t len = self->dense.count;
        if (len > 64 && self->occupied * 4 < len) {
            for (size_t idx = 0; idx < len; idx++)
                if (f64_x2_occupied(self->dense.at[idx]))
                    u32_f64_x2_map_put(&self->overflow, (uint32_t)idx, self->dense.at[idx]);
            self->dense = (struct f64_x2_list){};
            self->occupied = 0;
        }
    }
    snapshot_shrink_id_map_u32_f64_x2(&self->overflow);
}

// compact_map.rs:138-161
void compact_map_maybe_shrink(struct compact_map *self) {
    if (self->occupied == 0) {
        self->dense = (struct u32_list){};
    } else {
        while (self->dense.count && !u32_occupied(self->dense.at[self->dense.count - 1]))
            self->dense.count--;
        size_t len = self->dense.count;
        if (len > 64 && self->occupied * 4 < len) {
            for (size_t idx = 0; idx < len; idx++)
                if (u32_occupied(self->dense.at[idx]))
                    u32_u32_map_put(&self->overflow, (uint32_t)idx, self->dense.at[idx]);
            self->dense = (struct u32_list){};
            self->occupied = 0;
        }
    }
    snapshot_shrink_id_map_u32_u32(&self->overflow);
}

// compact_map.rs:165-168
struct size_option compact_map_dense_span(const struct compact_map *self, size_t count) {
    if (count > 0 && self->overflow.count == 0 && self->dense.count <= compact_map_dense_limit(count) + 1)
        return (struct size_option){true, self->dense.count};
    return (struct size_option){};
}

// compact_map.rs:170-172
struct compact_map compact_map_from_dense(struct u32_list dense, size_t occupied) {
    return (struct compact_map){.dense = dense, .occupied = occupied};
}

// compact_map.rs:174-181
void compact_map_reserve(struct compact_map *self, size_t additional) {
    // Only capacity changes, which no result can show.
    (void)self;
    (void)additional;
}

// compact_map.rs:183-191
void compact_map_retain(struct compact_map *self, bool (*keep)(void *context, uint32_t), void *context) {
    for (size_t idx = 0; idx < self->dense.count; idx++) {
        uint32_t *slot = &self->dense.at[idx];
        if (u32_occupied(*slot) && !keep(context, (uint32_t)idx)) {
            *slot = U32_EMPTY;
            self->occupied--;
        }
    }
    RETAIN(entry, &self->overflow, keep(context, entry->key));
}
