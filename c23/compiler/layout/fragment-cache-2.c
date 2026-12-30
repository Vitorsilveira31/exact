// layout/api/src/fragment_cache.rs
#include "layout.h"

static void node_cache_insert_slot(struct node_cache *self, enum cache_kind kind, enum solver solver,
                                   const struct space_id_epoch_pair *key, struct fragment_id id);
static struct fragment_id_option node_cache_latest_layout(const struct node_cache *self, struct epoch epoch);

// The fragment's record in the arena. The Rust panics when the id is unknown.
static struct fragment_u32_pair *cache_fragment(struct fragment_storage *store, struct fragment_id id) {
    struct fragment_u32_pair *entry =
        layout_pages_pages_fragment_u32_pair_get_mut(&store->fragments, fragment_id_slot(id));
    if (!entry)
        UNREACHABLE("unknown fragment");
    return entry;
}

// fragment_cache.rs:505-509
static bool cache_layout_answers(struct fragment_storage *store, struct cache_entry e, enum solver solver,
                                 const struct constraint_space *space, const struct node_info *info) {
    return e.epoch.value == info->epoch.value && e.solver_and_digest >> 28 == (uint32_t)solver + 1
           && fragment_storage_space_answers(store, e.fragment, space, info);
}

// fragment_cache.rs:510-513
static struct fragment_id_option cache_find_layout_in(struct fragment_storage *store,
                                                      const struct cache_entry_option *entries,
                                                      uint32_t count, enum solver solver,
                                                      const struct constraint_space *space,
                                                      const struct node_info *info) {
    for (uint32_t i = 0; i < count; i++)
        if (entries[i].some && cache_layout_answers(store, entries[i].value, solver, space, info))
            return (struct fragment_id_option){true, entries[i].value.fragment};
    return (struct fragment_id_option){};
}

// fragment_cache.rs:548-553
static struct fragment_id_option cache_find_match(const struct cache_entry_option *entries, uint32_t count,
                                                  uint32_t tag, const struct space_id_epoch_pair *key,
                                                  const struct fragment_arena *arena) {
    for (uint32_t i = 0; i < count; i++)
        if (entries[i].some && cache_entry_matches(entries[i].value, tag, key, arena))
            return (struct fragment_id_option){true, entries[i].value.fragment};
    return (struct fragment_id_option){};
}

// fragment_cache.rs:528-529
static bool cache_space_whole(const struct fragment_arena *arena, struct fragment_id id) {
    const struct fragment *f = fragment_arena_borrow(arena, id);
    return !fragment_storage_space(arena->store, f->key.first).leading_margin_only;
}

// fragment_cache.rs:485-494
static void cache_push_entries(struct fragment_id_list *out, const struct cache_entry_option *entries,
                               uint32_t count) {
    for (uint32_t i = 0; i < count; i++)
        if (entries[i].some)
            PUSH(out, entries[i].value.fragment);
}

// fragment_cache.rs:626-632
static const struct compact_intrinsic_entry *intrinsic_widths_find(
    struct compact_intrinsic_key *asked, bool one_width, const struct compact_intrinsic_entry_option *slots,
    uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (!slots[i].some)
            continue;
        const struct compact_intrinsic_entry *e = &slots[i].value;
        if (one_width)
            compact_intrinsic_key_set_max_content_only(asked,
                                                       compact_intrinsic_key_max_content_only(&e->key));
        compact_intrinsic_key_set_unrecorded(asked, compact_intrinsic_key_unrecorded(&e->key));
        if (compact_intrinsic_key_equal(&e->key, asked))
            return e;
    }
    return nullptr;
}

// fragment_cache.rs:587-589
static struct intrinsic_overflow *intrinsic_overflow_or_new(struct intrinsic_cache *cache) {
    if (!cache->overflow)
        cache->overflow = NEW(struct intrinsic_overflow);
    return cache->overflow;
}

// fragment_cache.rs:604
static bool compact_intrinsic_same_key(void *context, const struct compact_intrinsic_entry *e,
                                       const struct compact_intrinsic_entry *entry) {
    (void)context;
    return compact_intrinsic_key_equal(&e->key, &entry->key);
}

