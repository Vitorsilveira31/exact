// layout/api/src/fragment_cache.rs
#include "layout.h"

enum : uint16_t { MAX_CONTENT_ONLY = 1024 };
enum : uint16_t { UNRECORDED = 4096 };

static void cache_retain_slots_cache_entry(struct cache_entry_option_list *head,
                                           struct cache_entry_option_list *tail,
                                           bool (*keep)(void *context, struct cache_entry), void *context);
static void cache_retain_slots_compact_intrinsic_entry(
    struct compact_intrinsic_entry_option_list *head, struct compact_intrinsic_entry_option_list *tail,
    bool (*keep)(void *context, const struct compact_intrinsic_entry *), void *context);
static void node_cache_retain_layouts(struct node_cache *self,
                                      bool (*keep)(void *context, struct cache_entry), void *context);

static bool flag_is_set(uint16_t flags, uint16_t bit) {
    return (flags & bit) != 0;
}

static uint16_t flag_if(bool on, uint16_t bit) {
    return on ? bit : 0;
}

static uint16_t flag_put(uint16_t flags, uint16_t bit, bool on) {
    return (uint16_t)(on ? (flags | bit) : (flags & ~bit));
}

static struct layout_unit_option raw_option(bool some, int32_t raw) {
    if (!some)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, layout_unit_from_raw(raw)};
}

static int32_t option_raw(struct layout_unit_option option) {
    return option.some ? layout_unit_raw(option.value) : 0;
}

// fragment_cache.rs:27-30
uint32_t cache_entry_tag(enum solver solver, struct space_id space) {
    return (((uint32_t)solver + 1) << 28) | space_id_digest(space);
}

// fragment_cache.rs:32-38
struct cache_entry cache_entry_new(enum solver solver, const struct space_id_epoch_pair *key,
                                   struct fragment_id fragment) {
    return (struct cache_entry){
        .epoch = key->second,
        .solver_and_digest = cache_entry_tag(solver, key->first),
        .fragment = fragment,
    };
}

// fragment_cache.rs:41-45
bool cache_entry_matches(struct cache_entry self, uint32_t tag, const struct space_id_epoch_pair *key,
                         const struct fragment_arena *arena) {
    return epoch_equal(self.epoch, key->second) && self.solver_and_digest == tag
           && space_id_equal(fragment_arena_get(arena, self.fragment)->key.first, key->first);
}

// fragment_cache.rs:87-109
struct compact_intrinsic_key compact_intrinsic_key_pack(enum solver solver, struct intrinsic_input key) {
    struct layout_unit_option_x2 none = {};
    if (!layout_unit_option_x2_equal(&key.stretch_fit, &none))
        return (struct compact_intrinsic_key){
            .kind = COMPACT_INTRINSIC_KEY_STRETCH,
            .stretch = {.first = solver, .second = BOX(key)},
        };
    uint16_t flags =
        (uint16_t)solver | flag_if(key.ignore_preferred_inline_size, 1 << 3)
        | flag_if(key.ignore_inline_bounds, 1 << 4) | flag_if(key.percent_basis.at[0].some, 1 << 5)
        | flag_if(key.percent_basis.at[1].some, 1 << 6) | flag_if(key.definite_block.some, 1 << 7)
        | flag_if(key.orthogonal_flow, 1 << 8) | flag_if(key.ignore_preferred_block_size, 1 << 9)
        | flag_if(key.max_content_only, MAX_CONTENT_ONLY) | flag_if(key.fits_nested_table, 1 << 11);
    return (struct compact_intrinsic_key){
        .kind = COMPACT_INTRINSIC_KEY_INLINE,
        .inline_ =
            {
                .epoch = key.epoch,
                .env = key.env,
                .percent_basis = {.at = {option_raw(key.percent_basis.at[0]),
                                         option_raw(key.percent_basis.at[1])}},
                .definite_block = option_raw(key.definite_block),
                .writing = key.writing,
                .flags = flags,
            },
    };
}

// fragment_cache.rs:112-117
bool compact_intrinsic_key_matches(const struct compact_intrinsic_key *self, enum solver solver,
                                   struct intrinsic_input key) {
    if (self->kind == COMPACT_INTRINSIC_KEY_STRETCH)
        return self->stretch.first == solver && intrinsic_input_equal(self->stretch.second, &key);
    struct layout_unit_option_x2 none = {};
    if (!layout_unit_option_x2_equal(&key.stretch_fit, &none))
        return false;
    struct compact_intrinsic_key packed = compact_intrinsic_key_pack(solver, key);
    return compact_intrinsic_key_equal(self, &packed);
}

// fragment_cache.rs:120-125
bool compact_intrinsic_key_max_content_only(const struct compact_intrinsic_key *self) {
    if (self->kind == COMPACT_INTRINSIC_KEY_INLINE)
        return flag_is_set(self->inline_.flags, MAX_CONTENT_ONLY);
    return self->stretch.second->max_content_only;
}

