// engine/core/src/directory.rs: a sparse directory from a number to a value, written once for every
// type of value. Nibbles decrease along a path, so a lookup takes at most sixteen steps. A copy of a
// directory shares its nodes, and a write copies only the shared nodes on its path.
#include "directory.h"

enum directory_node_kind : uint8_t {
    NODE_ENTRY,  // one value
    NODE_BITS,   // 64 keys without values
    NODE_LEAF,   // small values, in ascending order of their keys
    NODE_BRANCH, // children, in ascending order of their nibbles
};
struct directory_node {
    enum directory_node_kind kind;
    uint8_t shift; // where a branch's nibble starts
    uint16_t mask; // the occupied nibbles of a leaf or branch
    uint64_t key;  // of an entry; otherwise the bits that every key below shares
    union {
        uint64_t bits;
        char *values;
        struct directory_node **children;
    };
};

static bool packed(const struct directory_type *type) {
    return type->size && type->size <= 32 && !type->clone;
}

static uint32_t nibble(uint64_t key, uint8_t shift) {
    return key >> shift & 15;
}
static uint64_t prefix_of(uint64_t key, uint8_t shift) {
    return shift >= 60 ? 0 : key & ~(uint64_t)0 << (shift + 4);
}
static uint32_t count_below(uint16_t mask, uint32_t nibble) {
    return (uint32_t)__builtin_popcount(mask & ((1u << nibble) - 1));
}
// The nibble that tells two keys apart.
static uint8_t split_shift(const struct directory_type *type, uint64_t a, uint64_t b) {
    int base = type->size ? 0 : 6;
    return (uint8_t)(base + (63 - __builtin_clzll(a ^ b) - base) / 4 * 4);
}

static void clone_values(const struct directory_type *type, char *to, const char *from, uint32_t count) {
    if (!type->clone)
        memcpy(to, from, (size_t)count * type->size);
    else
        for (uint32_t i = 0; i < count; i++)
            type->clone(to + (size_t)i * type->size, from + (size_t)i * type->size);
}

// The arrays of a node have room for the next power of two.
static uint32_t room_for(uint32_t count) {
    return count < 2 ? 2 : 1u << (32 - __builtin_clz(count - 1));
}
// The array `at` of `count` elements with a gap at `index`.
static void *open_gap(void *at, uint32_t count, uint32_t index, size_t size) {
    char *items = at;
    if (count == room_for(count)) {
        items = allocate(room_for(count + 1) * size);
        memcpy(items, at, count * size);
    }
    memmove(items + (index + 1) * size, items + index * size, (count - index) * size);
    return items;
}
static void close_gap(void *at, uint32_t count, uint32_t index, size_t size) {
    memmove((char *)at + index * size, (char *)at + (index + 1) * size, (count - index - 1) * size);
}

static struct directory_node *single(const struct directory_type *type, uint64_t key, const void *value) {
    if (!type->size)
        return BOX(((struct directory_node){.kind = NODE_BITS, .key = key & ~(uint64_t)63, .bits = (uint64_t)1 << (key & 63)}));
    struct directory_node *node = allocate(sizeof *node + type->size);
    *node = (struct directory_node){.kind = NODE_ENTRY, .key = key, .values = (char *)(node + 1)};
    memcpy(node->values, value, type->size);
    return node;
}

static struct directory_node *fork(uint8_t shift, uint64_t a_key, struct directory_node *a, uint64_t b_key,
                                   struct directory_node *b) {
    uint32_t na = nibble(a_key, shift), nb = nibble(b_key, shift);
    struct directory_node **children = allocate(2 * sizeof *children);
    children[na > nb] = a;
    children[nb > na] = b;
    return BOX(((struct directory_node){.kind = NODE_BRANCH,
                                        .shift = shift,
                                        .mask = (uint16_t)(1u << na | 1u << nb),
                                        .key = prefix_of(a_key, shift),
                                        .children = children}));
}

// The node at `place`, copied first when something else shares it.
static struct directory_node *own(const struct directory_type *type, struct directory_node **place) {
    const struct directory_node *node = *place;
    if (!is_shared(node))
        return *place;
    if (node->kind == NODE_ENTRY) {
        struct directory_node *copy = single(type, node->key, node->values);
        clone_values(type, copy->values, node->values, 1);
        return *place = copy;
    }
    struct directory_node *copy = BOX(*node);
    uint32_t count = (uint32_t)__builtin_popcount(node->mask);
    if (node->kind == NODE_LEAF) {
        copy->values = allocate((size_t)room_for(count) * type->size);
        clone_values(type, copy->values, node->values, count);
    } else if (node->kind == NODE_BRANCH) {
        copy->children = allocate(room_for(count) * sizeof *copy->children);
        for (uint32_t i = 0; i < count; i++)
            copy->children[i] = SHARE(node->children[i]);
    }
    return *place = copy;
}

