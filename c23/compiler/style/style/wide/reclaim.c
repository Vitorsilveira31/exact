// kernel/style/src/style/wide/reclaim.rs
#include "../../style.h"

enum : uint32_t { SLOT_BITS = 12 };
enum : uint16_t { SLOT_MASK = 4095 };
enum : size_t { LOW = 1024 };

static void reclaim_table_holder_gone(struct reclaim_table *self, uint64_t on);
static void reclaim_table_compact_map_text_key_u16(struct text_key_u16_map *map, bool force);
static void reclaim_table_compact_map_u64_size(struct u64_size_map *map, bool force);
static void reclaim_table_compact_map_u64_u64(struct u64_u64_map *map, bool force);
static void reclaim_table_compact_map_u64_wide_mark_box(struct u64_wide_mark_box_map *map, bool force);
static uint64_t reclaim_table_register(struct reclaim_table *self, struct wide_mark mark);

// reclaim.rs:145-145
thread_local struct registry_option RECLAIM_TABLE;

// reclaim.rs:147-149, the table that `table()` locks: a `LazyLock`, filled on first use.
static struct reclaim_table *reclaim_global(void) {
    if (!RECLAIM_TABLE.some) {
        clear_at_end(&RECLAIM_TABLE, sizeof RECLAIM_TABLE);
        RECLAIM_TABLE = (struct registry_option){true, {}};
    }
    return &RECLAIM_TABLE.value.slots;
}

// reclaim.rs:69-71
struct slice text_key_borrow(const struct text_key *self) {
    return self->value->text;
}

// reclaim.rs:75-77
bool text_key_equal(const struct text_key *self, const struct text_key *other) {
    return slice_equal(self->value->text, other->value->text);
}

// reclaim.rs:147-149
bool reclaim_table(struct reclaim_table **out) {
    *out = reclaim_global();
    return true;
}

// reclaim.rs:170-172
uint16_t reclaim_id(uint16_t slot, uint8_t generation) {
    return (uint16_t)(slot | (generation << SLOT_BITS));
}

// reclaim.rs:175-180
struct wide_value *reclaim_table_get(const struct reclaim_table *self, uint16_t id) {
    uint16_t index = id & SLOT_MASK;
    if (index >= self->slots.count)
        return nullptr;
    const struct reclaim_slot *slot = &self->slots.at[index];
    if (slot->generation != id >> SLOT_BITS)
        return nullptr;
    return slot->value;
}

// reclaim.rs:182-184
size_t reclaim_table_available(const struct reclaim_table *self) {
    return self->free.count + (WIDE_CAP - self->slots.count);
}

// reclaim.rs:186-194
void reclaim_table_mint(struct reclaim_table *self, uint16_t slot) {
    reclaim_table_tick(self);
    self->slots.at[slot].minted = self->interns;
    // The compiler has one thread, and its id is 1.
    const uint64_t me = 1;
    if (u64_size_map_has(self->holder_threads, me)) {
        bool fresh;
        uint64_t *batch = u64_u64_map_entry(&self->batches, me, &fresh);
        if (fresh)
            *batch = self->interns;
    }
}

// reclaim.rs:196-201
void reclaim_table_tick(struct reclaim_table *self) {
    self->interns += 1;
    if (self->interns % GRACE == 0)
        self->stirred = true;
}

// reclaim.rs:211-219
// A holder `on` made went: with its last, `on`'s batch closes.
static void reclaim_table_holder_gone(struct reclaim_table *self, uint64_t on) {
    size_t *n = u64_size_map_get(self->holder_threads, on);
    if (!n)
        return;
    *n -= 1;
    if (*n == 0) {
        u64_size_map_remove(&self->holder_threads, on, nullptr);
        u64_u64_map_remove(&self->batches, on, nullptr);
    }
}

// reclaim.rs:221-230
// The arena keeps the memory until the compile ends, so a smaller capacity changes no result.
static void reclaim_table_compact_map_text_key_u16(struct text_key_u16_map *map, bool force) {
    (void)map;
    (void)force;
}

// reclaim.rs:221-230
static void reclaim_table_compact_map_u64_size(struct u64_size_map *map, bool force) {
    (void)map;
    (void)force;
}

// reclaim.rs:221-230
static void reclaim_table_compact_map_u64_u64(struct u64_u64_map *map, bool force) {
    (void)map;
    (void)force;
}

// reclaim.rs:221-230
static void reclaim_table_compact_map_u64_wide_mark_box(struct u64_wide_mark_box_map *map, bool force) {
    (void)map;
    (void)force;
}

// reclaim.rs:233-269
struct u16_option reclaim_table_intern_by(struct reclaim_table *self, struct slice text,
                                          struct wide_value (*make)(void *context, struct slice),
                                          void *context) {
    struct wide_value key = {.text = text};
    uint16_t *known = text_key_u16_map_get(self->by_text, (struct text_key){&key});
    if (known) {
        reclaim_table_mint(self, *known);
        return (struct u16_option){true, reclaim_id(*known, self->slots.at[*known].generation)};
    }
    if (reclaim_table_available(self) <= LOW)
        reclaim_table_sweep(self);
    uint16_t slot;
    if (self->free.count) {
        slot = *POP(&self->free);
    } else if (self->slots.count < WIDE_CAP) {
        PUSH(&self->slots, {});
        slot = (uint16_t)(self->slots.count - 1);
    } else {
        reclaim_table_refuse(self, text);
        return (struct u16_option){};
    }
    struct wide_value *value = BOX(make(context, text));
    self->told = false;
    struct reclaim_slot *s = &self->slots.at[slot];
    s->value = SHARE(value);
    text_key_u16_map_put(&self->by_text, (struct text_key){value}, slot);
    RECLAIM_TABLE.value.live = self->by_text.count;
    reclaim_table_mint(self, slot);
    return (struct u16_option){true, reclaim_id(slot, s->generation)};
}

