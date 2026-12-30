// scene/src/row_pairs.rs
#include "scene.h"

enum : uint32_t { SHAPE_FLAGS = 557065 };
enum : size_t { MAX_ROW_SUBTREE_NODES = 512 };
enum : uint32_t { FIELD_KIND = 5 };
enum : uint32_t { CANVAS_KIND = 22 };
enum : uint32_t { WEBVIEW_KIND = 23 };
enum : uint32_t { VIDEO_KIND = 24 };
enum : uint32_t { NATIVE_VIEW_KIND = 21 };
enum : uint32_t { LISTITEM_ROLE = 41 };
enum : uint64_t { SHAPE_HASH_SEED = 14695981039346656037ull };
enum : uint64_t { SHAPE_HASH_MUL = 5871781006564002453ull };

static struct shape_node_option row_pairs_make_shape_node(uint32_t root, const struct scene_node *node,
                                                          size_t children);
static bool row_pairs_compare_node(struct shape_node_list a, size_t *ai, struct shape_node_list b, size_t *bi,
                                   size_t max_per_parent, size_t max_total, size_t *total_edits);
static struct size_option row_pairs_leaf_run_edit_distance(struct shape_node_list a, struct shape_node_list b,
                                                           size_t max_edits);
static uint64_t row_pairs_mix_u64(uint64_t hash, uint64_t word);

// row_pairs.rs:942-947
bool row_pairs_is_held_listitem(const struct scene_tables *held, uint32_t node) {
    const struct scene_authored_slice_pair *pair =
        u64_scene_authored_slice_pair_map_get(held->sides.roles, node);
    return pair && pair->first.role == LISTITEM_ROLE;
}

// row_pairs.rs:949-954
struct u32_list_option row_pairs_rev_children_slice(const struct scene_revision *rev,
                                                    const struct scene_node *node) {
    size_t start = node->children_offset;
    size_t end = start + node->children_count;
    if (end > rev->children.count)
        return (struct u32_list_option){};
    struct u32_list kids = {.at = rev->children.at + start, .count = (uint32_t)(end - start)};
    return (struct u32_list_option){true, kids};
}

// row_pairs.rs:956-986
static struct shape_node_option row_pairs_make_shape_node(uint32_t root, const struct scene_node *node,
                                                          size_t children) {
    if (node->kind == FIELD_KIND || node->kind == CANVAS_KIND || node->kind == WEBVIEW_KIND
        || node->kind == VIDEO_KIND
        // AppKit can reuse the wrapper while retiring the native leaf separately.
        || (node->kind == NATIVE_VIEW_KIND && (!EXACT_HOST_APPKIT || node->node == root || children != 0)))
        return (struct shape_node_option){};
    struct scene_kind_option kind = scene_kind_of(node->kind);
    if (!kind.some)
        return (struct shape_node_option){};
    uint32_t tier = (uint32_t)scene_kind_tier(kind.value, HOST_UIKIT, node->flags);
    if (children > UINT32_MAX)
        return (struct shape_node_option){};
    struct shape_node shape = {
        .kind = node->kind,
        .tier = tier,
        .shape_flags = node->flags & SHAPE_FLAGS,
        .children = (uint32_t)children,
    };
    return (struct shape_node_option){true, shape};
}

// Leave a subtree walk that failed: nothing of it stays in the arena.
static struct size_range_option row_pairs_refuse(struct shape_node_list *arena, size_t arena_start) {
    arena->count = (uint32_t)arena_start;
    return (struct size_range_option){};
}

// row_pairs.rs:990-1041
struct size_range_option row_pairs_walk_held_subtree(struct scene_item_list items, size_t start,
                                                     uint32_t root, struct shape_node_list *arena,
                                                     struct u32_list *expected) {
    if (start >= items.count || items.at[start].node.node != root)
        return (struct size_range_option){};
    size_t arena_start = arena->count;
    expected->count = 0;
    PUSH(expected, root);
    size_t cursor = start;
    uint32_t *popped;
    while ((popped = POP(expected))) {
        uint32_t want_id = *popped;
        if (arena->count - arena_start >= MAX_ROW_SUBTREE_NODES)
            return row_pairs_refuse(arena, arena_start);
        if (cursor >= items.count)
            return row_pairs_refuse(arena, arena_start);
        const struct scene_item *item = &items.at[cursor];
        if (item->node.node != want_id)
            return row_pairs_refuse(arena, arena_start);
        cursor++;
        struct shape_node_option shape_node =
            row_pairs_make_shape_node(root, &item->node, item->children.count);
        if (!shape_node.some)
            return row_pairs_refuse(arena, arena_start);
        PUSH(arena, shape_node.value);
        for (uint32_t i = item->children.count; i-- > 0;)
            PUSH(expected, item->children.at[i]);
    }
    return (struct size_range_option){true, {arena_start, arena->count}};
}

