// engine/core/src/order_tree/storage.rs
#include "../core.h"

enum : uint64_t { LOCATION = 9223372036854775808ull };
// The forks one walk records; a longer way is walked again by `Arena::path`.
enum : size_t { RECORDED = 32 };

static struct storage_link_option storage_owned_link(struct passed_list passed, uint64_t stop);

// storage.rs:350-372
// Every fork above the returned link belongs to this writer.
bool storage_arena_path(struct storage_arena *self, size_t *root, uint64_t key, uint64_t stop,
                        struct storage_link *out, struct core_fault *error) {
    struct storage_link link = {.kind = STORAGE_LINK_ROOT};
    size_t index = *root;
    for (;;) {
        // A fork this writer already owns is read once and left where it is.
        const struct storage_slot *slot = storage_arena_index(self, index);
        if (slot->node.kind != CORE_STORAGE_NODE_FORK)
            break;
        uint64_t bit = slot->node.fork.bit;
        struct size_x2 children = slot->node.fork.children;
        if (bit <= stop)
            break;
        size_t side = (key & bit) != 0;
        size_t fork = index;
        if (slot->owners != 1) {
            TRY(storage_arena_unique(self, index, false, &fork, error));
            storage_link_set(link, root, self, fork);
        }
        link = (struct storage_link){.kind = STORAGE_LINK_CHILD, .child = {fork, side}};
        index = children.at[side];
    }
    *out = link;
    return true;
}

// storage.rs:395-407
// The link below every fork above `stop`, where this writer alone holds each of them: what
// `Arena::path` returns, having copied none.
static struct storage_link_option storage_owned_link(struct passed_list passed, uint64_t stop) {
    struct storage_link link = {.kind = STORAGE_LINK_ROOT};
    for (uint32_t i = 0; i < passed.count; i++) {
        const struct passed *p = &passed.at[i];
        if ((uint64_t)1 << p->bit <= stop)
            break;
        if (!p->owned)
            return (struct storage_link_option){};
        link = (struct storage_link){.kind = STORAGE_LINK_CHILD, .child = {p->fork, (size_t)p->side}};
    }
    return (struct storage_link_option){true, link};
}

// storage.rs:410-418
size_t storage_link_get(struct storage_link self, size_t root, struct storage_arena *arena) {
    if (self.kind == STORAGE_LINK_ROOT)
        return root;
    const struct core_storage_node *node = &storage_arena_index(arena, self.child.first)->node;
    if (node->kind != CORE_STORAGE_NODE_FORK)
        UNREACHABLE("internal error: entered unreachable code");
    return node->fork.children.at[self.child.second];
}

// storage.rs:420-428
void storage_link_set(struct storage_link self, size_t *root, struct storage_arena *arena, size_t index) {
    if (self.kind == STORAGE_LINK_ROOT) {
        *root = index;
        return;
    }
    struct core_storage_node *node = &storage_arena_index_mut(arena, self.child.first)->node;
    if (node->kind != CORE_STORAGE_NODE_FORK)
        UNREACHABLE("internal error: entered unreachable code");
    node->fork.children.at[self.child.second] = index;
}

// storage.rs:442-444
void order_pool_give_back(const struct order_pool *self) {
    (void)self;
}

// storage.rs:445-460
bool order_pool_allocate(const struct order_pool *self, struct storage_storage *out,
                         struct core_fault *error) {
    (void)self;
    (void)error;
    struct storage_slot root = {
        .owners = 1,
        .node = {.kind = CORE_STORAGE_NODE_BLOCK, .block = {.first = 0, .second = {}}},
    };
    struct storage_arena arena = {
        .first = root,
        .pages = {.kind = CORE_STORAGE_PAGES_EMPTY},
        .levels = 0,
    };
    *out = (struct storage_storage){.arena = BOX(arena), .root = 0};
    return true;
}

// storage.rs:463-469
struct storage_storage storage_storage_clone(const struct storage_storage *self) {
    storage_arena_retain(self->arena, self->root);
    return (struct storage_storage){.arena = SHARE(self->arena), .root = self->root};
}

// storage.rs:472-476
void storage_storage_drop(struct storage_storage *self) {
    if (self->root != SIZE_MAX)
        storage_arena_release(self->arena, self->root);
}

