// engine/core/src/codec.rs
#include "core.h"

enum : size_t { INLINE_KEY = 22 };

static struct codec_entry_list *bucket_entries_mut(struct bucket *self);
static struct size_bool_pair bucket_remove_at(struct bucket *self, size_t i);

// codec.rs:20-20
const struct key_bytes KEY_BYTES_EMPTY = {.kind = KEY_BYTES_INLINE, .inline_ = {0, {}}};

// codec.rs:21-31
bool key_bytes_from_slice(struct u8_list key, struct key_bytes *out, struct core_fault *error) {
    // The arena does not refuse a reservation, so the allocation cannot fail.
    (void)error;
    if (key.count <= INLINE_KEY) {
        struct u8_x22 buf = {};
        if (key.count)
            memcpy(buf.at, key.at, key.count);
        *out = (struct key_bytes){.kind = KEY_BYTES_INLINE, .inline_ = {(uint8_t)key.count, buf}};
        return true;
    }
    struct u8_list heap = {};
    EXTEND(&heap, key);
    *out = (struct key_bytes){.kind = KEY_BYTES_HEAP, .heap = heap};
    return true;
}

// codec.rs:33-38
struct u8_list key_bytes_as_slice(const struct key_bytes *self) {
    if (self->kind == KEY_BYTES_HEAP)
        return self->heap;
    return (struct u8_list){.at = (uint8_t *)self->inline_.length.at, .count = self->inline_.bytes};
}

// codec.rs:54-59
struct codec_entry_list bucket_entries(const struct bucket *self) {
    if (self->kind == BUCKET_ONE)
        return (struct codec_entry_list){.at = (struct codec_entry *)&self->one, .count = 1};
    return self->many;
}

// codec.rs:60-65
static struct codec_entry_list *bucket_entries_mut(struct bucket *self) {
    if (self->kind == BUCKET_ONE) {
        struct codec_entry_list view = {.at = &self->one, .count = 1};
        return BOX(view);
    }
    return &self->many;
}

// codec.rs:66-85
bool bucket_push(struct bucket *self, struct codec_entry entry, struct core_fault *error) {
    // The arena does not refuse a reservation, so the allocation cannot fail.
    (void)error;
    if (self->kind == BUCKET_ONE) {
        struct codec_entry_list v = {};
        PUSH(&v, self->one);
        PUSH(&v, entry);
        self->kind = BUCKET_MANY;
        self->many = v;
        return true;
    }
    PUSH(&self->many, entry);
    return true;
}

// codec.rs:86-97
static struct size_bool_pair bucket_remove_at(struct bucket *self, size_t i) {
    if (self->kind == BUCKET_ONE)
        return (struct size_bool_pair){self->one.value, true};
    struct codec_entry_list *v = &self->many;
    size_t value = v->at[i].value;
    // swap_remove: the last entry takes the place of the removed one.
    v->at[i] = v->at[v->count - 1];
    v->count--;
    if (v->count == 1) {
        struct codec_entry last = v->at[0];
        self->kind = BUCKET_ONE;
        self->one = last;
    }
    return (struct size_bool_pair){value, false};
}

// codec.rs:109-112
void codec_work_add(const struct codec_work *self, uint64_t _n) {
    // Only debug builds count the work.
    (void)self;
    (void)_n;
}

// codec.rs:114-119
struct size_option codec_work_find(const struct codec_work *self, struct codec_entry_list entries, struct u8_list key) {
    (void)self;
    for (uint32_t i = 0; i < entries.count; i++)
        if (u8_list_equal(key_bytes_as_slice(&entries.at[i].key), key))
            return (struct size_option){true, i};
    return (struct size_option){};
}

// codec.rs:132-140
struct keyed_index keyed_index_new(uint64_t session_seed) {
    return (struct keyed_index){.seed = session_seed, .buckets = directory_directory_bucket_default()};
}

// The finaliser of SplitMix64.
static uint64_t codec_mix(uint64_t x) {
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9u;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebu;
    return x ^ (x >> 31);
}

// codec.rs:145-163
uint64_t keyed_index_hash(const struct keyed_index *self, struct u8_list key) {
    uint64_t hash = codec_mix(self->seed ^ key.count);
    for (uint32_t at = 0; at < key.count; at += 8) {
        uint32_t n = key.count - at < 8 ? key.count - at : 8;
        uint64_t word = 0;
        for (uint32_t j = 0; j < n; j++)
            word |= (uint64_t)key.at[at + j] << (8 * j);
        hash = codec_mix(hash ^ word);
    }
    return hash;
}

// codec.rs:171-173
bool keyed_index_increment(struct keyed_index *self, struct u8_list key, struct core_fault *error) {
    return keyed_index_upsert(self, key, 1, true, error);
}

// codec.rs:174-196
bool keyed_index_upsert(struct keyed_index *self, struct u8_list key, size_t value, bool add,
                        struct core_fault *error) {
    uint64_t hash = keyed_index_hash(self, key);
    struct bucket *bucket = directory_directory_bucket_get_mut(&self->buckets, hash);
    if (bucket) {
        struct size_option found = codec_work_find(&self->work, bucket_entries(bucket), key);
        if (found.some) {
            if (!add) {
                *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_RECORD};
                return false;
            }
            bucket_entries_mut(bucket)->at[found.value].value += value;
            return true;
        }
        struct codec_entry entry = {.value = value};
        TRY(key_bytes_from_slice(key, &entry.key, error));
        return bucket_push(bucket, entry, error);
    }
    struct codec_entry entry = {.value = value};
    TRY(key_bytes_from_slice(key, &entry.key, error));
    directory_directory_bucket_put(&self->buckets, hash, (struct bucket){.kind = BUCKET_ONE, .one = entry});
    return true;
}

// codec.rs:207-219
void keyed_index_decrement(struct keyed_index *self, struct u8_list key) {
    uint64_t hash = keyed_index_hash(self, key);
    struct bucket *bucket = directory_directory_bucket_get_mut(&self->buckets, hash);
    if (!bucket)
        UNREACHABLE("live source key");
    struct size_option found = codec_work_find(&self->work, bucket_entries(bucket), key);
    if (!found.some)
        UNREACHABLE("live source key");
    struct codec_entry *entry = &bucket_entries_mut(bucket)->at[found.value];
    entry->value -= 1;
    if (entry->value == 0 && bucket_remove_at(bucket, found.value).second)
        directory_directory_bucket_remove(&self->buckets, hash);
}