// fragment_cache.rs:128-135
void compact_intrinsic_key_set_max_content_only(struct compact_intrinsic_key *self, bool only) {
    if (self->kind == COMPACT_INTRINSIC_KEY_INLINE)
        self->inline_.flags = flag_put(self->inline_.flags, MAX_CONTENT_ONLY, only);
    else
        self->stretch.second->max_content_only = only;
}

// fragment_cache.rs:138-140
bool compact_intrinsic_key_unrecorded(const struct compact_intrinsic_key *self) {
    return self->kind == COMPACT_INTRINSIC_KEY_INLINE && flag_is_set(self->inline_.flags, UNRECORDED);
}

// fragment_cache.rs:143-147
void compact_intrinsic_key_set_unrecorded(struct compact_intrinsic_key *self, bool unrecorded) {
    if (self->kind == COMPACT_INTRINSIC_KEY_INLINE)
        self->inline_.flags = flag_put(self->inline_.flags, UNRECORDED, unrecorded);
}

// fragment_cache.rs:149-154
struct epoch compact_intrinsic_key_epoch(const struct compact_intrinsic_key *self) {
    if (self->kind == COMPACT_INTRINSIC_KEY_INLINE)
        return self->inline_.epoch;
    return self->stretch.second->epoch;
}

// fragment_cache.rs:157-186
struct intrinsic_input compact_intrinsic_key_unpack_input(const struct compact_intrinsic_key *self) {
    if (self->kind == COMPACT_INTRINSIC_KEY_STRETCH)
        return *self->stretch.second;
    uint16_t flags = self->inline_.flags;
    return (struct intrinsic_input){
        .writing = self->inline_.writing,
        .orthogonal_flow = flag_is_set(flags, 1 << 8),
        .epoch = self->inline_.epoch,
        .env = self->inline_.env,
        .percent_basis = {.at = {raw_option(flag_is_set(flags, 1 << 5), self->inline_.percent_basis.at[0]),
                                 raw_option(flag_is_set(flags, 1 << 6), self->inline_.percent_basis.at[1])}},
        .stretch_fit = {},
        .definite_block = raw_option(flag_is_set(flags, 1 << 7), self->inline_.definite_block),
        .ignore_preferred_inline_size = flag_is_set(flags, 1 << 3),
        .ignore_preferred_block_size = flag_is_set(flags, 1 << 9),
        .ignore_inline_bounds = flag_is_set(flags, 1 << 4),
        .max_content_only = flag_is_set(flags, MAX_CONTENT_ONLY),
        .fits_nested_table = flag_is_set(flags, 1 << 11),
    };
}

// fragment_cache.rs:222-236
struct cache_entry_option cache_put_lru_tail_cache_entry(
    struct cache_entry_option *head, struct cache_entry_option_list *tail, struct cache_entry entry,
    bool (*eq)(void *context, struct cache_entry, struct cache_entry), void *context) {
    uint32_t end = tail->count - 1;
    for (uint32_t i = 0; i < tail->count; i++) {
        if (tail->at[i].some && eq(context, tail->at[i].value, entry)) {
            end = i;
            break;
        }
    }
    struct cache_entry_option evicted = tail->at[end];
    for (uint32_t i = end; i > 0; i--)
        tail->at[i] = tail->at[i - 1];
    tail->at[0] = *head;
    *head = (struct cache_entry_option){true, entry};
    return evicted;
}

// fragment_cache.rs:222-236
struct compact_intrinsic_entry_option cache_put_lru_tail_compact_intrinsic_entry(
    struct compact_intrinsic_entry_option *head, struct compact_intrinsic_entry_option_list *tail,
    struct compact_intrinsic_entry entry,
    bool (*eq)(void *context, const struct compact_intrinsic_entry *, const struct compact_intrinsic_entry *),
    void *context) {
    uint32_t end = tail->count - 1;
    for (uint32_t i = 0; i < tail->count; i++) {
        if (tail->at[i].some && eq(context, &tail->at[i].value, &entry)) {
            end = i;
            break;
        }
    }
    struct compact_intrinsic_entry_option evicted = tail->at[end];
    for (uint32_t i = end; i > 0; i--)
        tail->at[i] = tail->at[i - 1];
    tail->at[0] = *head;
    *head = (struct compact_intrinsic_entry_option){true, entry};
    return evicted;
}