// storage.rs:479-483
struct order_pool storage_storage_shared_pool(const struct storage_storage *self) {
    (void)self;
    return (struct order_pool){};
}

// storage.rs:507-509
size_t storage_storage_index(const struct storage_storage *self, uint64_t key) {
    return storage_arena_leaf(self->arena, self->root, key);
}

// storage.rs:510-517
const struct order_tree_block *storage_storage_block(const struct storage_storage *self, size_t index) {
    const struct core_storage_node *node = &storage_arena_index(self->arena, index)->node;
    if (node->kind != CORE_STORAGE_NODE_BLOCK)
        UNREACHABLE("internal error: entered unreachable code");
    return &node->block.second;
}

// storage.rs:519-535
bool storage_storage_edit(struct storage_storage *self, uint64_t key, bool for_insert,
                          struct order_tree_block **out, struct core_fault *error) {
    struct storage_link link = {};
    TRY(storage_arena_path(self->arena, &self->root, key, 0, &link, error));
    size_t index = storage_link_get(link, self->root, self->arena);
    size_t next;
    TRY(storage_arena_unique(self->arena, index, for_insert, &next, error));
    if (next != index)
        storage_link_set(link, &self->root, self->arena, next);
    struct storage_slot *slot = storage_arena_index_mut(self->arena, next);
    if (slot->node.kind != CORE_STORAGE_NODE_BLOCK || slot->node.block.first != key)
        UNREACHABLE("internal error: entered unreachable code");
    *out = &slot->node.block.second;
    return true;
}

// storage.rs:537-550
struct u64_option storage_storage_location(const struct storage_storage *self, uint32_t slot) {
    const struct storage_slot *root = storage_arena_index(self->arena, self->root);
    if (root->node.kind == CORE_STORAGE_NODE_BLOCK) {
        EACH (e, root->node.block.second.entries)
            if (e->target.kind == ORDER_TREE_TARGET_ROW && e->target.row.slot == slot)
                return (struct u64_option){true, root->node.block.first};
        return (struct u64_option){};
    }
    size_t leaf = storage_arena_leaf(self->arena, self->root, LOCATION | (uint64_t)slot);
    const struct core_storage_node *node = &storage_arena_index(self->arena, leaf)->node;
    if (node->kind == CORE_STORAGE_NODE_LOCATION && node->location.first == slot)
        return (struct u64_option){true, node->location.second};
    return (struct u64_option){};
}

// storage.rs:552-557
bool storage_storage_put_block(struct storage_storage *self, uint64_t id, struct order_tree_block b,
                               struct core_fault *error) {
    if (id >= LOCATION) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    return storage_storage_put(
        self,
        (struct core_storage_node){.kind = CORE_STORAGE_NODE_BLOCK, .block = {.first = id, .second = b}},
        error);
}

// storage.rs:558-560
bool storage_storage_locate(struct storage_storage *self, uint32_t slot, uint64_t leaf,
                            struct core_fault *error) {
    return storage_storage_put(self,
                               (struct core_storage_node){.kind = CORE_STORAGE_NODE_LOCATION,
                                                          .location = {.first = slot, .second = leaf}},
                               error);
}

// storage.rs:562-564
// Locate a slot that has no locator; `false`, with nothing changed, for one that has.
bool storage_storage_locate_new(struct storage_storage *self, uint32_t slot, uint64_t leaf, bool *out,
                                struct core_fault *error) {
    return storage_storage_place(self,
                                 (struct core_storage_node){.kind = CORE_STORAGE_NODE_LOCATION,
                                                            .location = {.first = slot, .second = leaf}},
                                 false, out, error);
}

// storage.rs:567-569
// Whether the whole order is one block, whose rows need no locators.
bool storage_storage_single(const struct storage_storage *self) {
    return storage_arena_index(self->arena, self->root)->node.kind == CORE_STORAGE_NODE_BLOCK;
}

// storage.rs:570-572
bool storage_storage_put(struct storage_storage *self, struct core_storage_node node,
                         struct core_fault *error) {
    bool placed;
    return storage_storage_place(self, node, true, &placed, error);
}