// The child or value of a key in a node that holds its nibble; `index` is its position.
static bool covers(const struct directory_node *node, uint64_t key, uint32_t *index) {
    uint8_t shift = node->kind == NODE_BRANCH ? node->shift : 0;
    uint32_t at = nibble(key, shift);
    *index = count_below(node->mask, at);
    return prefix_of(key, shift) == node->key && node->mask >> at & 1;
}

void *directory_find(const struct directory_node *node, uint64_t key, uint32_t size) {
    uint32_t index;
    while (node)
        switch (node->kind) {
        case NODE_ENTRY:
            return node->key == key ? node->values : nullptr;
        case NODE_BITS:
            return node->key == (key & ~(uint64_t)63) && node->bits >> (key & 63) & 1 ? (void *)node : nullptr;
        case NODE_LEAF:
            return covers(node, key, &index) ? node->values + (size_t)index * size : nullptr;
        case NODE_BRANCH:
            if (!covers(node, key, &index))
                return nullptr;
            node = node->children[index];
        }
    return nullptr;
}

void *directory_find_owned(const struct directory_type *type, struct directory_node **place, uint64_t key) {
    if (is_shared(*place) && !directory_find(*place, key, type->size))
        return nullptr;
    uint32_t index;
    while (*place) {
        struct directory_node *node = own(type, place);
        switch (node->kind) {
        case NODE_ENTRY:
            return node->key == key ? node->values : nullptr;
        case NODE_BITS:
            return directory_find(node, key, 0);
        case NODE_LEAF:
            return covers(node, key, &index) ? node->values + (size_t)index * type->size : nullptr;
        case NODE_BRANCH:
            if (!covers(node, key, &index))
                return nullptr;
            place = &node->children[index];
        }
    }
    return nullptr;
}

void directory_put(const struct directory_type *type, struct directory_node **place, uint64_t key, const void *value) {
    if (!*place) {
        *place = single(type, key, value);
        return;
    }
    if (!type->size && is_shared(*place) && directory_find(*place, key, 0))
        return;
    for (;;) {
        struct directory_node *node = *place;
        uint32_t index;
        uint64_t part = key; // of the key, that a node's `key` is compared with
        if (node->kind == NODE_ENTRY && node->key == key) {
            if (is_shared(node))
                *place = single(type, key, value);
            else
                memcpy(node->values, value, type->size);
            return;
        }
        if (node->kind == NODE_BITS) {
            part = key & ~(uint64_t)63;
            if (node->key == part) {
                own(type, place)->bits |= (uint64_t)1 << (key & 63);
                return;
            }
        } else if (node->kind != NODE_ENTRY) {
            bool there = covers(node, key, &index);
            uint8_t shift = node->kind == NODE_BRANCH ? node->shift : 0;
            part = prefix_of(key, shift);
            if (node->key == part) {
                node = own(type, place);
                uint32_t count = (uint32_t)__builtin_popcount(node->mask);
                if (node->kind == NODE_LEAF) {
                    if (!there)
                        node->values = open_gap(node->values, count, index, type->size);
                    memcpy(node->values + (size_t)index * type->size, value, type->size);
                } else if (!there) {
                    node->children = open_gap(node->children, count, index, sizeof *node->children);
                    node->children[index] = single(type, key, value);
                } else {
                    place = &node->children[index];
                    continue;
                }
                node->mask |= (uint16_t)(1u << nibble(key, shift));
                return;
            }
        }
        uint8_t shift = split_shift(type, node->key, part);
        if (packed(type) && !shift && node->kind == NODE_ENTRY) {
            uint32_t old = nibble(node->key, 0), new = nibble(key, 0);
            char *values = allocate(2 * (size_t)type->size);
            memcpy(values + (old > new) * type->size, node->values, type->size);
            memcpy(values + (new > old) * type->size, value, type->size);
            *place = BOX(((struct directory_node){.kind = NODE_LEAF,
                                                  .mask = (uint16_t)(1u << old | 1u << new),
                                                  .key = prefix_of(key, 0),
                                                  .values = values}));
        } else {
            *place = fork(shift, node->key, node, key, single(type, key, value));
        }
        return;
    }
}

