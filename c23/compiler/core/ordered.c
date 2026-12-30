// engine/core/src/ordered.rs: a persistent map in the order of its keys. A copy shares every node, and
// a write copies only the shared nodes on its path. The tree is an AVL tree, so its height stays under
// 1.45 log2(n + 2).
#include "ordered.h"

static struct ordered_node *new_node(const struct ordered_type *type, const void *key, const void *value) {
    struct ordered_node *node = allocate(sizeof *node + type->key + type->value);
    node->height = 1;
    memcpy(ordered_key(node), key, type->key);
    if (type->value)
        memcpy(ordered_value(node, type), value, type->value);
    return node;
}

// The node at `place`, copied first when something else shares it.
static struct ordered_node *own(const struct ordered_type *type, struct ordered_node **place) {
    const struct ordered_node *node = *place;
    if (!is_shared(node))
        return *place;
    struct ordered_node *copy = new_node(type, ordered_key(node), ordered_value(node, type));
    if (type->clone)
        type->clone(ordered_value(copy, type), ordered_value(node, type));
    copy->height = node->height;
    copy->left = SHARE(node->left);
    copy->right = SHARE(node->right);
    return *place = copy;
}

static uint64_t height(const struct ordered_node *node) {
    return node ? node->height : 0;
}
static void fix(struct ordered_node *node) {
    uint64_t left = height(node->left), right = height(node->right);
    node->height = 1 + (left > right ? left : right);
}

static void rotate_right(const struct ordered_type *type, struct ordered_node **root) {
    struct ordered_node *node = own(type, root), *left = own(type, &node->left);
    node->left = left->right;
    fix(node);
    left->right = node;
    fix(left);
    *root = left;
}
static void rotate_left(const struct ordered_type *type, struct ordered_node **root) {
    struct ordered_node *node = own(type, root), *right = own(type, &node->right);
    node->right = right->left;
    fix(node);
    right->left = node;
    fix(right);
    *root = right;
}
static void balance(const struct ordered_type *type, struct ordered_node **root) {
    struct ordered_node *node = own(type, root);
    fix(node);
    uint64_t left = height(node->left), right = height(node->right);
    if (left > right + 1) {
        if (height(node->left->left) < height(node->left->right))
            rotate_left(type, &node->left);
        rotate_right(type, root);
    } else if (right > left + 1) {
        if (height(node->right->right) < height(node->right->left))
            rotate_right(type, &node->right);
        rotate_left(type, root);
    }
}

const struct ordered_node *ordered_find(const struct ordered_type *type, const struct ordered_node *root,
                                        const void *key) {
    while (root) {
        int order = type->compare(key, ordered_key(root));
        if (!order)
            break;
        root = order < 0 ? root->left : root->right;
    }
    return root;
}

bool ordered_insert(const struct ordered_type *type, struct ordered_node **root, const void *key,
                    const void *value) {
    if (!*root) {
        *root = new_node(type, key, value);
        return true;
    }
    struct ordered_node *node = own(type, root);
    int order = type->compare(key, ordered_key(node));
    if (!order) {
        if (type->value)
            memcpy(ordered_value(node, type), value, type->value);
        return false;
    }
    bool added = ordered_insert(type, order < 0 ? &node->left : &node->right, key, value);
    if (added)
        balance(type, root);
    return added;
}

// Takes the least node of a tree that is not empty.
static struct ordered_node *take_least(const struct ordered_type *type, struct ordered_node **root) {
    struct ordered_node *node = own(type, root);
    if (!node->left) {
        *root = node->right;
        return node;
    }
    struct ordered_node *least = take_least(type, &node->left);
    balance(type, root);
    return least;
}

static void remove_present(const struct ordered_type *type, struct ordered_node **root, const void *key) {
    struct ordered_node *node = own(type, root);
    int order = type->compare(key, ordered_key(node));
    if (order) {
        remove_present(type, order < 0 ? &node->left : &node->right, key);
        balance(type, root);
    } else if (!node->left || !node->right) {
        *root = node->left ? node->left : node->right;
    } else {
        struct ordered_node *left = node->left, *right = node->right;
        struct ordered_node *least = take_least(type, &right);
        least->left = left;
        least->right = right;
        *root = least;
        balance(type, root);
    }
}

