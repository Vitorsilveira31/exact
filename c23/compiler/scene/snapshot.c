// scene/src/snapshot.rs
#include "scene.h"

static uint32_t item_store_remove_many(struct item_store *self, const struct gone_set *gone);
static void item_store_replace_whole(struct item_store *self, struct scene_item_list items);
static bool snapshot_snapshot_apply_inner(struct snapshot_snapshot *self, const struct scene_revision *r,
                                          struct slice *error);

// snapshot.rs:72-74
size_t item_store_len(const struct item_store *self) {
    return self->dense.count;
}

// snapshot.rs:77-79
bool item_store_is_empty(const struct item_store *self) {
    return self->dense.count == 0;
}

// snapshot.rs:81-83
const struct scene_item *item_store_at(const struct item_store *self, size_t place) {
    return place < self->dense.count ? &self->dense.at[place] : nullptr;
}

// snapshot.rs:86-88
const struct scene_item *item_store_get(const struct item_store *self, uint32_t id) {
    struct u32_option place = compact_map_get(&self->index, id);
    return place.some ? &self->dense.at[place.value] : nullptr;
}

// snapshot.rs:97-99
bool item_store_contains_key(const struct item_store *self, uint32_t id) {
    return compact_map_contains_key(&self->index, id);
}

// snapshot.rs:101-109
struct scene_item_option item_store_insert(struct item_store *self, uint32_t id, struct scene_item item) {
    struct u32_option place = compact_map_get(&self->index, id);
    if (place.some) {
        struct scene_item replaced = self->dense.at[place.value];
        self->dense.at[place.value] = item;
        return (struct scene_item_option){true, replaced};
    }
    compact_map_insert(&self->index, id, (uint32_t)self->dense.count);
    PUSH(&self->dense, item);
    return (struct scene_item_option){};
}

// snapshot.rs:111-114
void item_store_reserve(struct item_store *self, size_t additional) {
    // Only capacity changes, which no result can show.
    (void)self;
    (void)additional;
}

// snapshot.rs:116-123
struct scene_item_option item_store_remove(struct item_store *self, uint32_t id) {
    struct u32_option found = compact_map_remove(&self->index, id);
    if (!found.some)
        return (struct scene_item_option){};
    size_t idx = found.value;
    struct scene_item removed = self->dense.at[idx];
    // swap_remove: the last record fills the gap, and its index follows it.
    struct scene_item last = *POP(&self->dense);
    if (idx < self->dense.count) {
        self->dense.at[idx] = last;
        compact_map_insert(&self->index, last.node.node, (uint32_t)idx);
    }
    return (struct scene_item_option){true, removed};
}

// snapshot.rs:125-148
static uint32_t item_store_remove_many(struct item_store *self, const struct gone_set *gone) {
    uint32_t inert = 0;
    if (gone_set_len(gone) * 2 >= self->dense.count && self->dense.count > 32) {
        struct scene_item_list kept = {};
        EACH (item, self->dense) {
            if (gone_set_contains(gone, item->node.node))
                inert += (item->node.flags & AUTHOREDINERT) != 0;
            else
                PUSH(&kept, *item);
        }
        self->dense = kept;
        compact_map_clear(&self->index);
        EACH (item, self->dense)
            compact_map_insert(&self->index, item->node.node, (uint32_t)(item - self->dense.at));
        return inert;
    }
    struct u32_list gone_nodes = gone_set_iter(gone);
    EACH (node, gone_nodes) {
        struct scene_item_option removed = item_store_remove(self, *node);
        if (removed.some)
            inert += (removed.value.node.flags & AUTHOREDINERT) != 0;
    }
    return inert;
}

// snapshot.rs:150-156
static void item_store_replace_whole(struct item_store *self, struct scene_item_list items) {
    struct u32_list ids = {};
    EACH (item, items)
        PUSH(&ids, item->node.node);
    compact_map_reset_for_whole(&self->index, items.count, ids);
    EACH (item, items)
        compact_map_insert(&self->index, item->node.node, (uint32_t)(item - items.at));
    self->dense = items;
}

// snapshot.rs:158-169
void item_store_maybe_shrink(struct item_store *self) {
    // Only capacity changes, which no result can show.
    (void)self;
}