// row_pairs.rs:1044-1084
struct size_range_option row_pairs_walk_rev_subtree(const struct scene_revision *rev,
                                                    const struct rev_nodes *rev_nodes, uint32_t root,
                                                    struct shape_node_list *arena, struct u32_list *stack) {
    size_t arena_start = arena->count;
    stack->count = 0;
    PUSH(stack, root);
    uint32_t *popped;
    while ((popped = POP(stack))) {
        uint32_t id = *popped;
        if (arena->count - arena_start >= MAX_ROW_SUBTREE_NODES)
            return row_pairs_refuse(arena, arena_start);
        const struct scene_node *node = rev_nodes_get(rev_nodes, id);
        if (!node)
            return row_pairs_refuse(arena, arena_start);
        struct u32_list_option kids = row_pairs_rev_children_slice(rev, node);
        if (!kids.some)
            return row_pairs_refuse(arena, arena_start);
        struct shape_node_option shape_node = row_pairs_make_shape_node(root, node, kids.value.count);
        if (!shape_node.some)
            return row_pairs_refuse(arena, arena_start);
        PUSH(arena, shape_node.value);
        for (uint32_t i = kids.value.count; i-- > 0;)
            PUSH(stack, kids.value.at[i]);
    }
    return (struct size_range_option){true, {arena_start, arena->count}};
}

// row_pairs.rs:1086-1090
struct size_range row_pairs_push_non_leaf_skeleton(struct shape_node_list shape,
                                                   struct u32_u32_u32_triple_list *out) {
    size_t start = out->count;
    EACH (n, shape) {
        if (n->children > 0) {
            struct u32_u32_u32_triple key = {n->kind, n->tier, n->shape_flags};
            PUSH(out, key);
        }
    }
    return (struct size_range){start, out->count};
}

// row_pairs.rs:1093-1109
void row_pairs_push_outline(struct shape_node_list shape, size_t *at, struct shape_node_list *out) {
    struct shape_node node = shape.at[*at];
    (*at)++;
    uint32_t slot = out->count;
    struct shape_node head = node;
    head.children = 0;
    PUSH(out, head);
    struct size_range previous = {slot, slot};
    for (uint32_t i = 0; i < node.children; i++) {
        size_t start = out->count;
        row_pairs_push_outline(shape, at, out);
        struct shape_node_list fresh = {.at = out->at + start, .count = (uint32_t)(out->count - start)};
        struct shape_node_list before = {
            .at = out->at + previous.start,
            .count = (uint32_t)(previous.end - previous.start),
        };
        if (out->at[start].children > 0 && shape_node_list_equal(fresh, before)) {
            out->count = (uint32_t)start;
        } else {
            previous = (struct size_range){start, out->count};
            out->at[slot].children += 1;
        }
    }
}

// row_pairs.rs:1114-1127
bool row_pairs_symmetric_leaf_edits_within(struct shape_node_list a, struct shape_node_list b,
                                           size_t max_per_parent, size_t max_total) {
    size_t ai = 0;
    size_t bi = 0;
    size_t total_edits = 0;
    if (!row_pairs_compare_node(a, &ai, b, &bi, max_per_parent, max_total, &total_edits))
        return false;
    return ai == a.count && bi == b.count && total_edits <= max_total;
}