bool ordered_remove(const struct ordered_type *type, struct ordered_node **root, const void *key) {
    if (!ordered_find(type, *root, key))
        return false;
    remove_present(type, root, key);
    return true;
}

bool ordered_each(const struct ordered_type *type, const struct ordered_node *root, const void *from,
                  bool (*visit)(void *context, const void *key, void *value), void *context) {
    for (; root; root = root->right) {
        // Everything before a key that is before `from` is before it too.
        if (from && type->compare(ordered_key(root), from) < 0)
            continue;
        if (ordered_each(type, root->left, from, visit, context)
            || visit(context, ordered_key(root), ordered_value(root, type)))
            return true;
    }
    return false;
}

// ---- The maps of this crate ---------------------------------------------------------------------

ORDERED_CLONED(size_ordered_ordered_slice_unit, size_t, size, struct ordered_ordered_slice_unit, ordered_ordered_slice_unit_clone(from))
ORDERED_CLONE(size_ordered_ordered_slice_unit)
ORDERED_DEFAULT(size_ordered_ordered_slice_unit)
ORDERED_CONTAINS_KEY(size_ordered_ordered_slice_unit, size_t, size)
ORDERED_ENTRY(ordered_ordered_size_ordered_ordered_slice_unit_get_key_value_size, size_ordered_ordered_slice_unit, size_t, struct ordered_ordered_slice_unit, struct size_ordered_ordered_slice_unit_ref_pair_option, value)
ORDERED_GET_PLACE(ordered_ordered_size_ordered_ordered_slice_unit_get_size, size_ordered_ordered_slice_unit, size_t, struct ordered_ordered_slice_unit)
ORDERED_INSERT(size_ordered_ordered_slice_unit, size_t, struct ordered_ordered_slice_unit)
ORDERED_REMOVE(size_ordered_ordered_slice_unit, size_t, size)
ORDERED_PAIRS(size_ordered_ordered_slice_unit, size_t, struct ordered_ordered_slice_unit, struct size_ordered_ordered_slice_unit_ref_pair, value)
ORDERED_PUSH_KEY(size_ordered_ordered_slice_unit, size_t, struct size_list)
ORDERED_ITER(size_ordered_ordered_slice_unit, struct size_ordered_ordered_slice_unit_ref_pair)
ORDERED_KEYS(size_ordered_ordered_slice_unit, keys, size_t, struct size_list)

ORDERED_CLONED(slice_instances_frame_plan_value_shared, struct slice, slice, struct instances_frame_plan_value *, SHARE(*from))
ORDERED_CLONE(slice_instances_frame_plan_value_shared)
ORDERED_DEFAULT(slice_instances_frame_plan_value_shared)
ORDERED_IS_EMPTY(slice_instances_frame_plan_value_shared)
ORDERED_LEN(slice_instances_frame_plan_value_shared)
ORDERED_CONTAINS_KEY(slice_instances_frame_plan_value_shared, struct slice, slice)
ORDERED_ENTRY(ordered_ordered_slice_instances_frame_plan_value_shared_get_key_value_slice, slice_instances_frame_plan_value_shared, struct slice, struct instances_frame_plan_value *, struct slice_instances_frame_plan_value_shared_pair_option, *value)
ORDERED_GET_POINTER(ordered_ordered_slice_instances_frame_plan_value_shared_get_slice, slice_instances_frame_plan_value_shared, struct slice, struct instances_frame_plan_value *)
ORDERED_INSERT(slice_instances_frame_plan_value_shared, struct slice, struct instances_frame_plan_value *)
ORDERED_REMOVE(slice_instances_frame_plan_value_shared, struct slice, slice)
ORDERED_PAIRS(slice_instances_frame_plan_value_shared, struct slice, struct instances_frame_plan_value *, struct slice_instances_frame_plan_value_shared_pair, *value)
ORDERED_ITER(slice_instances_frame_plan_value_shared, struct slice_instances_frame_plan_value_shared_pair)
ORDERED_FOR_EACH(slice_instances_frame_plan_value_shared, struct slice, struct instances_frame_plan_value *, struct instances_frame_plan_value *, *value)
ORDERED_FOR_EACH_FROM(slice_instances_frame_plan_value_shared, struct slice, slice, struct instances_frame_plan_value *, struct instances_frame_plan_value *, *value)