struct cache_for_context {
    const struct fragment_arena *arena;
    struct node_key node;
};

// fragment_cache.rs:646
static struct node_cache cache_for_make(void *context) {
    const struct cache_for_context *c = context;
    return node_cache_new(c->arena, c->node);
}

// fragment_cache.rs:405-408
static int cache_layout_position(const struct node_cache *self, uint32_t tag,
                                 const struct space_id_epoch_pair *key) {
    for (int i = 0; i < 2; i++)
        if (self->layouts.at[i].some
            && cache_entry_matches(self->layouts.at[i].value, tag, key, &self->arena))
            return i;
    return -1;
}

// fragment_cache.rs:401-433
static void node_cache_insert_slot(struct node_cache *self, enum cache_kind kind, enum solver solver,
                                   const struct space_id_epoch_pair *key, struct fragment_id id) {
    struct cache_entry entry = cache_entry_new(solver, key, id);
    struct fragment_id_option evicted = {};
    if (kind != CACHE_KIND_LAYOUT) {
        evicted = node_cache_insert_slot_slow(self, kind, key, entry);
    } else {
        int pos = cache_layout_position(self, entry.solver_and_digest, key);
        if (pos >= 0) {
            evicted = (struct fragment_id_option){true, self->layouts.at[pos].value.fragment};
            for (int i = pos; i > 0; i--)
                self->layouts.at[i] = self->layouts.at[i - 1];
            self->layouts.at[0] = (struct cache_entry_option){true, entry};
        } else if ((!self->overflow || !self->overflow->full) && !self->layouts.at[1].some) {
            self->layouts.at[1] = self->layouts.at[0];
            self->layouts.at[0] = (struct cache_entry_option){true, entry};
        } else {
            evicted = node_cache_insert_slot_slow(self, kind, key, entry);
        }
    }
    if (evicted.some)
        fragment_arena_release(&self->arena, evicted.value);
}

// fragment_cache.rs:434-447
void node_cache_store(struct node_cache *self, enum solver solver, enum cache_kind kind,
                      struct fragment_id id) {
    struct fragment_storage *store = self->arena.store;
    struct fragment_u32_pair *entry = cache_fragment(store, id);
    if (!node_key_equal(entry->first.node, self->node))
        UNREACHABLE("assertion `left == right` failed");
    if (entry->first.provisional.some)
        return;
    struct space_id_epoch_pair key = entry->first.key;
    entry->second += 1;
    node_cache_insert_slot(self, kind, solver, &key, id);
}

// fragment_cache.rs:451-480
struct height_proof_estimate_revision_option_pair node_cache_store_finished(
    struct node_cache *self, enum solver solver, enum cache_kind kind, struct fragment_id id,
    struct space_id space, struct epoch epoch, bool evict_older) {
    if (evict_older && epoch.value != 0)
        node_cache_evict_older_epochs(self, epoch);
    struct fragment_storage *store = self->arena.store;
    struct fragment_u32_pair *entry = cache_fragment(store, id);
    if (!node_key_equal(entry->first.node, self->node))
        UNREACHABLE("assertion `left == right` failed");
    if (!space_id_equal(entry->first.key.first, space) || entry->first.key.second.value != epoch.value)
        UNREACHABLE("assertion `left == right` failed");
    enum height_proof proof = entry->first.proof;
    struct estimate_revision_option prov = entry->first.provisional;
    if (!prov.some)
        entry->second += 1;
    fragment_storage_release_space(store, space);
    if (!prov.some) {
        struct space_id_epoch_pair key = {space, epoch};
        node_cache_insert_slot(self, kind, solver, &key, id);
    }
    return (struct height_proof_estimate_revision_option_pair){proof, prov};
}

// fragment_cache.rs:482-495
struct fragment_id_list node_cache_held(const struct node_cache *self) {
    struct fragment_id_list out = {};
    cache_push_entries(&out, self->layouts.at, 2);
    if (self->overflow) {
        cache_push_entries(&out, &self->overflow->measure0, 1);
        if (self->overflow->full) {
            cache_push_entries(&out, self->overflow->full->layouts.at, 2);
            cache_push_entries(&out, self->overflow->full->measures.at, 3);
        }
    }
    return out;
}

