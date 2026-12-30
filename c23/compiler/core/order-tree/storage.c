// engine/core/src/order_tree/storage.rs
#include "../core.h"

enum : uint64_t { LOCATION = 9223372036854775808ull };
enum : size_t { RADIX = 16 };
enum : size_t { RECORDED = 32 };

static void core_storage_pages_vacate(struct core_storage_pages *self, size_t index, uint32_t level);
static struct size_x2_option storage_arena_release_one(struct storage_arena *self, size_t index);

// The ones from the lowest bit up, and the zeros; `trailing_ones` and `trailing_zeros` of Rust.
static uint32_t storage_trailing_ones(uint64_t bits) {
    return bits == UINT64_MAX ? 64 : (uint32_t)__builtin_ctzll(~bits);
}

static uint32_t storage_trailing_zeros(uint64_t bits) {
    return bits ? (uint32_t)__builtin_ctzll(bits) : 64;
}

// storage.rs:19-25
uint64_t core_storage_node_key(const struct core_storage_node *self) {
    switch (self->kind) {
    case CORE_STORAGE_NODE_BLOCK:
        return self->block.first;
    case CORE_STORAGE_NODE_LOCATION:
        return LOCATION | self->location.first;
    default:
        UNREACHABLE("storage node key");
    }
}

// storage.rs:61-66
bool core_storage_pages_branch(struct core_storage_pages *out, struct core_fault *error) {
    (void)error;
    struct core_storage_pages *children = allocate(RADIX * sizeof *children);
    *out = (struct core_storage_pages){
        .kind = CORE_STORAGE_PAGES_BRANCH,
        .branch = {.full = 0, .children = {children, RADIX, RADIX}},
    };
    return true;
}

// storage.rs:68-74
bool core_storage_pages_full(const struct core_storage_pages *self) {
    switch (self->kind) {
    case CORE_STORAGE_PAGES_EMPTY:
        return false;
    case CORE_STORAGE_PAGES_LEAF:
        return (size_t)__builtin_popcountll(self->leaf.used) == self->leaf.slots.room;
    case CORE_STORAGE_PAGES_BRANCH:
        return self->branch.full == UINT16_MAX;
    }
    UNREACHABLE("storage pages kind");
}

// storage.rs:76-113
bool core_storage_pages_insert(struct core_storage_pages *self, uint32_t level, size_t prefix,
                               struct storage_slot slot, size_t *out, struct core_fault *error) {
    switch (self->kind) {
    case CORE_STORAGE_PAGES_EMPTY: {
        if (level == 0) {
            // The first pages hold one, two, four, ... slots. Larger
            // orders allocate at most one fixed-width page at a time.
            size_t room = (size_t)1 << (prefix < 6 ? prefix : 6);
            struct storage_slot_list slots = {.at = allocate(room * sizeof *slots.at), .room = room};
            PUSH(&slots, slot);
            *self = (struct core_storage_pages){.kind = CORE_STORAGE_PAGES_LEAF,
                                                .leaf = {.used = 1, .slots = slots}};
            *out = prefix * STORAGE_WIDTH;
            return true;
        }
        struct core_storage_pages branch;
        TRY(core_storage_pages_branch(&branch, error));
        size_t index;
        TRY(core_storage_pages_insert(&branch, level, prefix, slot, &index, error));
        *self = branch;
        *out = index;
        return true;
    }
    case CORE_STORAGE_PAGES_LEAF: {
        uint32_t i = storage_trailing_ones(self->leaf.used);
        if (i == self->leaf.slots.count)
            PUSH(&self->leaf.slots, slot);
        else
            self->leaf.slots.at[i] = slot;
        self->leaf.used |= (uint64_t)1 << i;
        *out = prefix * STORAGE_WIDTH + i;
        return true;
    }
    case CORE_STORAGE_PAGES_BRANCH: {
        uint32_t i = storage_trailing_ones(self->branch.full);
        struct core_storage_pages *child = &self->branch.children.at[i];
        size_t index;
        TRY(core_storage_pages_insert(child, level - 1, prefix * RADIX + i, slot, &index, error));
        if (core_storage_pages_full(child))
            self->branch.full |= (uint16_t)(1u << i);
        *out = index;
        return true;
    }
    }
    UNREACHABLE("storage pages kind");
}

