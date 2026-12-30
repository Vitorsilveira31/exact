// contract/types/src/frame.rs
#include "types.h"

enum : uint32_t { EMPTY_SLOT = 4294967295u };
enum : size_t { FRAME_FRAME_INDEXED = 16 };

static uint64_t frame_fnv1a(struct u8_list bytes);
static void name_index_insert_if_absent(struct name_index *self, struct slice_ref_types_ty_triple_list names,
                                        size_t pos);

// frame.rs:14-21
static uint64_t frame_fnv1a(struct u8_list bytes) {
    uint64_t hash = 0xcbf29ce484222325;
    EACH (b, bytes) {
        hash ^= *b;
        hash *= 0x100000001b3;
    }
    return hash;
}

// frame.rs:24-33
struct name_index name_index_build(struct slice_ref_types_ty_triple_list names) {
    size_t capacity = 1;
    while (capacity < (size_t)names.count * 2)
        capacity *= 2;
    struct name_index index = {};
    for (size_t i = 0; i < capacity; i++)
        PUSH(&index.slots, EMPTY_SLOT);
    for (size_t pos = 0; pos < names.count; pos++)
        name_index_insert_if_absent(&index, names, pos);
    return index;
}

// frame.rs:37-47
size_t name_index_slot(const struct name_index *self, struct slice_ref_types_ty_triple_list names,
                       struct slice name) {
    size_t mask = self->slots.count - 1;
    size_t slot = (size_t)frame_fnv1a((struct u8_list){(uint8_t *)name.at, name.length, name.length}) & mask;
    for (;;) {
        uint32_t entry = self->slots.at[slot];
        if (entry == EMPTY_SLOT || slice_equal(names.at[entry].first, name))
            return slot;
        slot = (slot + 1) & mask;
    }
}

// frame.rs:49-54
static void name_index_insert_if_absent(struct name_index *self, struct slice_ref_types_ty_triple_list names,
                                        size_t pos) {
    size_t slot = name_index_slot(self, names, names.at[pos].first);
    if (self->slots.at[slot] == EMPTY_SLOT)
        self->slots.at[slot] = (uint32_t)pos;
}

// frame.rs:71-77
struct frame_frame frame_frame_new(struct slice_ref_types_ty_triple_list names, bool region) {
    return (struct frame_frame){.names = names, .region = region};
}

// frame.rs:81-88
struct size_option frame_frame_find(struct frame_frame *self, struct slice name) {
    if (self->names.count < FRAME_FRAME_INDEXED) {
        for (uint32_t i = 0; i < self->names.count; i++)
            if (slice_equal(self->names.at[i].first, name))
                return (struct size_option){true, i};
        return (struct size_option){};
    }
    if (!self->index.some)
        self->index = (struct name_index_option){true, name_index_build(self->names)};
    const struct name_index *index = &self->index.value;
    uint32_t entry = index->slots.at[name_index_slot(index, self->names, name)];
    if (entry == EMPTY_SLOT)
        return (struct size_option){};
    return (struct size_option){true, entry};
}

// frame.rs:92-102
void frame_frame_push_name(struct frame_frame *self, struct slice_ref_types_ty_triple entry) {
    size_t pos = self->names.count;
    PUSH(&self->names, entry);
    if (!self->index.some)
        return;
    if (self->names.count > self->index.value.slots.count / 2)
        self->index.value = name_index_build(self->names);
    else
        name_index_insert_if_absent(&self->index.value, self->names, pos);
}