// fragment_cache.rs:498-515
struct fragment_id_option node_cache_layout_in(const struct node_cache *self, enum solver solver,
                                               const struct node_info *info,
                                               const struct constraint_space *space) {
    struct fragment_storage *store = self->arena.store;
    struct fragment_id_option found = cache_find_layout_in(store, self->layouts.at, 2, solver, space, info);
    if (found.some || !self->overflow || !self->overflow->full)
        return found;
    return cache_find_layout_in(store, self->overflow->full->layouts.at, 2, solver, space, info);
}

// fragment_cache.rs:519-522
// A borrowed cache answer. Retain the id when giving it to another owner. The fragment of this
// epoch the node was last laid out with.
static struct fragment_id_option node_cache_latest_layout(const struct node_cache *self, struct epoch epoch) {
    if (!self->layouts.at[0].some || self->layouts.at[0].value.epoch.value != epoch.value)
        return (struct fragment_id_option){};
    return (struct fragment_id_option){true, self->layouts.at[0].value.fragment};
}

// fragment_cache.rs:525-532
struct fragment_id_option node_cache_latest_answer(const struct node_cache *self, struct epoch epoch) {
    struct fragment_id_option latest = node_cache_latest_layout(self, epoch);
    if (latest.some || !self->overflow || !self->overflow->measure0.some)
        return latest;
    struct cache_entry last = self->overflow->measure0.value;
    if (last.epoch.value == epoch.value && cache_space_whole(&self->arena, last.fragment))
        return (struct fragment_id_option){true, last.fragment};
    return (struct fragment_id_option){};
}

// fragment_cache.rs:535-539
bool node_cache_may_answer(const struct node_cache *self, struct epoch epoch) {
    return node_cache_latest_layout(self, epoch).some
           || (self->layouts.at[1].some && self->layouts.at[1].value.epoch.value == epoch.value)
           || self->overflow != nullptr;
}

// fragment_cache.rs:540-564
struct fragment_id_height_proof_pair_option node_cache_lookup(const struct node_cache *self,
                                                              enum solver solver, enum cache_kind kind,
                                                              struct space_id_epoch_pair key) {
    uint32_t tag = cache_entry_tag(solver, key.first);
    struct fragment_id_option found = {};
    if (kind == CACHE_KIND_LAYOUT) {
        found = cache_find_match(self->layouts.at, 2, tag, &key, &self->arena);
        if (!found.some && self->overflow && self->overflow->full)
            found = cache_find_match(self->overflow->full->layouts.at, 2, tag, &key, &self->arena);
    } else {
        if (!self->overflow)
            return (struct fragment_id_height_proof_pair_option){};
        found = cache_find_match(&self->overflow->measure0, 1, tag, &key, &self->arena);
        if (!found.some && self->overflow->full)
            found = cache_find_match(self->overflow->full->measures.at, 3, tag, &key, &self->arena);
    }
    if (!found.some)
        return (struct fragment_id_height_proof_pair_option){};
    struct fragment_id id = found.value;
    return (struct fragment_id_height_proof_pair_option){
        true, {id, fragment_arena_borrow(&self->arena, id)->proof}};
}

// fragment_cache.rs:566-573
void node_cache_store_intrinsic(struct node_cache *self, enum solver solver, struct intrinsic_input key,
                                struct min_max_sizes sizes) {
    node_cache_store_widths(self, solver, key, sizes, false);
}