// fragment_cache.rs:238-245
void cache_put_intrinsic(struct compact_intrinsic_entry_option_list *slots,
                         struct compact_intrinsic_entry entry) {
    uint32_t end = slots->count - 1;
    for (uint32_t i = 0; i < slots->count; i++) {
        if (slots->at[i].some && compact_intrinsic_key_equal(&slots->at[i].value.key, &entry.key)) {
            end = i;
            break;
        }
    }
    for (uint32_t i = end; i > 0; i--)
        slots->at[i] = slots->at[i - 1];
    slots->at[0] = (struct compact_intrinsic_entry_option){true, entry};
}

// fragment_cache.rs:249-272
static void cache_retain_slots_cache_entry(struct cache_entry_option_list *head,
                                           struct cache_entry_option_list *tail,
                                           bool (*keep)(void *context, struct cache_entry), void *context) {
    uint32_t next = 0;
    for (uint32_t i = 0; i < head->count + tail->count; i++) {
        struct cache_entry_option *slot = i < head->count ? &head->at[i] : &tail->at[i - head->count];
        if (!slot->some)
            continue;
        if (!keep(context, slot->value)) {
            *slot = (struct cache_entry_option){};
            continue;
        }
        if (next < i) {
            struct cache_entry_option entry = *slot;
            *slot = (struct cache_entry_option){};
            struct cache_entry_option *target =
                next < head->count ? &head->at[next] : &tail->at[next - head->count];
            *target = entry;
        }
        next++;
    }
}

// fragment_cache.rs:249-272
static void cache_retain_slots_compact_intrinsic_entry(
    struct compact_intrinsic_entry_option_list *head, struct compact_intrinsic_entry_option_list *tail,
    bool (*keep)(void *context, const struct compact_intrinsic_entry *), void *context) {
    uint32_t next = 0;
    for (uint32_t i = 0; i < head->count + tail->count; i++) {
        struct compact_intrinsic_entry_option *slot =
            i < head->count ? &head->at[i] : &tail->at[i - head->count];
        if (!slot->some)
            continue;
        if (!keep(context, &slot->value)) {
            *slot = (struct compact_intrinsic_entry_option){};
            continue;
        }
        if (next < i) {
            struct compact_intrinsic_entry_option entry = *slot;
            *slot = (struct compact_intrinsic_entry_option){};
            struct compact_intrinsic_entry_option *target =
                next < head->count ? &head->at[next] : &tail->at[next - head->count];
            *target = entry;
        }
        next++;
    }
}

// Of a slot list, whether every slot is empty.
static bool no_cache_entries(const struct cache_entry_option *at, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (at[i].some)
            return false;
    }
    return true;
}

static bool no_intrinsic_entries(const struct compact_intrinsic_entry_option *at, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (at[i].some)
            return false;
    }
    return true;
}

// fragment_cache.rs:275-284
struct node_cache node_cache_new(const struct fragment_arena *arena, struct node_key node) {
    return (struct node_cache){.arena = fragment_arena_clone(arena), .node = node};
}

// Keeps the layouts and measurements that `keep` names; a dropped one releases its fragment.
struct retain_release {
    bool (*keep)(void *context, struct cache_entry);
    void *context;
    const struct fragment_arena *arena;
};

static bool keep_or_release(void *context, struct cache_entry entry) {
    struct retain_release *r = context;
    bool kept = r->keep(r->context, entry);
    if (!kept)
        fragment_arena_release(r->arena, entry.fragment);
    return kept;
}

// fragment_cache.rs:294-321
// Keeps the layouts and measurements that `keep` names.
static void node_cache_retain_layouts(struct node_cache *self,
                                      bool (*keep)(void *context, struct cache_entry), void *context) {
    struct retain_release release = {keep, context, &self->arena};
    struct cache_entry_option_list head = {self->layouts.at, 2, 2};
    struct cache_entry_option_list tail = {};
    if (!self->overflow) {
        cache_retain_slots_cache_entry(&head, &tail, keep_or_release, &release);
        return;
    }
    struct cache_overflow *over = self->overflow;
    struct cache_entry_option_list measures = {};
    if (over->full) {
        tail = (struct cache_entry_option_list){over->full->layouts.at, 2, 2};
        measures = (struct cache_entry_option_list){over->full->measures.at, 3, 3};
    }
    cache_retain_slots_cache_entry(&head, &tail, keep_or_release, &release);
    struct cache_entry_option_list measure0 = {&over->measure0, 1, 1};
    cache_retain_slots_cache_entry(&measure0, &measures, keep_or_release, &release);
    if (over->full && no_cache_entries(over->full->layouts.at, 2)
        && no_cache_entries(over->full->measures.at, 3))
        over->full = nullptr;
    if (!over->measure0.some && !over->full)
        self->overflow = nullptr;
}

// fragment_cache.rs:285-287
void node_cache_evict_older_epochs(struct node_cache *self, struct epoch epoch) {
    node_cache_evict_epochs(self, epoch, -1);
}