// snapshot.rs:181-183
const struct scene_item *item_store_index(const struct item_store *self, uint32_t id) {
    const struct scene_item *item = item_store_get(self, id);
    if (!item)
        UNREACHABLE("no item found for node");
    return item;
}

// snapshot.rs:195-207
void snapshot_shrink_id_map_u32_f64_x2(struct u32_f64_x2_map *map) {
    // Only capacity changes, which no result can show.
    (void)map;
}

// snapshot.rs:195-207
void snapshot_shrink_id_map_u32_u32(struct u32_u32_map *map) {
    // Only capacity changes, which no result can show.
    (void)map;
}

// snapshot.rs:237-243
bool snapshot_snapshot_apply(struct snapshot_snapshot *self, const struct scene_revision *r,
                             struct slice *error) {
    return snapshot_snapshot_apply_inner(self, r, error);
}

// The `is_gone` test of the generation check: a node that the change removes.
static bool apply_gone(void *context, uint32_t node) {
    return gone_set_contains(context, node);
}

// snapshot.rs:253-346
static bool snapshot_snapshot_apply_inner(struct snapshot_snapshot *self, const struct scene_revision *r,
                                          struct slice *error) {
    const struct scene_header *h = &r->header;
    const struct scene_header *held = &self->header;
    bool whole = r->header.whole != 0;
    if (h->schema != SCENE_SCHEMA) {
        *error = format("schema {} is not {}; rebuild the host's readers", h->schema, (uint32_t)SCENE_SCHEMA);
        return false;
    }
    if (held->revision == 0 && !whole) {
        *error = TEXT("a change before any whole snapshot; publish whole first");
        return false;
    }
    if (held->revision != 0 && (h->session != held->session || h->generation != held->generation)) {
        *error = TEXT("another session or generation's revision; restart this consumer");
        return false;
    }
    if (!(whole || h->base == held->revision) || h->revision <= held->revision) {
        *error = format(
            "revision {} on base {} does not follow the held {}; publish against the last acknowledged",
            h->revision, h->base, held->revision);
        return false;
    }
#if EXACT_NATIVE
    if (r->positions.count)
        return snapshot_snapshot_apply_positions(self, r, error);
#endif
    if (whole && r->removals.count) {
        *error = TEXT("a whole snapshot removes nothing; send removals in a change");
        return false;
    }
    uint64_t removal_mask = 0;
    EACH (x, r->removals) {
        if (!scene_table_of(x->table).some) {
            *error =
                format("removes {} from table {}, which the scene does not name; rebuild the host's readers",
                       x->key, x->table);
            return false;
        }
        removal_mask |= scene_header_table_bit(x->table);
    }
    bool empty_delta =
        !whole && h->roots == self->roots.count && u32_list_equal(r->children, self->roots)
        && scene_revision_size(r) == sizeof(struct scene_header) + r->children.count * sizeof(uint32_t);
    if (empty_delta) {
        self->header = *h;
        return true;
    }
    bool no_node_removals = (removal_mask & scene_header_table_bit(SCENE_TABLE_NODE)) == 0;
    bool can_reuse = !whole && no_node_removals && h->roots == self->roots.count
                     && r->children.count >= self->roots.count
                     && u32_list_equal(SUBLIST(r->children, 0, self->roots.count), self->roots);
    struct in_place_option in_place = {};
    if (can_reuse)
        in_place = snapshot_snapshot_in_place_indices(self, r);
    struct u32_list_option roots = {};
    struct scene_item_list items = {};
    if (!in_place.some) {
        struct u32_list_scene_item_list_pair decoded = {};
        if (!sides_decode_nodes(r, &decoded, error))
            return false;
        roots = (struct u32_list_option){true, decoded.first};
        items = decoded.second;
    }
    struct u64_u64_scene_entry_slice_pair_map_slice_option_triple checked = {};
    if (!sides_validate_sides(r, &checked, error))
        return false;
    struct gone_set gone = gone_set_from_sorted((struct u32_list){});
    if (!no_node_removals && !snapshot_snapshot_removed_nodes(self, r->removals, &gone, error))
        return false;
    size_t insertions = 0;
    if (!snapshot_snapshot_generations_check(self, items, apply_gone, &gone, whole, &insertions, error))
        return false;
    // A whole snapshot is checked and installed against an empty scene; a refusal puts the
    // held one back.
    struct snapshot_snapshot previous = {};
    if (whole)
        previous = TAKE(self);
    struct u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple parts =
        {
            .first = roots,
            .second = items,
            .third = checked.first,
            .fourth = checked.second,
            .fifth = checked.third,
            .sixth = insertions,
        };
    struct slice change_error = {};
    bool changed = snapshot_snapshot_change(self, r, parts, &gone, removal_mask, &change_error);
    if (whole && !changed)
        *self = previous;
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
    else if (whole)
        self->modal_panels = previous.modal_panels;
#endif
    if (!changed) {
        *error = change_error;
        return false;
    }
    if (in_place.some)
        snapshot_snapshot_update_nodes(self, r->nodes, &in_place.value);
    return true;
}