ORDERED_PLAIN(slice_size, struct slice, slice, size_t)
ORDERED_CLONE(slice_size)
ORDERED_DEFAULT(slice_size)
ORDERED_ENTRY(core_ordered_ordered_slice_size_get_key_value_slice, slice_size, struct slice, size_t, struct slice_size_pair_option, *value)
ORDERED_GET(core_ordered_ordered_slice_size_get_slice, slice_size, struct slice, size_t, struct size_option)
ORDERED_INSERT(slice_size, struct slice, size_t)
ORDERED_REMOVE(slice_size, struct slice, slice)

ORDERED_PLAIN(slice_slot_id, struct slice, slice, struct slot_id)
ORDERED_CLONE(slice_slot_id)
ORDERED_DEFAULT(slice_slot_id)
ORDERED_ENTRY(ordered_ordered_slice_slot_id_get_key_value_slice, slice_slot_id, struct slice, struct slot_id, struct slice_slot_id_pair_option, *value)
ORDERED_GET(ordered_ordered_slice_slot_id_get_slice, slice_slot_id, struct slice, struct slot_id, struct slot_id_option)
ORDERED_INSERT(slice_slot_id, struct slice, struct slot_id)
ORDERED_REMOVE(slice_slot_id, struct slice, slice)
ORDERED_PAIRS(slice_slot_id, struct slice, struct slot_id, struct slice_slot_id_pair, *value)
ORDERED_RANGE_FROM(slice_slot_id, struct slice, struct slice_slot_id_pair)

ORDERED_CLONED(slice_u32_instances_context_plan_value_pair, struct slice, slice, struct u32_instances_context_plan_value_pair, u32_instances_context_plan_value_pair_clone(from))
ORDERED_CLONE(slice_u32_instances_context_plan_value_pair)
ORDERED_DEFAULT(slice_u32_instances_context_plan_value_pair)
ORDERED_IS_EMPTY(slice_u32_instances_context_plan_value_pair)
ORDERED_LEN(slice_u32_instances_context_plan_value_pair)
ORDERED_CONTAINS_KEY(slice_u32_instances_context_plan_value_pair, struct slice, slice)
ORDERED_ENTRY(ordered_ordered_slice_u32_instances_context_plan_value_pair_get_key_value_slice, slice_u32_instances_context_plan_value_pair, struct slice, struct u32_instances_context_plan_value_pair, struct slice_u32_instances_context_plan_value_pair_ref_pair_option, value)
ORDERED_GET_PLACE(ordered_ordered_slice_u32_instances_context_plan_value_pair_get_slice, slice_u32_instances_context_plan_value_pair, struct slice, struct u32_instances_context_plan_value_pair)
ORDERED_INSERT(slice_u32_instances_context_plan_value_pair, struct slice, struct u32_instances_context_plan_value_pair)
ORDERED_REMOVE(slice_u32_instances_context_plan_value_pair, struct slice, slice)
ORDERED_FOR_EACH(slice_u32_instances_context_plan_value_pair, struct slice, struct u32_instances_context_plan_value_pair, const struct u32_instances_context_plan_value_pair *, value)
ORDERED_FOR_EACH_FROM(slice_u32_instances_context_plan_value_pair, struct slice, slice, struct u32_instances_context_plan_value_pair, const struct u32_instances_context_plan_value_pair *, value)

static const struct ordered_type slice_unit_type = {sizeof(struct slice), 0, ordered_compare_slice, nullptr};
ORDERED_CLONE(slice_unit)
ORDERED_DEFAULT(slice_unit)
ORDERED_IS_EMPTY(slice_unit)
ORDERED_LEN(slice_unit)
bool ordered_ordered_slice_unit_insert(struct ordered_ordered_slice_unit *self, struct slice key) {
    bool added = ordered_insert(&slice_unit_type, &self->root, &key, nullptr);
    self->len += added;
    return added;
}
ORDERED_REMOVE(slice_unit, struct slice, slice)
ORDERED_PUSH_KEY(slice_unit, struct slice, struct slice_list)
ORDERED_KEYS(slice_unit, iter, struct slice, struct slice_list)
ORDERED_KEYS(slice_unit, keys, struct slice, struct slice_list)

ORDERED_SMALL_MAP(size_size_size_pair)
ORDERED_SMALL_MAP(slice_bool)
ORDERED_SMALL_MAP(slice_slot_id)