// storage.rs:575-624
// Put `node` under its key. Where `replace` is unset and the key is held, nothing changes and `false` is returned.
bool storage_storage_place(struct storage_storage *self, struct core_storage_node node, bool replace,
                           bool *out, struct core_fault *error) {
    struct storage_arena *arena = self->arena;
    uint64_t key = core_storage_node_key(&node);
    // One walk finds the key's place and the forks above it. Where this writer holds
    // each of those alone, as it does from its second write of a turn, none is copied
    // and the link is the walk's; otherwise the path is copied by a second walk.
    struct passed_x32 passed = {};
    struct size_size_option_pair walked = storage_arena_walk(arena, self->root, key, &passed);
    size_t leaf = walked.first;
    struct size_option depth = walked.second;
    uint64_t old_key = core_storage_node_key(&storage_arena_index(arena, leaf)->node);
    uint64_t split = key == old_key ? 0 : (uint64_t)1 << (63 - __builtin_clzll(key ^ old_key));
    if (split == 0 && !replace) {
        *out = false;
        return true;
    }
    struct storage_link link = {};
    struct storage_link_option owned = {};
    if (depth.some && depth.value <= RECORDED)
        owned = storage_owned_link((struct passed_list){passed.at, (uint32_t)depth.value, RECORDED}, split);
    if (owned.some) {
        link = owned.value;
    } else {
        TRY(storage_arena_path(arena, &self->root, key, split, &link, error));
    }
    size_t old = storage_link_get(link, self->root, arena);
    if (split == 0 && storage_arena_index(arena, old)->owners == 1) {
        storage_arena_index(arena, old)->node = node;
        *out = true;
        return true;
    }
    size_t fresh;
    TRY(storage_arena_allocate(arena, node, &fresh, error));
    size_t replacement = fresh;
    if (split == 0) {
        storage_arena_release(arena, old);
    } else {
        struct size_x2 children =
            (key & split) == 0 ? (struct size_x2){.at = {fresh, old}} : (struct size_x2){.at = {old, fresh}};
        size_t fork;
        if (!storage_arena_allocate(arena,
                                    (struct core_storage_node){.kind = CORE_STORAGE_NODE_FORK,
                                                               .fork = {.bit = split, .children = children}},
                                    &fork, error)) {
            storage_arena_release(arena, fresh);
            return false;
        }
        replacement = fork;
    }
    storage_link_set(link, &self->root, arena, replacement);
    *out = true;
    return true;
}

// storage.rs:627-633
// Once a leaf is the entire order again it needs no locators.
void storage_storage_keep_block(struct storage_storage *self, uint64_t id) {
    size_t block = storage_arena_leaf(self->arena, self->root, id);
    storage_arena_retain(self->arena, block);
    storage_arena_release(self->arena, self->root);
    self->root = block;
}

// storage.rs:635-637
bool storage_storage_forget_slot(struct storage_storage *self, uint32_t slot, struct core_fault *error) {
    return storage_storage_remove(self, LOCATION | (uint64_t)slot, error);
}

// storage.rs:639-662
bool storage_storage_remove(struct storage_storage *self, uint64_t key, struct core_fault *error) {
    struct storage_arena *arena = self->arena;
    struct storage_link link = {.kind = STORAGE_LINK_ROOT};
    for (;;) {
        size_t at = storage_link_get(link, self->root, arena);
        const struct storage_slot *slot = storage_arena_index(arena, at);
        if (slot->node.kind != CORE_STORAGE_NODE_FORK)
            UNREACHABLE("internal error: entered unreachable code");
        uint64_t bit = slot->node.fork.bit;
        struct size_x2 children = slot->node.fork.children;
        size_t side = (key & bit) != 0;
        if (storage_arena_index(arena, children.at[side])->node.kind != CORE_STORAGE_NODE_FORK) {
            size_t sibling = children.at[1 - side];
            storage_arena_retain(arena, sibling);
            storage_link_set(link, &self->root, arena, sibling);
            storage_arena_release(arena, at);
            return true;
        }
        size_t unique;
        TRY(storage_arena_unique(arena, at, false, &unique, error));
        if (unique != at)
            storage_link_set(link, &self->root, arena, unique);
        link = (struct storage_link){.kind = STORAGE_LINK_CHILD, .child = {unique, side}};
    }
}
