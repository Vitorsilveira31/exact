// engine/core/src/slot.rs
#include "core.h"

enum : uint32_t { LIVE = 1 };
enum : uint32_t { FREE_END = 3 };
enum : uint32_t { LINK = FREE_END + 1 };
const struct compact_slot COMPACT_SLOT_NONE = {.slot = UINT32_MAX, .generation = 0};

// The closure of `freeze_removals`: the allocator and the epoch of the revision being frozen.
struct slot_freezer_capture {
    struct slot_allocator *self;
    uint64_t epoch;
};

// slot.rs:21-26
struct slot_id slot_id_initial(uint32_t slot) {
    return (struct slot_id){slot, 0};
}

// slot.rs:28-30
uint64_t slot_id_bits(struct slot_id self) {
    return ((uint64_t)self.generation << 32) | self.slot;
}

// slot.rs:60-65
struct compact_slot compact_slot_some(struct slot_id id) {
    return (struct compact_slot){id.slot, id.generation};
}

// slot.rs:67-72
struct compact_slot compact_slot_from_option(struct slot_id_option id) {
    return id.some ? compact_slot_some(id.value) : COMPACT_SLOT_NONE;
}

// slot.rs:74-83
struct slot_id_option compact_slot_get(struct compact_slot self) {
    if (self.slot == UINT32_MAX)
        return (struct slot_id_option){};
    return (struct slot_id_option){true, {self.slot, self.generation}};
}

// slot.rs:85-87
bool compact_slot_is_some(struct compact_slot self) {
    return self.slot != UINT32_MAX;
}

// slot.rs:89-91
bool compact_slot_is_none(struct compact_slot self) {
    return self.slot == UINT32_MAX;
}

// slot.rs:275-278
void removed_pages_mark(struct removed_pages *self, struct slot_id id) {
    size_t page = id.slot / SLOT_PAGE_SIZE;
    self->value.at[page / 64] |= (uint64_t)1 << (page % 64);
}

// slot.rs:280-287
void removed_pages_drain(struct removed_pages *self, void (*visit)(void *context, size_t), void *context) {
    for (size_t i = 0; i < PAGE_COUNT / 64; i++) {
        while (self->value.at[i]) {
            visit(context, i * 64 + (size_t)__builtin_ctzll(self->value.at[i]));
            self->value.at[i] &= self->value.at[i] - 1;
        }
    }
}

// slot.rs:300-302
uint32_t slot_allocator_mount(const struct slot_allocator *self, struct slot_id id) {
    struct meta_option row = core_slot_pages_meta_get(&self->rows, id.slot);
    if (!row.some)
        UNREACHABLE("live mount");
    return row.value.mount;
}

// slot.rs:303-305
uint32_t slot_allocator_number(const struct slot_allocator *self, struct slot_id id) {
    struct meta_option row = core_slot_pages_meta_get(&self->rows, id.slot);
    if (!row.some)
        UNREACHABLE("live mount");
    return row.value.number;
}

// slot.rs:306-310
bool slot_allocator_contains(const struct slot_allocator *self, struct slot_id id) {
    struct meta_option row = core_slot_pages_meta_get(&self->rows, id.slot);
    return row.some && row.value.generation == id.generation && row.value.membership == LIVE;
}

// The closure of `freeze_removals`: a removed slot joins the batch frozen for this revision.
static void slot_freeze_one(void *context, struct slot_id id) {
    struct slot_freezer_capture *c = context;
    struct slot_allocator *self = c->self;
    struct meta *row = core_slot_pages_meta_get_mut(&self->rows, id.slot);
    if (!row)
        UNREACHABLE("removed slot");
    if (row->membership == 0)
        return;
    row->membership = FREE_END;
    if (self->frozen.some) {
        struct meta *last = core_slot_pages_meta_get_mut(&self->rows, self->frozen.value.last);
        if (!last)
            UNREACHABLE("frozen batch");
        last->membership = id.slot + LINK;
        self->frozen.value.last = id.slot;
        self->frozen.value.epoch = c->epoch;
    } else {
        self->frozen = (struct frozen_option){true, {c->epoch, id.slot + 1, id.slot}};
    }
}

// slot.rs:313-334
// The delta visits removals in slot order. A replacement for a refused
// revision also covers the slots already frozen for that revision.
struct slot_freezer slot_allocator_freeze_removals(struct slot_allocator *self) {
    if (!self->heads.pending.some)
        return (struct slot_freezer){};
    struct slot_freezer_capture *c = BOX(((struct slot_freezer_capture){self, self->heads.pending.value}));
    self->heads.pending = (struct u64_option){};
    return (struct slot_freezer){slot_freeze_one, c};
}

// slot.rs:335-339
void slot_allocator_drain_removed_pages(struct slot_allocator *self, void (*visit)(void *context, size_t),
                                        void *context) {
    if (self->removed)
        removed_pages_drain(&self->removed->at[0], visit, context);
}

// slot.rs:340-346
void slot_allocator_advance_ack(struct slot_allocator *self, uint64_t epoch) {
    if (!self->frozen.some || self->frozen.value.epoch > epoch)
        return;
    struct frozen batch = self->frozen.value;
    self->frozen = (struct frozen_option){};
    struct meta *row = core_slot_pages_meta_get_mut(&self->rows, batch.last);
    if (!row)
        UNREACHABLE("frozen batch");
    row->membership = FREE_END + (self->heads.ready.some ? self->heads.ready.value : 0);
    self->heads.ready = (struct u32_option){true, batch.first_plus_one};
}