// The side pass of a change: run once to check (`commit` false) and once to move the rows (`commit` true).
struct change_pass_ctx {
    const struct scene_revision *revision;
    struct slice_option utf8_str;
    uint64_t removal_mask;
    uint64_t active_mask;
    const struct gone_set *gone;
    bool (*after)(void *context, uint32_t);
    void *after_context;
#if EXACT_CANVAS_MEASURE
    size_t *touched;
#endif
};

static bool change_pass_run(const struct change_pass_ctx *c, struct scene_sides *held, bool commit,
                            struct slice *error) {
    if (c->active_mask == 0)
        return true;
    struct sides_pass pass = {
        .held = held,
        .revision = c->revision,
        .utf8_str = c->utf8_str,
        .removals = c->revision->removals,
        .removal_mask = c->removal_mask,
        .active_mask = c->active_mask,
        .gone = c->gone,
        .after = c->after,
        .after_context = c->after_context,
        .commit = commit,
        .result = {.ok = true},
#if EXACT_CANVAS_MEASURE
        .touched = c->touched,
#endif
    };
    EACH_SIDE(side) sides_pass_side(side, &pass);
    if (!pass.result.ok)
        *error = pass.result.error;
    return pass.result.ok;
}

// The `after` test of a change: whether a node exists once the change is applied.
struct change_after_ctx {
    const struct snapshot_snapshot *self;
    const struct gone_set *gone;
    struct u32_ancestry_map upserts;
    struct compact_map_u32_list_pair_option whole_tree;
};

static bool change_after(void *context, uint32_t node) {
    const struct change_after_ctx *c = context;
    if (c->whole_tree.some)
        return compact_map_contains_key(&c->whole_tree.value.first, node);
    return u32_ancestry_map_has(c->upserts, node)
           || (item_store_contains_key(&c->self->items, node) && !gone_set_contains(c->gone, node));
}

// The `keep` test of the parent links that a change does not re-list.
struct change_parents_ctx {
    const struct gone_set *gone;
    struct u32_ancestry_map upserts;
};

static bool change_parent_kept(void *context, uint32_t node) {
    const struct change_parents_ctx *c = context;
    return !gone_set_contains(c->gone, node) || u32_ancestry_map_has(c->upserts, node);
}

