// scene/src/row_pairs.rs
#include "scene.h"

enum : size_t { MAX_LEAF_EDITS_PER_PARENT = 1 };
enum : size_t { MAX_LEAF_EDITS_PER_ROW = 2 };
enum : uint32_t { LISTITEM_ROLE = 41 };
enum : size_t { BUCKET_INLINE_CAP = 16 };

LIST(row_slot_list, struct row_slot);

// The held position of a node: the caller's sorted pairs or index, else the index built here.
static struct size_option collect_lookup_held(struct row_pairs_positions_option held_pos,
                                              struct u32_size_map built_pos, uint32_t id) {
    if (!held_pos.some) {
        size_t *at = u32_size_map_get(built_pos, id);
        return at ? (struct size_option){true, *at} : (struct size_option){};
    }
    if (held_pos.value.kind == ROW_PAIRS_POSITIONS_INDEX)
        return held_pos.value.index(held_pos.value.index_context, id);
    struct u32_size_pair_list sorted = held_pos.value.sorted;
    size_t lo = 0, hi = sorted.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        uint32_t node = sorted.at[mid].first;
        if (node == id)
            return (struct size_option){true, sorted.at[mid].second};
        if (node < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    return (struct size_option){};
}

static bool collect_u32_list_has(struct u32_list list, uint32_t item) {
    EACH (x, list)
        if (*x == item)
            return true;
    return false;
}

// Whether every row not yet matched has the same shape size.
static bool collect_open_rows_same_size(struct row_slot_list leaving, struct row_slot_list entering) {
    bool seen = false;
    uint32_t first = 0;
    EACH (row, leaving) {
        if (row->matched)
            continue;
        uint32_t size = row->shape_end - row->shape_start;
        if (seen && size != first)
            return false;
        seen = true;
        first = size;
    }
    EACH (row, entering) {
        if (row->matched)
            continue;
        uint32_t size = row->shape_end - row->shape_start;
        if (seen && size != first)
            return false;
        seen = true;
        first = size;
    }
    return true;
}

// Matches a leaving row with an entering row, and records the replacement.
struct collect_pairing {
    bool track_used;
    struct u32_set *used_from, *used_node;
    struct replace_list *replaces;
};

static void collect_pair(struct collect_pairing *pairing, struct row_slot *old, struct row_slot *new) {
    old->matched = true;
    new->matched = true;
    if (pairing->track_used) {
        u32_set_add(pairing->used_from, old->root);
        u32_set_add(pairing->used_node, new->root);
    }
    PUSH(pairing->replaces, (struct replace){new->root, old->root});
}

// The contexts of the buckets' matches, one for each pass.
struct collect_shape_match {
    struct shape_node_list arena;
    const struct row_slot *leaving;
    struct shape_node_list shape;
};

static bool collect_shape_matches(void *context, size_t i) {
    struct collect_shape_match *m = context;
    const struct row_slot *row = &m->leaving[i];
    return shape_node_list_equal(SUBLIST(m->arena, row->shape_start, row->shape_end), m->shape);
}

struct collect_skeleton_match {
    struct shape_node_list arena;
    const struct row_slot *leaving;
    const struct size_range *leaving_skels;
    struct u32_u32_u32_triple_list skel_arena;
    struct u32_u32_u32_triple_list entering_skel;
    struct shape_node_list entering_shape;
};

static bool collect_skeleton_matches(void *context, size_t i) {
    struct collect_skeleton_match *m = context;
    const struct row_slot *row = &m->leaving[i];
    const struct size_range skel = m->leaving_skels[i];
    return u32_u32_u32_triple_list_equal(SUBLIST(m->skel_arena, skel.start, skel.end), m->entering_skel)
           && row_pairs_symmetric_leaf_edits_within(SUBLIST(m->arena, row->shape_start, row->shape_end),
                                                    m->entering_shape, MAX_LEAF_EDITS_PER_PARENT,
                                                    MAX_LEAF_EDITS_PER_ROW);
}

struct collect_outline_match {
    struct shape_node_list held;
    const struct size_range *leaving_skels;
    struct shape_node_list outline;
};

static bool collect_outline_matches(void *context, size_t i) {
    struct collect_outline_match *m = context;
    const struct size_range skel = m->leaving_skels[i];
    return shape_node_list_equal(SUBLIST(m->held, skel.start, skel.end), m->outline);
}

// row_pairs.rs:429-858
struct replace_list row_pairs_collect_inner(const struct scene_tables *held, const struct scene_revision *rev,
                                            struct u32_list list_parents,
                                            struct row_pairs_positions_option held_pos) {
    if (rev->header.whole != 0 || rev->removals.count == 0 || rev->nodes.count == 0
        || list_parents.count == 0)
        return (struct replace_list){};

    // Non-list turns (overlays, sidebars, edits) emit no listitem role rows: exit before
    // allocating hash tables or scanning held items.
    bool has_listitem = false;
    EACH (r, rev->roles) {
        if (r->role == LISTITEM_ROLE) {
            has_listitem = true;
            break;
        }
    }
    if (!has_listitem)
        return (struct replace_list){};

    size_t node_removals = 0;
    EACH (r, rev->removals) {
        if (r->table == SCENE_TABLE_NODE)
            node_removals++;
    }
    if (node_removals == 0)
        return (struct replace_list){};

    // Index `rev.nodes` with duplicate-record refusal, matching `RowRecycle.swift:71`.
    struct rev_nodes_option built_nodes = rev_nodes_build(rev->nodes);
    if (!built_nodes.some)
        return (struct replace_list){};
    struct rev_nodes rev_nodes = built_nodes.value;

    struct u32_set removed = {};
    // Any node that is both removed and upserted is a generation-only replacement whose
    // parent's child-ID list might be unchanged (so the parent may not appear in `rev.nodes`).
    struct u32_set replaced_in_place = {};
    EACH (r, rev->removals) {
        if (r->table != SCENE_TABLE_NODE)
            continue;
        uint32_t id = (uint32_t)r->key;
        if (u32_set_add(&removed, id) && rev_nodes_contains_key(&rev_nodes, id))
            u32_set_add(&replaced_in_place, id);
    }
    if (removed.count == 0)
        return (struct replace_list){};

    // Filter to unique live list parents that were not themselves removed.
    // When there are no in-place generation replacements, only list parents whose child list
    // changed (and therefore appear in `rev_nodes`) can possibly have leaving/entering rows.
    struct u32_list candidate_parents = {};
    bool filter_changed = replaced_in_place.count == 0;
    EACH (p, list_parents) {
        if (!u32_set_has(removed, *p) && (!filter_changed || rev_nodes_contains_key(&rev_nodes, *p))
            && !collect_u32_list_has(candidate_parents, *p))
            PUSH(&candidate_parents, *p);
    }
    if (candidate_parents.count == 0)
        return (struct replace_list){};

    // A standalone producer can lack the projection that owns the row index.
    struct u32_size_map built_pos = {};
    if (!held_pos.some) {
        struct u32_set extra_wanted = {};
        EACH (p, candidate_parents)
            u32_set_add(&extra_wanted, *p);
        // A node gaining a list item role can have moved here from another parent.
        EACH (r, rev->roles) {
            if (r->role == LISTITEM_ROLE && !u32_set_has(removed, r->node))
                u32_set_add(&extra_wanted, r->node);
        }
        for (size_t idx = 0; idx < held->items.count; idx++) {
            uint32_t id = held->items.at[idx].node.node;
            if (u32_set_has(removed, id) || u32_set_has(extra_wanted, id))
                u32_size_map_put(&built_pos, id, idx);
        }
    }

    struct u32_set rev_listitems = {};
    EACH (r, rev->roles) {
        if (r->role == LISTITEM_ROLE)
            u32_set_add(&rev_listitems, r->node);
        else if (rev_listitems.count != 0)
            u32_set_remove(&rev_listitems, r->node);
    }
    if (rev_listitems.count == 0)
        return (struct replace_list){};

    bool track_used = candidate_parents.count > 1;
    struct replace_list replaces = {};
    struct u32_set used_from = {};
    struct u32_set used_node = {};
    struct collect_pairing pairing = {track_used, &used_from, &used_node, &replaces};
    struct shape_node_list shape_arena = {};
    struct u32_list walk_stack = {};
    struct u32_list leaving_roots = {};
    struct u32_list entering_roots = {};
    struct row_slot_list leaving = {};
    struct row_slot_list entering = {};
    struct buckets buckets = buckets_default();
    struct u32_u32_u32_triple_list skel_arena = {};
    struct size_range_list leaving_skels = {};
    struct u32_u32_u32_triple_list entering_skel = {};
    struct shape_node_list outline_arena = {};

    for (size_t k = 0; k < candidate_parents.count; k++) {
        uint32_t p = candidate_parents.at[k];
        struct size_option p_idx = collect_lookup_held(held_pos, built_pos, p);
        if (!p_idx.some || p_idx.value >= held->items.count)
            continue;
        const struct scene_item *held_parent = &held->items.at[p_idx.value];
        if (held_parent->node.node != p)
            continue;
        bool parent_changed = rev_nodes_contains_key(&rev_nodes, p);
        bool replaced_child = false;
        EACH (c, held_parent->children) {
            if (u32_set_has(replaced_in_place, *c)) {
                replaced_child = true;
                break;
            }
        }
        if (!parent_changed && !replaced_child)
            continue;
        struct u32_list new_children = held_parent->children;
        const struct scene_node *next_p = rev_nodes_get(&rev_nodes, p);
        if (next_p) {
            struct u32_list_option kids = row_pairs_rev_children_slice(rev, next_p);
            if (!kids.some)
                continue;
            new_children = kids.value;
        }

        // Direct leaving row wrappers under `p` in `held` order.
        leaving_roots.count = 0;
        EACH (c, held_parent->children) {
            if (!u32_set_has(removed, *c) || (track_used && u32_set_has(used_from, *c)))
                continue;
            if (!row_pairs_is_held_listitem(held, *c))
                continue;
            PUSH(&leaving_roots, *c);
        }
        if (leaving_roots.count == 0)
            continue;

        // Direct entering row wrappers under `p` in `rev` order.
        entering_roots.count = 0;
        bool need_held_kids_check =
            parent_changed && held_pos.some && held_pos.value.kind == ROW_PAIRS_POSITIONS_SORTED;
        bool held_kids_built = false;
        struct u32_set held_kids = {};
        EACH (cp, new_children) {
            uint32_t c = *cp;
            if ((track_used && u32_set_has(used_node, c)) || !u32_set_has(rev_listitems, c))
                continue;
            const struct scene_node *next_node = rev_nodes_get(&rev_nodes, c);
            if (!next_node)
                continue;
            bool is_created;
            struct size_option old_idx = collect_lookup_held(held_pos, built_pos, c);
            if (old_idx.some) {
                const struct scene_item *old_item =
                    old_idx.value < held->items.count ? &held->items.at[old_idx.value] : nullptr;
                is_created = old_item && old_item->node.node == c && u32_set_has(removed, c)
                             && old_item->node.generation != next_node->generation;
            } else if (u32_set_has(removed, c) || !need_held_kids_check) {
                is_created = true;
            } else if (held_parent->children.count <= 128) {
                is_created = !collect_u32_list_has(held_parent->children, c);
            } else {
                if (!held_kids_built) {
                    held_kids_built = true;
                    EACH (kid, held_parent->children)
                        u32_set_add(&held_kids, *kid);
                }
                is_created = !u32_set_has(held_kids, c);
            }
            if (!is_created)
                continue;
            PUSH(&entering_roots, c);
        }
        if (entering_roots.count == 0)
            continue;

        // Build preorder shapes into the flat arena for each eligible leaving and entering row.
        shape_arena.count = 0;
        leaving.count = 0;
        EACH (rootp, leaving_roots) {
            uint32_t root = *rootp;
            struct size_option start = collect_lookup_held(held_pos, built_pos, root);
            if (!start.some)
                continue;
            struct size_range_option shape =
                row_pairs_walk_held_subtree(held->items, start.value, root, &shape_arena, &walk_stack);
            if (!shape.some)
                continue;
            PUSH(&leaving, ((struct row_slot){.root = root,
                                              .shape_start = (uint32_t)shape.value.start,
                                              .shape_end = (uint32_t)shape.value.end}));
        }
        entering.count = 0;
        EACH (rootp, entering_roots) {
            struct size_range_option shape =
                row_pairs_walk_rev_subtree(rev, &rev_nodes, *rootp, &shape_arena, &walk_stack);
            if (!shape.some)
                continue;
            PUSH(&entering, ((struct row_slot){.root = *rootp,
                                               .shape_start = (uint32_t)shape.value.start,
                                               .shape_end = (uint32_t)shape.value.end}));
        }
        if (leaving.count == 0 || entering.count == 0)
            continue;

        // Both passes prepend rows in reverse order so the first match is the
        // earliest compatible row in the held list, even on a hash collision.
        buckets_reset(&buckets, leaving.count);
        for (size_t i = leaving.count; i-- > 0;) {
            const struct row_slot *row = &leaving.at[i];
            buckets_prepend(&buckets,
                            row_pairs_hash_shape(SUBLIST(shape_arena, row->shape_start, row->shape_end)), i);
        }
        size_t matched_count = 0;
        for (size_t e = 0; e < entering.count; e++) {
            struct row_slot *ent = &entering.at[e];
            struct collect_shape_match match = {shape_arena, leaving.at,
                                                SUBLIST(shape_arena, ent->shape_start, ent->shape_end)};
            struct size_option i =
                buckets_take(&buckets, row_pairs_hash_shape(match.shape), collect_shape_matches, &match);
            if (i.some) {
                collect_pair(&pairing, &leaving.at[i.value], ent);
                matched_count++;
            }
        }
        if (matched_count == leaving.count || matched_count == entering.count)
            continue;

        // Pass 2: symmetric bounded conditional-leaf variant fallback on remaining unmatched rows.
        skel_arena.count = 0;
        leaving_skels.count = 0;
        for (size_t i = 0; i < leaving.count; i++)
            PUSH(&leaving_skels, (struct size_range){0, 0});
        buckets_reset(&buckets, leaving.count);
        for (size_t i = leaving.count; i-- > 0;) {
            const struct row_slot *row = &leaving.at[i];
            if (row->matched)
                continue;
            struct size_range skel = row_pairs_push_non_leaf_skeleton(
                SUBLIST(shape_arena, row->shape_start, row->shape_end), &skel_arena);
            // Require at least one non-leaf descendant beyond the listitem wrapper root so
            // flat or unrelated 1-level rows cannot collide on bare `(Box, Nothing, 0)`.
            if (skel.end - skel.start >= 2) {
                leaving_skels.at[i] = skel;
                buckets_prepend(&buckets, row_pairs_hash_skeleton(SUBLIST(skel_arena, skel.start, skel.end)),
                                i);
            }
        }
        if (buckets_is_empty(&buckets))
            continue;
        for (size_t e = 0; e < entering.count; e++) {
            struct row_slot *ent = &entering.at[e];
            if (ent->matched)
                continue;
            entering_skel.count = 0;
            struct shape_node_list entering_shape = SUBLIST(shape_arena, ent->shape_start, ent->shape_end);
            row_pairs_push_non_leaf_skeleton(entering_shape, &entering_skel);
            if (entering_skel.count < 2)
                continue;
            struct collect_skeleton_match match = {shape_arena, leaving.at,    leaving_skels.at,
                                                   skel_arena,  entering_skel, entering_shape};
            struct size_option i = buckets_take(&buckets, row_pairs_hash_skeleton(entering_skel),
                                                collect_skeleton_matches, &match);
            if (i.some) {
                collect_pair(&pairing, &leaving.at[i.value], ent);
                matched_count++;
            }
        }
        if (matched_count == leaving.count || matched_count == entering.count)
            continue;

        // Pass 3: rows that differ only in how many times a group repeats, such as cards with
        // different item counts. The host rebinds most groups both rows have. A recycled row
        // plays no exit animation, so AppKit, which plays them for rows, leaves these alone.
        if (EXACT_HOST_APPKIT)
            continue;
        if (collect_open_rows_same_size(leaving, entering))
            continue;
        outline_arena.count = 0;
        buckets_reset(&buckets, leaving.count);
        for (size_t i = leaving.count; i-- > 0;) {
            const struct row_slot *row = &leaving.at[i];
            if (row->matched || leaving_skels.at[i].start == leaving_skels.at[i].end)
                continue;
            size_t start = outline_arena.count;
            size_t at = 0;
            row_pairs_push_outline(SUBLIST(shape_arena, row->shape_start, row->shape_end), &at,
                                   &outline_arena);
            leaving_skels.at[i] = (struct size_range){start, outline_arena.count};
            buckets_prepend(&buckets,
                            row_pairs_hash_shape(SUBLIST(outline_arena, start, outline_arena.count)), i);
        }
        if (buckets_is_empty(&buckets))
            continue;
        for (size_t e = 0; e < entering.count; e++) {
            struct row_slot *ent = &entering.at[e];
            if (ent->matched)
                continue;
            size_t start = outline_arena.count;
            size_t at = 0;
            row_pairs_push_outline(SUBLIST(shape_arena, ent->shape_start, ent->shape_end), &at,
                                   &outline_arena);
            struct collect_outline_match match = {SUBLIST(outline_arena, 0, start), leaving_skels.at,
                                                  SUBLIST(outline_arena, start, outline_arena.count)};
            struct size_option i =
                buckets_take(&buckets, row_pairs_hash_shape(match.outline), collect_outline_matches, &match);
            outline_arena.count = start;
            if (i.some)
                collect_pair(&pairing, &leaving.at[i.value], ent);
        }
    }

    return replaces;
}

// row_pairs.rs:870-877
struct buckets buckets_default(void) {
    return (struct buckets){};
}

// row_pairs.rs:881-891
void buckets_reset(struct buckets *self, size_t rows) {
    if (rows <= BUCKET_INLINE_CAP) {
        self->inline_len = 0;
        return;
    }
    self->inline_len = SIZE_MAX;
    self->heads.count = 0;
    if (self->next.count > rows)
        self->next.count = (uint32_t)rows;
    while (self->next.count < rows)
        PUSH(&self->next, SIZE_MAX);
}

// row_pairs.rs:894-900
bool buckets_is_empty(const struct buckets *self) {
    if (self->inline_len != SIZE_MAX)
        return self->inline_len == 0;
    return self->heads.count == 0;
}

// row_pairs.rs:903-910
void buckets_prepend(struct buckets *self, uint64_t hash, size_t row) {
    if (self->inline_len != SIZE_MAX) {
        self->inline_.at[self->inline_len] = (struct u64_size_pair){hash, row};
        self->inline_len++;
        return;
    }
    bool fresh;
    size_t *slot = u64_size_map_entry(&self->heads, hash, &fresh);
    size_t old = fresh ? SIZE_MAX : *slot;
    *slot = row;
    self->next.at[row] = old;
}

// row_pairs.rs:912-939
struct size_option buckets_take(struct buckets *self, uint64_t hash, bool (*matches)(void *context, size_t),
                                void *context) {
    if (self->inline_len != SIZE_MAX) {
        for (size_t k = self->inline_len; k-- > 0;) {
            struct u64_size_pair *entry = &self->inline_.at[k];
            if (entry->second != SIZE_MAX && entry->first == hash && matches(context, entry->second)) {
                size_t row = entry->second;
                entry->second = SIZE_MAX;
                return (struct size_option){true, row};
            }
        }
        return (struct size_option){};
    }
    size_t *head = u64_size_map_get(self->heads, hash);
    if (!head)
        return (struct size_option){};
    bool has_prev = false;
    size_t prev = 0;
    size_t i = *head;
    while (i != SIZE_MAX) {
        if (matches(context, i)) {
            if (has_prev)
                self->next.at[prev] = self->next.at[i];
            else
                *head = self->next.at[i];
            return (struct size_option){true, i};
        }
        has_prev = true;
        prev = i;
        i = self->next.at[i];
    }
    return (struct size_option){};
}