// row_pairs.rs:1129-1207
static bool row_pairs_compare_node(struct shape_node_list a, size_t *ai, struct shape_node_list b, size_t *bi,
                                   size_t max_per_parent, size_t max_total, size_t *total_edits) {
    if (*ai >= a.count || *bi >= b.count)
        return false;
    struct shape_node na = a.at[*ai];
    struct shape_node nb = b.at[*bi];
    if (na.kind != nb.kind || na.tier != nb.tier || na.shape_flags != nb.shape_flags)
        return false;
    (*ai)++;
    (*bi)++;
    if (na.children == 0 && nb.children == 0)
        return true;
    if (na.children == 0 || nb.children == 0)
        return false;

    // Partition each parent's direct children into contiguous leaf slices separated by non-leaf anchors.
    size_t a_rem = na.children;
    size_t b_rem = nb.children;
    size_t parent_edits = 0;
    for (;;) {
        size_t a_start = *ai;
        while (a_rem > 0) {
            if (*ai >= a.count)
                return false;
            if (a.at[*ai].children > 0)
                break;
            (*ai)++;
            a_rem--;
        }
        struct shape_node_list a_leaves = {.at = a.at + a_start, .count = (uint32_t)(*ai - a_start)};

        size_t b_start = *bi;
        while (b_rem > 0) {
            if (*bi >= b.count)
                return false;
            if (b.at[*bi].children > 0)
                break;
            (*bi)++;
            b_rem--;
        }
        struct shape_node_list b_leaves = {.at = b.at + b_start, .count = (uint32_t)(*bi - b_start)};

        struct size_option edits =
            row_pairs_leaf_run_edit_distance(a_leaves, b_leaves, max_per_parent - parent_edits);
        if (!edits.some)
            return false;
        parent_edits += edits.value;
        *total_edits += edits.value;
        if (parent_edits > max_per_parent || *total_edits > max_total)
            return false;

        bool a_more = a_rem > 0;
        bool b_more = b_rem > 0;
        if (!a_more && !b_more)
            return true;
        if (!a_more || !b_more)
            return false;
        a_rem--;
        b_rem--;
        if (!row_pairs_compare_node(a, ai, b, bi, max_per_parent, max_total, total_edits))
            return false;
    }
}

// Exact insertion/deletion edit distance between two direct-leaf runs when `<= max_edits`
// (currently `<= 1`), requiring exact equality on all remaining leaves.
static struct size_option row_pairs_leaf_run_edit_distance(struct shape_node_list a, struct shape_node_list b,
                                                           size_t max_edits) {
    if (shape_node_list_equal(a, b))
        return (struct size_option){true, 0};
    if (max_edits == 0)
        return (struct size_option){};
    size_t diff = a.count > b.count ? a.count - b.count : b.count - a.count;
    if (diff != 1)
        return (struct size_option){};
    struct shape_node_list shorter = a.count < b.count ? a : b;
    struct shape_node_list longer = a.count < b.count ? b : a;
    size_t i = 0;
    while (i < shorter.count && shape_node_equal(shorter.at[i], longer.at[i]))
        i++;
    struct shape_node_list short_tail = {.at = shorter.at + i, .count = (uint32_t)(shorter.count - i)};
    struct shape_node_list long_tail = {.at = longer.at + i + 1, .count = (uint32_t)(longer.count - i - 1)};
    if (shape_node_list_equal(short_tail, long_tail))
        return (struct size_option){true, 1};
    return (struct size_option){};
}

// row_pairs.rs:1238-1240
static uint64_t row_pairs_mix_u64(uint64_t hash, uint64_t word) {
    uint64_t rotated = (hash << 5) | (hash >> 59);
    return (rotated ^ word) * SHAPE_HASH_MUL;
}

// row_pairs.rs:1242-1250
uint64_t row_pairs_hash_shape(struct shape_node_list shape) {
    uint64_t h = row_pairs_mix_u64(SHAPE_HASH_SEED, shape.count);
    EACH (n, shape) {
        uint64_t w0 = n->kind | ((uint64_t)n->tier << 32);
        uint64_t w1 = n->shape_flags | ((uint64_t)n->children << 32);
        h = row_pairs_mix_u64(row_pairs_mix_u64(h, w0), w1);
    }
    return h;
}

// row_pairs.rs:1252-1259
uint64_t row_pairs_hash_skeleton(struct u32_u32_u32_triple_list skeleton) {
    uint64_t h = row_pairs_mix_u64(SHAPE_HASH_SEED, skeleton.count);
    EACH (k, skeleton) {
        uint64_t w0 = k->first | ((uint64_t)k->second << 32);
        h = row_pairs_mix_u64(row_pairs_mix_u64(h, w0), k->third);
    }
    return h;
}