// The sweep keeps the smallest first intern of an open batch, not before `span`.
static void reclaim_fold_batch(uint64_t *recent, uint64_t began, uint64_t span) {
    uint64_t floor = began - 1;
    if (floor < span)
        floor = span;
    if (floor < *recent)
        *recent = floor;
}

// reclaim.rs:275-306
void reclaim_table_sweep(struct reclaim_table *self) {
    if (!self->stirred || self->holders.count == 0)
        return;
    self->stirred = false;
    struct wide_mark held = wide_mark_default();
    EACH (e, self->holders) {
        wide_mark_union(&held, e->value);
    }
    uint64_t span = self->interns > RECLAIM_SPAN ? self->interns - RECLAIM_SPAN : 0;
    uint64_t recent = self->interns > GRACE ? self->interns - GRACE : 0;
    EACH (e, self->batches) {
        reclaim_fold_batch(&recent, e->value, span);
    }
    EACH (e, self->opened) {
        reclaim_fold_batch(&recent, e->value, span);
    }
    size_t freed = 0;
    for (uint32_t i = 0; i < self->slots.count; i++) {
        struct reclaim_slot *s = &self->slots.at[i];
        if (!s->value || wide_mark_has(&held, (uint16_t)i) || s->minted > recent)
            continue;
        text_key_u16_map_remove(&self->by_text, (struct text_key){s->value}, nullptr);
        freed++;
        s->value = nullptr;
        s->generation = (s->generation + 1) & 0x0f;
        PUSH(&self->free, (uint16_t)i);
    }
    if (freed > 0)
        reclaim_table_compact_map_text_key_u16(&self->by_text, freed >= 64);
}

// reclaim.rs:311-320
void reclaim_table_refuse(struct reclaim_table *self, struct slice text) {
    self->refusals += 1;
    reclaim_table_tick(self);
    if (!self->told) {
        self->told = true;
        style_diagnostic(format(
            "exact: the wide colour table is full ({} colours held); {} refused, and the row keeps its value "
            "(LLP 1121 stage 4)",
            WIDE_CAP, text));
    }
}

// reclaim.rs:322-328
static uint64_t reclaim_table_register(struct reclaim_table *self, struct wide_mark mark) {
    self->next_holder += 1;
    u64_wide_mark_box_map_put(&self->holders, self->next_holder, BOX(mark));
    self->stirred = true;
    return self->next_holder;
}

// reclaim.rs:346-348
struct wide_mark wide_mark_default(void) {
    return (struct wide_mark){};
}

// reclaim.rs:396-399
bool wide_mark_has(const struct wide_mark *self, uint16_t slot) {
    return (self->value.at[slot / 64] & ((uint64_t)1 << (slot % 64))) != 0;
}

// reclaim.rs:402-406
void wide_mark_union(struct wide_mark *self, const struct wide_mark *other) {
    for (size_t i = 0; i < WIDE_CAP / 64; i++)
        self->value.at[i] |= other->value.at[i];
}

// reclaim.rs:459-470
void holder_drop(struct holder *self) {
    struct reclaim_table *t = reclaim_global();
    u64_wide_mark_box_map_remove(&t->holders, self->id, nullptr);
    if (self->thread.some)
        reclaim_table_holder_gone(t, self->thread.value);
    t->stirred = true;
}

// reclaim.rs:512-523
struct keep keep_clone(const struct keep *self) {
    if (!self->_held.some)
        return (struct keep){};
    struct reclaim_table *t = reclaim_global();
    uint64_t id = UINT64_MAX;
    struct wide_mark **mark = u64_wide_mark_box_map_get(t->holders, self->_held.value.id);
    if (mark)
        id = reclaim_table_register(t, **mark);
    return (struct keep){{true, {id, {}}}};
}

// reclaim.rs:527-529
bool keep_equal(const struct keep *self, const struct keep *arg1) {
    (void)self;
    (void)arg1;
    return true;
}

// Ids already reported; a compile begins with none.
static thread_local struct u16_list SEEN;

// reclaim.rs:548-566
void reclaim_stale(uint16_t id) {
    bool first = true;
    EACH (s, SEEN) {
        if (*s == id) {
            first = false;
            break;
        }
    }
    if (first) {
        if (!SEEN.at)
            clear_at_end(&SEEN, sizeof SEEN);
        PUSH(&SEEN, id);
        style_diagnostic(
            format("exact: wide colour 0x{:04x} read after its slot was reclaimed: a holder its mark missed "
                   "(LLP 1121 stage 4)",
                   id));
    }
    panic(format("wide colour 0x{:04x} read after its slot was reclaimed: a holder the mark missed", id));
}
