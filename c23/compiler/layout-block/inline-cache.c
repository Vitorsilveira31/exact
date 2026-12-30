// layout/block/src/inline_cache.rs
#include "layout-block.h"

enum : size_t { DEFAULT_MAX_BYTES = 8388608 };
enum : size_t { MAX_ENTRIES = 4096 };

static void prepared_core_cache_move_to_back(struct prepared_core_cache *self, size_t slot);
static struct prepared_core *prepared_core_cache_remove_slot(struct prepared_core_cache *self, size_t slot);

static size_t size_saturating_add(size_t a, size_t b) {
    return a > SIZE_MAX - b ? SIZE_MAX : a + b;
}

static size_t size_saturating_sub(size_t a, size_t b) {
    return a > b ? a - b : 0;
}

// The first run of `node` after its own first one, as `extra_runs.range((node, 1)..=(node, u32::MAX)).next()`.
static bool extra_run_of(struct node_key_u32_pair_set runs, struct node_key node,
                         struct node_key_u32_pair *out) {
    EACH (run, runs)
        if (node_key_equal(run->first, node) && run->second >= 1) {
            *out = *run;
            return true;
        }
    return false;
}

// inline_cache.rs:59-61
struct prepared_core_cache prepared_core_cache_default(void) {
    return prepared_core_cache_with_max_bytes(DEFAULT_MAX_BYTES);
}

// inline_cache.rs:65-75
struct prepared_core_cache prepared_core_cache_with_max_bytes(size_t max_bytes) {
    return (struct prepared_core_cache){.head = NONE_SLOT, .tail = NONE_SLOT, .max_bytes = max_bytes};
}

// inline_cache.rs:79-90
void prepared_core_cache_link(struct prepared_core_cache *self, uint32_t prev, uint32_t next) {
    if (prev != NONE_SLOT)
        self->slots.at[prev].next = next;
    else
        self->head = next;
    if (next != NONE_SLOT)
        self->slots.at[next].prev = prev;
    else
        self->tail = prev;
}

// inline_cache.rs:93-96
void prepared_core_cache_push_back(struct prepared_core_cache *self, uint32_t slot) {
    prepared_core_cache_link(self, self->tail, slot);
    prepared_core_cache_link(self, slot, NONE_SLOT);
}

// inline_cache.rs:99-106
static void prepared_core_cache_move_to_back(struct prepared_core_cache *self, size_t slot) {
    uint32_t slot_u32 = slot;
    if (self->tail == slot_u32)
        return;
    prepared_core_cache_link(self, self->slots.at[slot].prev, self->slots.at[slot].next);
    prepared_core_cache_push_back(self, slot_u32);
}

// inline_cache.rs:108-131
static struct prepared_core *prepared_core_cache_remove_slot(struct prepared_core_cache *self, size_t slot) {
    uint32_t prev = self->slots.at[slot].prev, next = self->slots.at[slot].next;
    prepared_core_cache_link(self, prev, next);
    // swap_remove: the last slot takes the place of the removed one.
    struct lru_slot removed = self->slots.at[slot];
    self->slots.at[slot] = self->slots.at[self->slots.count - 1];
    self->slots.count--;
    struct node_key_u32_pair key = {removed.key.block_node, removed.key.run_index};
    node_key_u32_pair_size_map_remove(&self->index, key, nullptr);
    if (key.second != 0)
        node_key_u32_pair_set_remove(&self->extra_runs, key);
    self->bytes -= removed.bytes;
    if (slot < self->slots.count) {
        struct lru_slot moved = self->slots.at[slot];
        struct node_key_u32_pair moved_key = {moved.key.block_node, moved.key.run_index};
        size_t *resident = node_key_u32_pair_size_map_get(self->index, moved_key);
        if (!resident)
            UNREACHABLE("resident cache slot");
        *resident = slot;
        uint32_t slot_u32 = slot;
        prepared_core_cache_link(self, moved.prev, slot_u32);
        prepared_core_cache_link(self, slot_u32, moved.next);
    }
    return removed.core;
}

// inline_cache.rs:134-141
struct prepared_core *prepared_core_cache_get(struct prepared_core_cache *self,
                                              struct prepared_cache_key key) {
    size_t *found = node_key_u32_pair_size_map_get(self->index,
                                                   (struct node_key_u32_pair){key.block_node, key.run_index});
    if (!found)
        return nullptr;
    size_t slot = *found;
    if (!prepared_cache_key_equal(&self->slots.at[slot].key, &key))
        return nullptr;
    prepared_core_cache_move_to_back(self, slot);
    return SHARE(self->slots.at[slot].core);
}

