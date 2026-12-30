// scene/src/revision.rs
#include "scene.h"

static bool revision_nothing_drawn(void *context, enum scene_kind kind) {
    (void)context;
    (void)kind;
    return false;
}

// revision.rs:12-15
struct slice scene_spelling(struct slice all, uint32_t index) {
    struct slice_list words = slice_split(all, TEXT(" "));
    return index < words.count ? words.at[index] : (struct slice){};
}

// revision.rs:61-63
uint64_t scene_header_table_bit(uint32_t table) {
    return (uint64_t)1 << (table < 63 ? table : 63);
}

// revision.rs:68-70
uint64_t scene_node_key(const struct scene_node *self) {
    return (uint64_t)self->node | ((uint64_t)self->generation << 32);
}

// revision.rs:125-127
bool scene_len32(size_t n, uint32_t *out, struct slice *error) {
    if (n > UINT32_MAX) {
        *error = TEXT("a revision table exceeds u32; split the screen");
        return false;
    }
    *out = (uint32_t)n;
    return true;
}

// revision.rs:146-173
bool scene_encode_nodes_only(struct scene_header header, struct u32_list roots,
                             struct scene_item_ref_list items, struct removal_list removals,
                             struct scene_revision *out, struct slice *error) {
    struct scene_revision r = {};
    r.header = header;
    if (!scene_len32(roots.count, &r.header.roots, error))
        return false;
    EXTEND(&r.children, roots);
    if (items.count) {
        r.header.tables |= scene_header_table_bit(SCENE_TABLE_NODE);
        for (uint32_t i = 0; i < items.count; i++) {
            const struct scene_item *item = items.at[i];
            struct scene_node node = item->node;
            if (!scene_len32(r.children.count, &node.children_offset, error))
                return false;
            if (!scene_len32(item->children.count, &node.children_count, error))
                return false;
            EXTEND(&r.children, item->children);
            PUSH(&r.nodes, node);
        }
    }
    EACH (rem, removals)
        r.header.tables |= scene_header_table_bit(rem->table);
    r.removals = removals;
    *out = r;
    return true;
}

// revision.rs:178-196
bool scene_encode_iter(struct scene_header header, struct u32_list roots, struct scene_item_ref_list items,
                       const struct scene_sides *sides, struct removal_list removals,
                       struct scene_revision *out, struct slice *error) {
    struct scene_revision r = {};
    if (!scene_encode_nodes_only(header, roots, items, removals, &r, error))
        return false;
    struct sides_feed feed = {&r, sides, {true}};
    EACH_SIDE(side) sides_feed_side(side, &feed);
    if (!feed.third.ok) {
        *error = feed.third.error;
        return false;
    }
    *out = r;
    return true;
}

// revision.rs:199-207
bool scene_encode(struct scene_header header, struct u32_list roots, struct scene_item_ref_list items,
                  const struct scene_sides *sides, struct removal_list removals, struct scene_revision *out,
                  struct slice *error) {
    return scene_encode_iter(header, roots, items, sides, removals, out, error);
}

// revision.rs:213-215
struct u32_option scene_entry_stack(const struct scene_entry *self) {
    return self->presented_stack ? (struct u32_option){true, self->presented_stack} : (struct u32_option){};
}

// revision.rs:227-229
bool scene_revision_presentable(const struct scene_revision *self, enum host host, struct slice *error) {
    return scene_revision_check_presentation(self, host, revision_nothing_drawn, nullptr, error);
}

// The shared presentation tables omit the optional UIKit admission catalogue.
static bool presents_kind(enum scene_kind kind, enum host host) {
#if EXACT_SCENE_ADMISSION
    if (host == HOST_UIKIT && kind == SCENE_KIND_HEAD)
        return true;
#endif
    return scene_kind_presented(kind, host);
}

static bool presents_role(enum scene_role role, enum host host) {
#if EXACT_SCENE_ADMISSION
    if (host == HOST_UIKIT && role == SCENE_ROLE_REGION)
        return true;
#endif
    return scene_role_presented(role, host);
}

// revision.rs:231-245
bool scene_revision_check_presentation(const struct scene_revision *self, enum host host,
                                       bool (*drawn)(void *context, enum scene_kind), void *context,
                                       struct slice *error) {
    EACH (n, self->nodes) {
        struct scene_kind_option kind = scene_kind_of(n->kind);
        if (!(kind.some && (presents_kind(kind.value, host) || drawn(context, kind.value)))) {
            struct slice_option name = {};
            if (kind.some)
                name = (struct slice_option){true, scene_kind_name(kind.value)};
            *error = scene_unpresented(host, n->node, name);
            return false;
        }
    }
    EACH (r, self->roles) {
        struct scene_role_option role = scene_role_of(r->role);
        if (!(role.some && presents_role(role.value, host))) {
            struct slice_option name = {};
            if (role.some)
                name = (struct slice_option){true, scene_role_name(role.value)};
            *error = scene_unpresented(host, r->node, name);
            return false;
        }
    }
    return true;
}

// revision.rs:249-255
struct slice scene_unpresented(enum host host, uint32_t node, struct slice_option name) {
    return format("{} does not present {} (node {}); see scene/tables/scene.json", host_name(host),
                  name.some ? name.value : TEXT("a value outside the scene's table"), node);
}