// Takes a key out of the node at `place`. True when nothing is left of the node.
static bool erase(const struct directory_type *type, struct directory_node **place, uint64_t key) {
    struct directory_node *node = *place;
    uint32_t index;
    if (node->kind == NODE_ENTRY)
        return node->key == key;
    if (node->kind == NODE_BITS) {
        if (!directory_find(node, key, 0))
            return false;
        if (!(node->bits & (node->bits - 1)))
            return true;
        own(type, place)->bits &= ~((uint64_t)1 << (key & 63));
        return false;
    }
    if (!covers(node, key, &index))
        return false;
    uint32_t count = (uint32_t)__builtin_popcount(node->mask);
    uint16_t bit = (uint16_t)(1u << nibble(key, node->kind == NODE_BRANCH ? node->shift : 0));
    if (node->kind == NODE_LEAF) {
        node = own(type, place);
        close_gap(node->values, count, index, type->size);
        node->mask &= (uint16_t)~bit;
        if (count == 2)
            *place = single(type, node->key | (uint32_t)__builtin_ctz(node->mask), node->values);
        return false;
    }
    if (is_shared(node) && !directory_find(node->children[index], key, type->size))
        return false;
    node = own(type, place);
    if (erase(type, &node->children[index], key)) {
        close_gap(node->children, count, index, sizeof *node->children);
        node->mask &= (uint16_t)~bit;
        if (count == 2)
            *place = node->children[0];
    }
    return false;
}

void directory_drop(const struct directory_type *type, struct directory_node **root, uint64_t key) {
    if (*root && erase(type, root, key))
        *root = nullptr;
}

void directory_each(const struct directory_node *node, uint32_t size,
                       void (*visit)(void *context, uint64_t key, void *value), void *context) {
    if (!node)
        return;
    uint32_t count = (uint32_t)__builtin_popcount(node->mask);
    switch (node->kind) {
    case NODE_ENTRY:
        visit(context, node->key, node->values);
        break;
    case NODE_BITS:
        for (uint64_t bits = node->bits; bits; bits &= bits - 1)
            visit(context, node->key | (uint32_t)__builtin_ctzll(bits), nullptr);
        break;
    case NODE_LEAF: {
        uint32_t mask = node->mask;
        for (uint32_t i = 0; i < count; i++, mask &= mask - 1)
            visit(context, node->key | (uint32_t)__builtin_ctz(mask), node->values + (size_t)i * size);
        break;
    }
    case NODE_BRANCH:
        for (uint32_t i = 0; i < count; i++)
            directory_each(node->children[i], size, visit, context);
    }
}

void directory_merge(const struct directory_type *type, struct directory_node **place, struct directory_node *new) {
    struct directory_node *held = *place;
    if (held == new)
        return;
    int level = held->kind == NODE_BRANCH ? held->shift : -1, next = new->kind == NODE_BRANCH ? new->shift : -1;
    if (held->key != new->key) {
        uint8_t shift = split_shift(type, held->key, new->key);
        if (shift > (level > next ? level : next)) {
            *place = fork(shift, held->key, held, new->key, SHARE(new));
            return;
        }
    }
    if (level > next) {
        uint32_t index;
        bool there = covers(held, new->key, &index);
        held = own(type, place);
        if (there) {
            directory_merge(type, &held->children[index], new);
            return;
        }
        held->children = open_gap(held->children, (uint32_t)__builtin_popcount(held->mask), index, sizeof *held->children);
        held->children[index] = SHARE(new);
        held->mask |= (uint16_t)(1u << nibble(new->key, held->shift));
    } else if (new->kind == NODE_BRANCH) {
        for (uint32_t i = 0; i < (uint32_t)__builtin_popcount(new->mask); i++)
            directory_merge(type, place, new->children[i]);
    } else {
        *place = SHARE(new);
    }
}

DIRECTORY_CLONED(bucket, struct bucket, bucket_clone(from))
DIRECTORY_CLONE(bucket)
DIRECTORY_DEFAULT(bucket)
DIRECTORY_GET_MUT(bucket, struct bucket)
DIRECTORY_PUT(bucket, struct bucket)
DIRECTORY_REMOVE(bucket)

DIRECTORY_CLONED(child_order, struct child_order, child_order_clone(from))
DIRECTORY_CLONE(child_order)
DIRECTORY_DEFAULT(child_order)
DIRECTORY_GET_PLACE(child_order, struct child_order)
DIRECTORY_PUT(child_order, struct child_order)
DIRECTORY_REMOVE(child_order)