// storage.rs:115-129
bool core_storage_pages_grow(struct core_storage_pages *self, uint32_t *levels, struct storage_slot slot,
                             size_t *out, struct core_fault *error) {
    if (!core_storage_pages_full(self))
        return core_storage_pages_insert(self, *levels, 0, slot, out, error);
    struct core_storage_pages branch;
    TRY(core_storage_pages_branch(&branch, error));
    struct core_storage_pages *children = branch.branch.children.at;
    TRY(core_storage_pages_insert(&children[1], *levels, 1, slot, out, error));
    branch.branch.full = 1 | (uint16_t)(core_storage_pages_full(&children[1]) << 1);
    children[0] = TAKE(self);
    *self = branch;
    *levels += 1;
    return true;
}

// storage.rs:131-133
size_t core_storage_pages_child(size_t index, uint32_t level) {
    return ((index / STORAGE_WIDTH) >> (4 * (level - 1))) & (RADIX - 1);
}

// storage.rs:135-143
struct storage_slot *core_storage_pages_slot(const struct core_storage_pages *self, size_t index,
                                             uint32_t level) {
    switch (self->kind) {
    case CORE_STORAGE_PAGES_LEAF:
        return &self->leaf.slots.at[index % STORAGE_WIDTH];
    case CORE_STORAGE_PAGES_BRANCH:
        return core_storage_pages_slot(&self->branch.children.at[core_storage_pages_child(index, level)],
                                       index, level - 1);
    case CORE_STORAGE_PAGES_EMPTY:
        break;
    }
    UNREACHABLE("storage pages slot");
}

// storage.rs:145-153
struct storage_slot *core_storage_pages_slot_mut(struct core_storage_pages *self, size_t index,
                                                 uint32_t level) {
    switch (self->kind) {
    case CORE_STORAGE_PAGES_LEAF:
        return &self->leaf.slots.at[index % STORAGE_WIDTH];
    case CORE_STORAGE_PAGES_BRANCH:
        return core_storage_pages_slot_mut(&self->branch.children.at[core_storage_pages_child(index, level)],
                                           index, level - 1);
    case CORE_STORAGE_PAGES_EMPTY:
        break;
    }
    UNREACHABLE("storage pages slot");
}

// storage.rs:155-172
static void core_storage_pages_vacate(struct core_storage_pages *self, size_t index, uint32_t level) {
    bool empty = false;
    switch (self->kind) {
    case CORE_STORAGE_PAGES_LEAF:
        self->leaf.used &= ~((uint64_t)1 << (index % STORAGE_WIDTH));
        empty = self->leaf.used == 0;
        break;
    case CORE_STORAGE_PAGES_BRANCH: {
        size_t i = core_storage_pages_child(index, level);
        core_storage_pages_vacate(&self->branch.children.at[i], index, level - 1);
        self->branch.full &= (uint16_t)~(1u << i);
        empty = true;
        for (uint32_t c = 0; c < self->branch.children.count; c++) {
            if (self->branch.children.at[c].kind != CORE_STORAGE_PAGES_EMPTY) {
                empty = false;
                break;
            }
        }
        break;
    }
    case CORE_STORAGE_PAGES_EMPTY:
        UNREACHABLE("storage pages vacate");
    }
    if (empty)
        *self = (struct core_storage_pages){};
}

// storage.rs:174-183
void core_storage_pages_trim(struct core_storage_pages *self, uint32_t *levels) {
    while (self->kind == CORE_STORAGE_PAGES_BRANCH) {
        struct core_storage_pages_list children = self->branch.children;
        for (uint32_t c = 1; c < children.count; c++)
            if (children.at[c].kind != CORE_STORAGE_PAGES_EMPTY)
                return;
        *self = TAKE(&children.at[0]);
        *levels -= 1;
    }
    *levels = 0;
}

// storage.rs:200-205
struct storage_slot *storage_arena_index(struct storage_arena *self, size_t index) {
    if (index == 0)
        return &self->first;
    return core_storage_pages_slot(&self->pages, index - 1, self->levels);
}

// storage.rs:208-213
struct storage_slot *storage_arena_index_mut(struct storage_arena *self, size_t index) {
    if (index == 0)
        return &self->first;
    return core_storage_pages_slot_mut(&self->pages, index - 1, self->levels);
}