static bool keep_other_fragment(void *context, struct cache_entry entry) {
    const struct fragment_id *id = context;
    return !fragment_id_equal(entry.fragment, *id);
}

// fragment_cache.rs:289-291
void node_cache_forget(struct node_cache *self, struct fragment_id id) {
    node_cache_retain_layouts(self, keep_other_fragment, &id);
}

// Ordering of an epoch against the cut, and which side of the cut stays.
struct evict_cut {
    struct epoch epoch;
    int order;
};

static bool evict_live(const struct evict_cut *cut, struct epoch e) {
    return epoch_compare(e, cut->epoch) != cut->order;
}

static bool layout_live(void *context, struct cache_entry entry) {
    return evict_live(context, entry.epoch);
}

static bool intrinsic_live(void *context, const struct compact_intrinsic_entry *entry) {
    return evict_live(context, compact_intrinsic_key_epoch(&entry->key));
}

// fragment_cache.rs:326-352
void node_cache_evict_epochs(struct node_cache *self, struct epoch epoch, int order) {
    struct evict_cut cut = {epoch, order};
    node_cache_retain_layouts(self, layout_live, &cut);
    struct intrinsic_cache *cache = self->intrinsics;
    if (!cache)
        return;
    struct compact_intrinsic_entry_option_list indefinite = {};
    if (cache->overflow) {
        struct intrinsic_overflow *over = cache->overflow;
        struct compact_intrinsic_entry_option_list definite = {over->definite.at, 8, 8};
        struct compact_intrinsic_entry_option_list none = {};
        cache_retain_slots_compact_intrinsic_entry(&definite, &none, intrinsic_live, &cut);
        indefinite = (struct compact_intrinsic_entry_option_list){over->indefinite.at, 3, 3};
    }
    struct compact_intrinsic_entry_option_list head = {&cache->indefinite0, 1, 1};
    cache_retain_slots_compact_intrinsic_entry(&head, &indefinite, intrinsic_live, &cut);
    if (cache->overflow && no_intrinsic_entries(cache->overflow->indefinite.at, 3)
        && no_intrinsic_entries(cache->overflow->definite.at, 8))
        cache->overflow = nullptr;
    if (!cache->indefinite0.some && !cache->overflow)
        self->intrinsics = nullptr;
}

// Compares a stored entry with the key and tag of the entry being inserted.
struct match_entry {
    uint32_t tag;
    const struct space_id_epoch_pair *key;
    const struct fragment_arena *arena;
};

static bool entry_matches_pair(void *context, struct cache_entry entry, struct cache_entry other) {
    const struct match_entry *m = context;
    (void)other;
    return cache_entry_matches(entry, m->tag, m->key, m->arena);
}

// fragment_cache.rs:355-398
struct fragment_id_option node_cache_insert_slot_slow(struct node_cache *self, enum cache_kind kind,
                                                      const struct space_id_epoch_pair *key,
                                                      struct cache_entry entry) {
    uint32_t tag = entry.solver_and_digest;
    if (!self->overflow)
        self->overflow = NEW(struct cache_overflow);
    struct cache_overflow *over = self->overflow;
    if (kind == CACHE_KIND_LAYOUT) {
        if (!over->full)
            over->full = NEW(struct cache_overflow_full);
        struct cache_overflow_full *full = over->full;
        uint32_t end = 1;
        for (uint32_t i = 0; i < 2; i++) {
            if (full->layouts.at[i].some
                && cache_entry_matches(full->layouts.at[i].value, tag, key, &self->arena)) {
                end = i;
                break;
            }
        }
        struct fragment_id_option old = {full->layouts.at[end].some, full->layouts.at[end].value.fragment};
        for (uint32_t i = end; i > 0; i--)
            full->layouts.at[i] = full->layouts.at[i - 1];
        full->layouts.at[0] = self->layouts.at[1];
        self->layouts.at[1] = self->layouts.at[0];
        self->layouts.at[0] = (struct cache_entry_option){true, entry};
        return old;
    }
    struct match_entry match = {tag, key, &self->arena};
    if (over->measure0.some && cache_entry_matches(over->measure0.value, tag, key, &self->arena)) {
        struct fragment_id_option old = {true, over->measure0.value.fragment};
        over->measure0 = (struct cache_entry_option){true, entry};
        return old;
    }
    if (!over->full && !over->measure0.some) {
        over->measure0 = (struct cache_entry_option){true, entry};
        return (struct fragment_id_option){};
    }
    if (!over->full)
        over->full = NEW(struct cache_overflow_full);
    struct cache_entry_option_list measures = {over->full->measures.at, 3, 3};
    struct cache_entry_option evicted =
        cache_put_lru_tail_cache_entry(&over->measure0, &measures, entry, entry_matches_pair, &match);
    return (struct fragment_id_option){evicted.some, evicted.value.fragment};
}