DIRECTORY_CLONED(collection_group, struct collection_group, collection_group_clone(from))
DIRECTORY_CLONE(collection_group)
DIRECTORY_DEFAULT(collection_group)
DIRECTORY_GET_PLACE(collection_group, struct collection_group)
DIRECTORY_GET_MUT(collection_group, struct collection_group)
DIRECTORY_PUT(collection_group, struct collection_group)
DIRECTORY_REMOVE(collection_group)

DIRECTORY_CLONED(counted_order_tree, struct counted_order_tree, counted_order_tree_clone(from))
DIRECTORY_CLONE(counted_order_tree)
DIRECTORY_DEFAULT(counted_order_tree)
DIRECTORY_GET_PLACE(counted_order_tree, struct counted_order_tree)
DIRECTORY_REMOVE(counted_order_tree)
bool directory_directory_counted_order_tree_get_or_insert_with(
    struct directory_directory_counted_order_tree *self, uint64_t key,
    bool (*make)(void *context, struct counted_order_tree *out, struct core_fault *error), void *context,
    struct counted_order_tree **out, struct core_fault *error) {
    if (!directory_find(self->value, key, sizeof(struct counted_order_tree))) {
        struct counted_order_tree made;
        TRY(make(context, &made, error));
        directory_put(&counted_order_tree_type, &self->value, key, &made);
    }
    *out = directory_find_owned(&counted_order_tree_type, &self->value, key);
    return true;
}

DIRECTORY_CLONED(demand_cell_id_list, struct demand_cell_id_list, demand_cell_id_list_clone(*from))
DIRECTORY_DEFAULT(demand_cell_id_list)
DIRECTORY_GET(demand_cell_id_list, struct demand_cell_id_list, struct demand_cell_id_list_option)
DIRECTORY_PUT(demand_cell_id_list, struct demand_cell_id_list)
DIRECTORY_REMOVE(demand_cell_id_list)

DIRECTORY_CLONED(extended, struct extended, extended_clone(from))
DIRECTORY_CLONE(extended)
DIRECTORY_DEFAULT(extended)
DIRECTORY_GET_PLACE(extended, struct extended)
DIRECTORY_PUT(extended, struct extended)
DIRECTORY_REMOVE(extended)

DIRECTORY_CLONED(forest_window_shared, struct forest_window *, SHARE(*from))
DIRECTORY_CLONE(forest_window_shared)
DIRECTORY_DEFAULT(forest_window_shared)
DIRECTORY_IS_EMPTY(forest_window_shared)
DIRECTORY_REMOVE(forest_window_shared)

DIRECTORY_CLONED(keyed_row, struct keyed_row, keyed_row_clone(from))
DIRECTORY_CLONE(keyed_row)
DIRECTORY_DEFAULT(keyed_row)
DIRECTORY_IS_EMPTY(keyed_row)
DIRECTORY_GET_PLACE(keyed_row, struct keyed_row)
DIRECTORY_GET_MUT(keyed_row, struct keyed_row)
DIRECTORY_PUT(keyed_row, struct keyed_row)
DIRECTORY_REMOVE(keyed_row)

DIRECTORY_CLONED(name_bucket, struct name_bucket, name_bucket_clone(from))
DIRECTORY_CLONE(name_bucket)
DIRECTORY_DEFAULT(name_bucket)
DIRECTORY_GET_PLACE(name_bucket, struct name_bucket)
DIRECTORY_GET_MUT(name_bucket, struct name_bucket)
DIRECTORY_PUT(name_bucket, struct name_bucket)
DIRECTORY_REMOVE(name_bucket)

DIRECTORY_CLONED(properties_field_plan_value_option_pair_list, struct properties_field_plan_value_option_pair_list, properties_field_plan_value_option_pair_list_clone(*from))
DIRECTORY_CLONE(properties_field_plan_value_option_pair_list)
DIRECTORY_DEFAULT(properties_field_plan_value_option_pair_list)
DIRECTORY_IS_EMPTY(properties_field_plan_value_option_pair_list)
DIRECTORY_GET(properties_field_plan_value_option_pair_list, struct properties_field_plan_value_option_pair_list, struct properties_field_plan_value_option_pair_list_option)
DIRECTORY_GET_MUT(properties_field_plan_value_option_pair_list, struct properties_field_plan_value_option_pair_list)
DIRECTORY_PUT(properties_field_plan_value_option_pair_list, struct properties_field_plan_value_option_pair_list)
DIRECTORY_REMOVE(properties_field_plan_value_option_pair_list)
// Keeps the entries that are here and splices in those of `incoming`, which win.
void directory_directory_properties_field_plan_value_option_pair_list_overlay(
    struct directory_directory_properties_field_plan_value_option_pair_list *self,
    struct directory_directory_properties_field_plan_value_option_pair_list incoming) {
    if (!self->value)
        self->value = incoming.value;
    else if (incoming.value)
        directory_merge(DIRECTORY_TYPE(properties_field_plan_value_option_pair_list), &self->value, incoming.value);
}