// fragment_cache.rs:575-607
void node_cache_store_widths(struct node_cache *self, enum solver solver, struct intrinsic_input key,
                             struct min_max_sizes sizes, bool unrecorded) {
    struct compact_intrinsic_entry entry = {compact_intrinsic_key_pack(solver, key), sizes};
    compact_intrinsic_key_set_unrecorded(&entry.key, unrecorded);
    if (!self->intrinsics)
        self->intrinsics = NEW(struct intrinsic_cache);
    struct intrinsic_cache *cache = self->intrinsics;
    if (key.definite_block.some) {
        struct intrinsic_overflow *over = intrinsic_overflow_or_new(cache);
        struct compact_intrinsic_entry_option_list definite = {over->definite.at, 8, 8};
        cache_put_intrinsic(&definite, entry);
    } else if ((cache->indefinite0.some
                && compact_intrinsic_key_equal(&cache->indefinite0.value.key, &entry.key))
               || (!cache->overflow && !cache->indefinite0.some)) {
        cache->indefinite0 = (struct compact_intrinsic_entry_option){true, entry};
    } else {
        struct intrinsic_overflow *over = intrinsic_overflow_or_new(cache);
        struct compact_intrinsic_entry_option_list tail = {over->indefinite.at, 3, 3};
        cache_put_lru_tail_compact_intrinsic_entry(&cache->indefinite0, &tail, entry,
                                                   compact_intrinsic_same_key, nullptr);
    }
}

// fragment_cache.rs:611-637
struct min_max_sizes_bool_pair_option node_cache_widths(const struct node_cache *self, enum solver solver,
                                                        struct intrinsic_input *key) {
    const struct intrinsic_cache *cache = self->intrinsics;
    if (!cache)
        return (struct min_max_sizes_bool_pair_option){};
    struct compact_intrinsic_key asked = compact_intrinsic_key_pack(solver, *key);
    bool one_width = key->max_content_only;
    const struct compact_intrinsic_entry *found = nullptr;
    if (key->definite_block.some) {
        if (!cache->overflow)
            return (struct min_max_sizes_bool_pair_option){};
        found = intrinsic_widths_find(&asked, one_width, cache->overflow->definite.at, 8);
    } else {
        found = intrinsic_widths_find(&asked, one_width, &cache->indefinite0, 1);
        if (!found && cache->overflow)
            found = intrinsic_widths_find(&asked, one_width, cache->overflow->indefinite.at, 3);
    }
    if (!found)
        return (struct min_max_sizes_bool_pair_option){};
    if (one_width)
        key->max_content_only = compact_intrinsic_key_max_content_only(&found->key);
    return (struct min_max_sizes_bool_pair_option){
        true, {found->sizes, compact_intrinsic_key_unrecorded(&found->key)}};
}

// fragment_cache.rs:645-647
struct node_cache *layout_pages_pages_node_cache_cache_for(struct layout_pages_pages_node_cache *self,
                                                           const struct fragment_arena *arena,
                                                           struct node_key node) {
    struct cache_for_context context = {arena, node};
    return layout_pages_pages_node_cache_get_or_insert_with(self, node_key_slot(node), cache_for_make,
                                                            &context);
}

// fragment_cache.rs:648-650
const struct observed_node *layout_pages_pages_node_cache_observation(
    struct layout_pages_pages_node_cache *self, struct node_key node) {
    const struct node_cache *cache = layout_pages_pages_node_cache_get(self, node_key_slot(node));
    return cache ? cache->observed : nullptr;
}

// fragment_cache.rs:651-656
struct observed_node *layout_pages_pages_node_cache_observation_mut(
    struct layout_pages_pages_node_cache *self, struct node_key node) {
    struct node_cache *cache = layout_pages_pages_node_cache_get_mut(self, node_key_slot(node));
    return cache ? cache->observed : nullptr;
}

// fragment_cache.rs:657-662
struct observed_node *layout_pages_pages_node_cache_take_observation(
    struct layout_pages_pages_node_cache *self, struct node_key node) {
    struct node_cache *cache = layout_pages_pages_node_cache_get_mut(self, node_key_slot(node));
    return cache ? TAKE(&cache->observed) : nullptr;
}

// fragment_cache.rs:666-673
void node_cache_drop(struct node_cache *self) {
    if (self->observed)
        observed_node_release_all(self->observed, &self->arena);
    struct fragment_id_list held = node_cache_held(self);
    EACH (id, held)
        fragment_arena_release(&self->arena, *id);
}