// slot.rs:347-357
bool slot_allocator_write(struct slot_allocator *self, uint32_t slot, struct meta value,
                          struct txn_journal *journal, struct core_fault *error) {
    if (!core_slot_pages_meta_get(&self->rows, slot).some) {
        TRY(txn_journal_reserve_one(journal, error));
        TRY(core_slot_pages_meta_ensure(&self->rows, slot, error));
        txn_journal_record(journal, (struct journal_undo){.kind = JOURNAL_UNDO_META_PAGE, .meta_page = slot});
    }
    struct meta *row = core_slot_pages_meta_get_mut(&self->rows, slot);
    if (!row) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    TRY(txn_journal_before_meta(journal, slot, *row, error));
    *row = value;
    return true;
}

// slot.rs:358-411
bool slot_allocator_allocate(struct slot_allocator *self, struct txn_journal *journal, struct slot_id *out,
                             struct core_fault *error) {
    TRY(txn_journal_before_heads(journal, self->heads, error));
    // Reuse cancelled, never-published slots before acknowledged batches.
    struct u32_option *head = self->heads.free.some ? &self->heads.free : &self->heads.ready;
    uint32_t slot;
    if (head->some) {
        slot = head->value - 1;
        struct meta_option row = core_slot_pages_meta_get(&self->rows, slot);
        if (!row.some || row.value.membership < FREE_END) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
            return false;
        }
        uint32_t next = row.value.membership - FREE_END;
        *head = next ? (struct u32_option){true, next} : (struct u32_option){};
    } else {
        slot = self->heads.next;
        if (slot >= SLOT_LIMIT) {
            *error = (struct core_fault){.kind = CORE_FAULT_ALLOCATION_REFUSED};
            return false;
        }
        self->heads.next += 1;
    }
    struct meta meta = {};
    struct meta_option old = core_slot_pages_meta_get(&self->rows, slot);
    if (old.some)
        meta = old.value;
    if (self->heads.released_mounts) {
        uint32_t top = self->heads.released_mounts - 1;
        self->heads.released_mounts = top;
        struct meta_option cell = core_slot_pages_meta_get(&self->rows, top);
        if (!cell.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
            return false;
        }
        meta.mount = cell.value.released_mount;
    } else {
        meta.mount = 1;
    }
    if (meta.generation == 0) {
        meta.number = slot + 1;
    } else {
        if (self->heads.issued == UINT32_MAX) {
            *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
            return false;
        }
        uint32_t issued = self->heads.issued + 1;
        if (issued > UINT32_MAX - SLOT_LIMIT) {
            *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
            return false;
        }
        meta.number = SLOT_LIMIT + issued;
        self->heads.issued = issued;
    }
    meta.membership = LIVE;
    TRY(slot_allocator_write(self, slot, meta, journal, error));
    *out = (struct slot_id){slot, meta.generation};
    return true;
}

// slot.rs:412-418
bool slot_allocator_recycle(struct slot_allocator *self, struct slot_id id, struct txn_journal *journal,
                            struct core_fault *error) {
    return slot_allocator_release(self, id, (struct u64_option){}, journal, error);
}

// slot.rs:419-427
bool slot_allocator_quarantine_slot(struct slot_allocator *self, struct slot_id id, uint64_t removal_epoch,
                                    struct txn_journal *journal, struct core_fault *error) {
    if (!removal_epoch) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PHASE};
        return false;
    }
    return slot_allocator_release(self, id, (struct u64_option){true, removal_epoch}, journal, error);
}

// slot.rs:428-468
bool slot_allocator_release(struct slot_allocator *self, struct slot_id id, struct u64_option epoch,
                            struct txn_journal *journal, struct core_fault *error) {
    struct meta_option found = core_slot_pages_meta_get(&self->rows, id.slot);
    if (!found.some || found.value.generation != id.generation || found.value.membership != LIVE) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    struct meta meta = found.value;
    TRY(txn_journal_before_heads(journal, self->heads, error));
    if (meta.mount != UINT32_MAX) {
        uint32_t next = meta.mount + 1;
        uint32_t top = self->heads.released_mounts;
        if (top == id.slot) {
            meta.released_mount = next;
        } else {
            struct meta_option top_row = core_slot_pages_meta_get(&self->rows, top);
            if (!top_row.some) {
                *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
                return false;
            }
            struct meta cell = top_row.value;
            cell.released_mount = next;
            TRY(slot_allocator_write(self, top, cell, journal, error));
        }
        self->heads.released_mounts += 1;
    }
    meta.membership = 0;
    if (id.generation != UINT32_MAX) {
        meta.generation = id.generation + 1;
        if (epoch.some) {
            self->heads.pending = (struct u64_option){true, epoch.value};
            meta.membership = WAITING;
        } else {
            meta.membership = FREE_END + (self->heads.free.some ? self->heads.free.value : 0);
            self->heads.free = (struct u32_option){true, id.slot + 1};
        }
    }
    if (!self->removed)
        self->removed = BOX(((struct removed_pages_x1){}));
    removed_pages_mark(&self->removed->at[0], id);
    return slot_allocator_write(self, id.slot, meta, journal, error);
}