DIRECTORY_PLAIN(size, size_t)
DIRECTORY_CLONE(size)
DIRECTORY_DEFAULT(size)
DIRECTORY_GET(size, size_t, struct size_option)
DIRECTORY_GET_MUT(size, size_t)
DIRECTORY_PUT(size, size_t)
DIRECTORY_REMOVE(size)
DIRECTORY_ITER(size, size_t, struct u64_size_pair, *value)

DIRECTORY_CLONED(size_set_shared, struct size_set *, SHARE(*from))
DIRECTORY_CLONE(size_set_shared)
DIRECTORY_DEFAULT(size_set_shared)
DIRECTORY_IS_EMPTY(size_set_shared)
DIRECTORY_GET_POINTER(size_set_shared, struct size_set *)
DIRECTORY_PUT(size_set_shared, struct size_set *)
DIRECTORY_REMOVE(size_set_shared)

DIRECTORY_PLAIN(slot_id, struct slot_id)
DIRECTORY_CLONE(slot_id)
DIRECTORY_DEFAULT(slot_id)
DIRECTORY_IS_EMPTY(slot_id)
DIRECTORY_GET(slot_id, struct slot_id, struct slot_id_option)
DIRECTORY_PUT(slot_id, struct slot_id)
DIRECTORY_REMOVE(slot_id)
DIRECTORY_ITER(slot_id, struct slot_id, struct u64_slot_id_pair, *value)

DIRECTORY_CLONED(slot_id_slice_option_bool_triple, struct slot_id_slice_option_bool_triple, slot_id_slice_option_bool_triple_clone(from))
DIRECTORY_CLONE(slot_id_slice_option_bool_triple)
DIRECTORY_DEFAULT(slot_id_slice_option_bool_triple)
DIRECTORY_GET_PLACE(slot_id_slice_option_bool_triple, struct slot_id_slice_option_bool_triple)
DIRECTORY_GET_MUT(slot_id_slice_option_bool_triple, struct slot_id_slice_option_bool_triple)
DIRECTORY_PUT(slot_id_slice_option_bool_triple, struct slot_id_slice_option_bool_triple)
DIRECTORY_ITER(slot_id_slice_option_bool_triple, struct slot_id_slice_option_bool_triple, struct u64_slot_id_slice_option_bool_triple_ref_pair, value)

DIRECTORY_PLAIN(u32, uint32_t)
DIRECTORY_CLONE(u32)
DIRECTORY_DEFAULT(u32)
DIRECTORY_GET(u32, uint32_t, struct u32_option)
DIRECTORY_GET_MUT(u32, uint32_t)
DIRECTORY_PUT(u32, uint32_t)
DIRECTORY_REMOVE(u32)

DIRECTORY_CLONE(u32_range)

DIRECTORY_PLAIN(u64, uint64_t)
DIRECTORY_DEFAULT(u64)
DIRECTORY_GET(u64, uint64_t, struct u64_option)
DIRECTORY_GET_MUT(u64, uint64_t)
DIRECTORY_PUT(u64, uint64_t)

static const struct directory_type unit_type = {};
DIRECTORY_CLONE(unit)
DIRECTORY_DEFAULT(unit)
DIRECTORY_IS_EMPTY(unit)
DIRECTORY_REMOVE(unit)
void directory_directory_unit_put(struct directory_directory_unit *self, uint64_t key) {
    directory_put(&unit_type, &self->value, key, nullptr);
}
static void push_key(void *keys, uint64_t key, void *) {
    PUSH((struct u64_list *)keys, key);
}
struct u64_list directory_directory_unit_iter(const struct directory_directory_unit *self) {
    struct u64_list keys = {};
    directory_each(self->value, 0, push_key, &keys);
    return keys;
}

DIRECTORY_CLONED(window_window, struct window_window, window_window_clone(from))
DIRECTORY_CLONE(window_window)
DIRECTORY_DEFAULT(window_window)
DIRECTORY_GET_PLACE(window_window, struct window_window)
DIRECTORY_REMOVE(window_window)