// inline_cache.rs:146-186
struct prepared_core_shared_list prepared_core_cache_insert(struct prepared_core_cache *self,
                                                            struct prepared_cache_key key,
                                                            struct prepared_core *core) {
    struct prepared_core_shared_list evicted = {};
    size_t cost = prepared_core_estimated_bytes(core);
    if (cost < 64)
        cost = 64;
    if (cost > self->max_bytes)
        return evicted;
    struct node_key_u32_pair slot_key = {key.block_node, key.run_index};
    size_t *found = node_key_u32_pair_size_map_get(self->index, slot_key);
    if (found) {
        size_t slot = *found;
        self->slots.at[slot].key = key;
        struct prepared_core *prev_core = REPLACE(&self->slots.at[slot].core, core);
        size_t prev_bytes = REPLACE(&self->slots.at[slot].bytes, cost);
        self->bytes = size_saturating_add(size_saturating_sub(self->bytes, prev_bytes), cost);
        prepared_core_cache_move_to_back(self, slot);
        PUSH(&evicted, prev_core);
    } else {
        size_t slot = self->slots.count;
        PUSH(&self->slots,
             ((struct lru_slot){
                 .key = key, .core = core, .bytes = cost, .prev = NONE_SLOT, .next = NONE_SLOT}));
        node_key_u32_pair_size_map_put(&self->index, slot_key, slot);
        if (key.run_index != 0)
            node_key_u32_pair_set_add(&self->extra_runs, slot_key);
        self->bytes = size_saturating_add(self->bytes, cost);
        prepared_core_cache_push_back(self, (uint32_t)slot);
    }
    while (self->bytes > self->max_bytes || self->slots.count > MAX_ENTRIES)
        PUSH(&evicted, prepared_core_cache_remove_slot(self, self->head));
    return evicted;
}

// inline_cache.rs:190-192
struct any prepared_core_cache_as_any_mut(struct prepared_core_cache *self) {
    return (struct any){.at = self, .kind = ANY_PREPARED_CORE_CACHE};
}

// inline_cache.rs:194-212
void prepared_core_cache_evict_node(struct prepared_core_cache *self, struct node_key node,
                                    const struct fragment_arena *arena) {
    size_t *found = node_key_u32_pair_size_map_get(self->index, (struct node_key_u32_pair){node, 0});
    if (found) {
        struct prepared_core_shared_list once = {};
        PUSH(&once, prepared_core_cache_remove_slot(self, *found));
        fragment_arena_retire_values_prepared_core_shared(arena, once);
    }
    if (self->extra_runs.count) {
        struct prepared_core_shared_list retired = {};
        struct node_key_u32_pair run;
        while (extra_run_of(self->extra_runs, node, &run))
            PUSH(&retired,
                 prepared_core_cache_remove_slot(self, *node_key_u32_pair_size_map_get(self->index, run)));
        if (retired.count)
            fragment_arena_retire_list_prepared_core_shared(arena, retired);
    }
    // The Rust also gives the tables' spare capacity back to the allocator; the arena keeps it.
}

// inline_cache.rs:214-218
void prepared_core_cache_close(struct prepared_core_cache *self, const struct fragment_arena *arena) {
    struct node_key_u32_pair_size_pair_list index = {};
    EACH (entry, self->index)
        PUSH(&index, {entry->key, entry->value});
    fragment_arena_retire_values_node_key_u32_pair_size_pair(arena, index);
    struct node_key_u32_pair_list runs = {};
    EACH (run, self->extra_runs)
        PUSH(&runs, *run);
    fragment_arena_retire_values_node_key_u32_pair(arena, runs);
    fragment_arena_retire_values_lru_slot(arena, self->slots);
}

// inline_cache.rs:224-237
static uint64_t rotate_left_7(uint64_t h) {
    return (h << 7) | (h >> 57);
}

uint64_t inline_cache_mix_text_node(uint64_t digest, struct node_key node, struct epoch epoch,
                                    struct text_version_option version) {
    const uint64_t K = 0x517cc1b727220a95;
    uint64_t h = digest;
    h = (rotate_left_7(h) ^ node.index) * K;
    h = (rotate_left_7(h) ^ node.generation) * K;
    h = (rotate_left_7(h) ^ epoch.value) * K;
    h = (rotate_left_7(h) ^ (version.some ? version.value.value + 1 : 0)) * K;
    return h;
}