// storage.rs:217-220
void storage_arena_retain(struct storage_arena *self, size_t index) {
    size_t *owners = &storage_arena_index_mut(self, index)->owners;
    if (*owners == SIZE_MAX)
        panic(TEXT("live directory references"));
    *owners += 1;
}

// storage.rs:222-238
static struct size_x2_option storage_arena_release_one(struct storage_arena *self, size_t index) {
    struct storage_slot *slot = storage_arena_index_mut(self, index);
    size_t remaining = slot->owners - 1;
    slot->owners = remaining;
    if (remaining != 0)
        return (struct size_x2_option){};
    struct core_storage_node node =
        REPLACE(&slot->node, (struct core_storage_node){.kind = CORE_STORAGE_NODE_FREE});
    if (index != 0) {
        core_storage_pages_vacate(&self->pages, index - 1, self->levels);
        core_storage_pages_trim(&self->pages, &self->levels);
    }
    if (node.kind == CORE_STORAGE_NODE_FORK)
        return (struct size_x2_option){true, node.fork.children};
    return (struct size_x2_option){};
}

// storage.rs:240-246
void storage_arena_release(struct storage_arena *self, size_t index) {
    struct size_x2_option children = storage_arena_release_one(self, index);
    if (children.some)
        for (size_t i = 0; i < 2; i++)
            storage_arena_release(self, children.value.at[i]);
}

// storage.rs:262-272
bool storage_arena_allocate(struct storage_arena *self, struct core_storage_node node, size_t *out,
                            struct core_fault *error) {
    struct storage_slot slot = {.owners = 1, .node = node};
    if (self->first.owners == 0) {
        self->first = slot;
        *out = 0;
        return true;
    }
    size_t index;
    TRY(core_storage_pages_grow(&self->pages, &self->levels, slot, &index, error));
    *out = index + 1;
    return true;
}

// storage.rs:274-310
bool storage_arena_unique(struct storage_arena *self, size_t index, bool for_insert, size_t *out,
                          struct core_fault *error) {
    if (storage_arena_index(self, index)->owners == 1) {
        *out = index;
        return true;
    }
    const struct core_storage_node *node = &storage_arena_index(self, index)->node;
    if (node->kind == CORE_STORAGE_NODE_FREE)
        UNREACHABLE("storage node copy");
    struct core_storage_node copy = *node;
    if (node->kind == CORE_STORAGE_NODE_BLOCK)
        TRY(order_tree_copy_entries(node->block.second.entries, for_insert, &copy.block.second.entries,
                                    error));
    size_t created;
    TRY(storage_arena_allocate(self, copy, &created, error));
    const struct storage_slot *made = storage_arena_index(self, created);
    if (made->node.kind == CORE_STORAGE_NODE_FORK)
        for (size_t i = 0; i < 2; i++)
            storage_arena_retain(self, made->node.fork.children.at[i]);
    storage_arena_release(self, index);
    *out = created;
    return true;
}

// storage.rs:312-317
size_t storage_arena_leaf(struct storage_arena *self, size_t index, uint64_t key) {
    const struct core_storage_node *node = &storage_arena_index(self, index)->node;
    while (node->kind == CORE_STORAGE_NODE_FORK) {
        index = node->fork.children.at[(key & node->fork.bit) != 0];
        node = &storage_arena_index(self, index)->node;
    }
    return index;
}

// The leaf `key` leads to, as [`Arena::leaf`] finds it, and how many forks the way
// passed, each recorded in `passed`; no count where the way is longer than a walk
// records.
// storage.rs:322-347
struct size_size_option_pair storage_arena_walk(struct storage_arena *self, size_t index, uint64_t key,
                                                struct passed_x32 *passed) {
    struct size_option depth = {true, 0};
    for (;;) {
        const struct storage_slot *slot = storage_arena_index(self, index);
        if (slot->node.kind != CORE_STORAGE_NODE_FORK)
            return (struct size_size_option_pair){index, depth};
        uint64_t bit = slot->node.fork.bit;
        struct size_x2 children = slot->node.fork.children;
        bool side = (key & bit) != 0;
        if (depth.some && depth.value < RECORDED && index <= UINT32_MAX) {
            passed->at[depth.value] = (struct passed){
                .fork = (uint32_t)index,
                .bit = (uint8_t)storage_trailing_zeros(bit),
                .side = side,
                .owned = slot->owners == 1,
            };
            depth.value += 1;
        } else {
            depth.some = false;
        }
        index = children.at[side];
    }
}