// snapshot.rs:350-537
bool snapshot_snapshot_change(
    struct snapshot_snapshot *self, const struct scene_revision *r,
    struct u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple arg2,
    const struct gone_set *gone, uint64_t removal_mask, struct slice *error) {
    const struct scene_header *h = &r->header;
    struct u32_list roots = arg2.first.some ? arg2.first.value : self->roots;
    struct scene_item_list items = arg2.second;
    uint64_t present_mask = arg2.third;
    struct u64_scene_entry_slice_pair_map entries = arg2.fourth;
    struct slice_option utf8_str = arg2.fifth;
    uint64_t active_mask = present_mask | removal_mask;
    struct compact_map_u32_list_pair_option whole_tree = {};
    if (item_store_is_empty(&self->items) && gone_set_is_empty(gone) && items.count > 0)
        whole_tree = fast_validate_whole_tree(roots, items);
    struct u32_ancestry_map upserts = {};
    struct u32_u32_option_map parents = {};
    if (!whole_tree.some) {
        EACH (item, items) {
            struct ancestry path = {.kind = item->children.count == 0 ? ANCESTRY_LEAF : ANCESTRY_BRANCH};
            if (u32_ancestry_map_has(upserts, item->node.node)) {
                *error = format("node {} has two records in one revision", item->node.node);
                return false;
            }
            u32_ancestry_map_put(&upserts, item->node.node, path);
        }
        struct slice refusal = {};
        if (!snapshot_tree(self, roots, items, &upserts, gone, false, &parents, &refusal)) {
            // A refusal names what a walk of every listed node names.
            struct u32_u32_option_map every = {};
            struct slice every_refusal = {};
            if (!snapshot_tree(self, roots, items, &upserts, gone, true, &every, &every_refusal))
                refusal = every_refusal;
            *error = refusal;
            return false;
        }
    }
    struct change_after_ctx after_context = {self, gone, upserts, whole_tree};
#if EXACT_CANVAS_MEASURE
    size_t touched = 0;
#endif
    struct change_pass_ctx pass_context = {
        .revision = r,
        .utf8_str = utf8_str,
        .removal_mask = removal_mask,
        .active_mask = active_mask,
        .gone = gone,
        .after = change_after,
        .after_context = &after_context,
#if EXACT_CANVAS_MEASURE
        .touched = &touched,
#endif
    };
    if (!change_pass_run(&pass_context, &self->sides, false, error))
        return false;
#if EXACT_CANVAS_MEASURE
    struct u64_option visit = snapshot_snapshot_unbound_entry(
        self, entries, r->removals, removal_mask, gone, upserts, change_after, &after_context, &touched);
#else
    struct u64_option visit = snapshot_snapshot_unbound_entry(self, entries, r->removals, removal_mask, gone,
                                                              upserts, change_after, &after_context);
#endif
    if (visit.some) {
        *error = format("entry {} names a node with no record; publish it", visit.value);
        return false;
    }
    struct scene_entry_option_scene_entry_option_pair_list entry_changes =
        snapshot_snapshot_navigation_changes(self, entries, r->removals, removal_mask);
#if EXACT_CANVAS_MEASURE
    touched += scene_sides_remove_gone(&self->sides, gone);
#else
    scene_sides_remove_gone(&self->sides, gone);
#endif
    if (!change_pass_run(&pass_context, &self->sides, true, error))
        return false;
    snapshot_snapshot_update_navigation(self, entry_changes);
    // A new generation may reuse the same parent link. Retire its old record in full.
    if (!gone_set_is_empty(gone)) {
        self->authored_inert -= item_store_remove_many(&self->items, gone);
        if (gone_set_len(gone) * 2 >= compact_map_len(&self->parents)
            && compact_map_len(&self->parents) > 32) {
            struct change_parents_ctx keep = {gone, upserts};
            compact_map_retain(&self->parents, change_parent_kept, &keep);
        } else {
            struct u32_list gone_nodes = gone_set_iter(gone);
            EACH (node, gone_nodes) {
                if (!u32_ancestry_map_has(upserts, *node))
                    compact_map_remove(&self->parents, *node);
            }
        }
    }
    if (item_store_is_empty(&self->items) && items.count > 0) {
        uint32_t inert = 0;
        EACH (item, items)
            inert += (item->node.flags & AUTHOREDINERT) != 0;
        self->authored_inert = inert;
        if (whole_tree.some) {
            snapshot_snapshot_install_parents(self, items, whole_tree.value.second, h->roots,
                                              &whole_tree.value.first);
            self->items = (struct item_store){items, whole_tree.value.first};
        } else {
            item_store_replace_whole(&self->items, items);
        }
    } else {
        EACH (item, items)
            snapshot_snapshot_put_item(self, *item);
    }
    EACH (entry, parents) {
        if (entry->value.some)
            compact_map_insert(&self->parents, entry->key, entry->value.value);
        else
            compact_map_remove(&self->parents, entry->key);
    }
    if (arg2.first.some)
        self->roots = arg2.first.value;
    self->header = *h;
#if EXACT_CANVAS_MEASURE
    // Only a change's work is counted; a whole snapshot installs everything.
    if (h->whole == 0)
        self->copied_side_rows += touched;
#endif
    return true;
}
