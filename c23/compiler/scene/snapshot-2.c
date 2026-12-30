// scene/src/snapshot.rs
#include "scene.h"

void snapshot_snapshot_clear_navigation(struct snapshot_snapshot *self);
static struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple snapshot_entry_shape(struct scene_entry entry);

// Where a change lists a node, against the held tree: none, one parent, or several listings.
enum snapshot_listing_kind : uint8_t {
    SNAPSHOT_LISTING_MISSING,
    SNAPSHOT_LISTING_ONE,
    SNAPSHOT_LISTING_MULTIPLE,
};
struct snapshot_listing {
    enum snapshot_listing_kind kind;
    struct u32_option parent;
};
struct snapshot_links {
    struct snapshot_listing before, after;
    bool removed;
};
MAP(snapshot_links_map, uint32_t, struct snapshot_links, u32_order);

// A second listing of a node makes it several, whatever the first listed.
static void snapshot_listing_add(struct snapshot_listing *self, struct u32_option parent) {
    if (self->kind == SNAPSHOT_LISTING_MISSING)
        *self = (struct snapshot_listing){SNAPSHOT_LISTING_ONE, parent};
    else
        *self = (struct snapshot_listing){SNAPSHOT_LISTING_MULTIPLE};
}

static bool u32_option_same(struct u32_option a, struct u32_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}

// A walk of the tree goes from a node to its parent: the parent this change gives, else the held one
// when the change reparents something.
static struct u32_option snapshot_tree_parent(const struct u32_u32_option_map *parents, bool reparented,
                                              const struct compact_map *held_parents, uint32_t node) {
    struct u32_option *parent = u32_u32_option_map_get(*parents, node);
    if (parent)
        return *parent;
    if (reparented)
        return compact_map_get(held_parents, node);
    return (struct u32_option){};
}

// Keeps the least visit id seen so far.
static void snapshot_note_visit(struct u64_option *first, uint64_t visit) {
    if (!first->some || visit < first->value)
        *first = (struct u64_option){true, visit};
}

// snapshot.rs:541-616
struct u64_option snapshot_snapshot_unbound_entry(const struct snapshot_snapshot *self,
                                                  struct u64_scene_entry_slice_pair_map new_entries,
                                                  struct removal_list removals, uint64_t removal_mask,
                                                  const struct gone_set *gone, struct u32_ancestry_map ids,
                                                  bool (*after)(void *context, uint32_t), void *context
#if EXACT_CANVAS_MEASURE
                                                  ,
                                                  size_t *touched
#endif
) {
    struct u64_option first = {};
    EACH (row, new_entries) {
#if EXACT_CANVAS_MEASURE
        *touched += 1;
#endif
        struct scene_entry e = row->value.first;
        if ((e.node != 0 && !after(context, e.node)) || (e.outlet != 0 && !after(context, e.outlet))) {
            snapshot_note_visit(&first, row->key);
            break;
        }
    }
    if (self->sides.entries.count == 0 || gone_set_is_empty(gone))
        return first;
    // The entries this change removes. A held entry that names a removed node must be among
    // them or sent again. They are indexed once, so each test is one search.
    struct u64_scene_entry_slice_pair_map removed = {};
    if ((removal_mask & scene_header_table_bit(SCENE_TABLE_ENTRY)) != 0) {
        EACH (r, removals) {
            if (r->table == SCENE_TABLE_ENTRY)
                u64_scene_entry_slice_pair_map_put(&removed, r->key, (struct scene_entry_slice_pair){});
        }
    }
#if !EXACT_IOS || EXACT_NATIVE
    if (self->entry_index) {
        EACH (g, gone_set_iter(gone)) {
            if (u32_ancestry_map_has(ids, *g))
                continue;
            EACH (v, entry_index_referring(self->entry_index, *g)) {
                uint64_t visit = *v;
#if EXACT_CANVAS_MEASURE
                *touched += 1;
#endif
                if (!u64_scene_entry_slice_pair_map_has(removed, visit)
                    && !u64_scene_entry_slice_pair_map_has(new_entries, visit)) {
                    snapshot_note_visit(&first, visit);
                    break;
                }
            }
        }
    }
#else
    // Without an entry index, the first retained reference in visit order is the least one.
    EACH (row, self->sides.entries) {
        const struct scene_entry *entry = &row->value.first;
        bool node = entry->node && gone_set_contains(gone, entry->node)
                    && !u32_ancestry_map_has(ids, entry->node);
        bool outlet = entry->outlet && gone_set_contains(gone, entry->outlet)
                      && !u32_ancestry_map_has(ids, entry->outlet);
        if ((node || outlet) && !u64_scene_entry_slice_pair_map_has(removed, row->key)
            && !u64_scene_entry_slice_pair_map_has(new_entries, row->key)) {
            snapshot_note_visit(&first, row->key);
            break;
        }
    }
#endif
    return first;
}

// snapshot.rs:638-648
struct scene_entry_option_scene_entry_option_pair_list snapshot_snapshot_navigation_changes(
    const struct snapshot_snapshot *self, struct u64_scene_entry_slice_pair_map incoming,
    struct removal_list removals, uint64_t removal_mask) {
    return snapshot_navigation_changes(self->sides.entries, incoming, removals, removal_mask);
}

// snapshot.rs:650-671
void snapshot_snapshot_update_navigation(struct snapshot_snapshot *self,
                                         struct scene_entry_option_scene_entry_option_pair_list changes) {
    if (changes.count == 0)
        return;
    if (self->sides.entries.count == 0) {
        snapshot_snapshot_clear_navigation(self);
        return;
    }
#if !EXACT_IOS || EXACT_NATIVE
    if (!self->entry_index)
        self->entry_index = BOX((struct entry_index){compact_keys_default()});
    entry_index_update(self->entry_index, changes, self->sides.entries, &self->covered, &self->modals);
#else
    snapshot_snapshot_cover(self);
#endif
}

// snapshot.rs:673-680
void snapshot_snapshot_clear_navigation(struct snapshot_snapshot *self) {
#if !EXACT_IOS || EXACT_NATIVE
    self->entry_index = nullptr;
#endif
    self->covered = (struct u32_set){};
    self->modals = (struct u32_set){};
}

// snapshot.rs:684-686
bool snapshot_snapshot_has_authored_inert(const struct snapshot_snapshot *self) {
    return self->authored_inert != 0;
}

// snapshot.rs:690-699
bool snapshot_snapshot_has_covered(const struct snapshot_snapshot *self) {
#if EXACT_NATIVE
    return scene_covered_of(&self->sides).count != 0;
#else
    (void)self;
    return false;
#endif
}

// snapshot.rs:701-706
void snapshot_snapshot_put_item(struct snapshot_snapshot *self, struct scene_item item) {
    bool inert = (item.node.flags & AUTHOREDINERT) != 0;
    struct scene_item_option previous = item_store_insert(&self->items, item.node.node, item);
    bool was_inert = previous.some && (previous.value.node.flags & AUTHOREDINERT) != 0;
    self->authored_inert = self->authored_inert - (uint32_t)was_inert + (uint32_t)inert;
}

// snapshot.rs:739-763
bool snapshot_snapshot_removed_nodes(const struct snapshot_snapshot *self, struct removal_list removals,
                                     struct gone_set *out, struct slice *error) {
    struct u32_list nodes = {};
    // Preserve wire order for the first refusal. Only an out-of-order
    // removal needs an index to detect nonadjacent duplicates.
    bool indexed = false;
    struct u32_set seen = {};
    EACH (r, removals) {
        if (r->table != SCENE_TABLE_NODE)
            continue;
        uint32_t node = (uint32_t)r->key, generation = (uint32_t)(r->key >> 32);
        uint32_t *last = LAST(nodes);
        if (!indexed && last && node < *last) {
            indexed = true;
            EACH (id, nodes)
                u32_set_add(&seen, *id);
        }
        bool duplicate = indexed ? !u32_set_add(&seen, node) : (last && *last == node);
        const struct scene_item *held_node = item_store_get(&self->items, node);
        bool held = held_node && held_node->node.generation == generation;
        if (!held || duplicate) {
            *error =
                format("removes node {} generation {}, which is not held; republish whole", node, generation);
            return false;
        }
        PUSH(&nodes, node);
    }
    if (indexed)
        SORT(&nodes, u32_order);
    *out = gone_set_from_sorted(nodes);
    return true;
}

// snapshot.rs:780-802
bool snapshot_snapshot_generations_check(const struct snapshot_snapshot *self, struct scene_item_list items,
                                         bool (*is_gone)(void *context, uint32_t), void *context, bool whole,
                                         size_t *out, struct slice *error) {
    size_t insertions = items.count;
    EACH (item, items) {
        const struct scene_node *n = &item->node;
        const struct scene_item *held_item = item_store_get(&self->items, n->node);
        if (!held_item)
            continue;
        uint32_t held = held_item->node.generation;
        uint32_t at = n->generation;
        bool removed = is_gone(context, n->node);
        if (!removed)
            insertions--;
        if (at < held || (removed && at == held)) {
            *error =
                format("node {} generation {} is stale against the held {}; publish from the settled kernel",
                       n->node, at, held);
            return false;
        }
        if (at > held && !removed && !whole) {
            *error = format(
                "node {} generation {} replaces the held {} without removing it; remove the old node in "
                "the same change",
                n->node, at, held);
            return false;
        }
    }
    *out = insertions;
    return true;
}

// snapshot.rs:911-1080
bool snapshot_tree(const struct snapshot_snapshot *scene, struct u32_list roots, struct scene_item_list items,
                   struct u32_ancestry_map *upserts, const struct gone_set *gone, bool walk_all,
                   struct u32_u32_option_map *out, struct slice *error) {
    const struct item_store *held_items = &scene->items;
    const struct compact_map *held_parents = &scene->parents;
    struct u32_list held_roots = scene->roots;
    // A frame or flag edit leaves every edge in the validated tree intact.
    if (!walk_all && gone_set_is_empty(gone) && u32_list_equal(roots, held_roots)) {
        bool unchanged = true;
        EACH (item, items) {
            const struct scene_item *held_node = item_store_get(held_items, item->node.node);
            if (!held_node || !u32_list_equal(held_node->children, item->children)) {
                unchanged = false;
                break;
            }
        }
        if (unchanged) {
            *out = (struct u32_u32_option_map){};
            return true;
        }
    }
    // A root is a listing without a parent. A child of an unchanged parent
    // keeps its listing even when it also appears in an incoming list.
    struct snapshot_links_map links = {};
    EACH (root, held_roots)
        snapshot_links_map_entry(&links, *root, nullptr)->before =
            (struct snapshot_listing){SNAPSHOT_LISTING_ONE};
    EACH (root, roots)
        snapshot_listing_add(&snapshot_links_map_entry(&links, *root, nullptr)->after, (struct u32_option){});
    EACH (gone_node, gone_set_iter(gone)) {
        snapshot_links_map_entry(&links, *gone_node, nullptr)->removed = true;
        if (!u32_ancestry_map_has(*upserts, *gone_node)) {
            const struct scene_item *held_node = item_store_index(held_items, *gone_node);
            EACH (child, held_node->children)
                snapshot_links_map_entry(&links, *child, nullptr)->before =
                    (struct snapshot_listing){SNAPSHOT_LISTING_ONE, {true, *gone_node}};
        }
    }
    EACH (item, items) {
        uint32_t p = item->node.node;
        snapshot_links_map_entry(&links, p, nullptr);
        const struct scene_item *held_node = item_store_get(held_items, p);
        struct u32_list old_children = held_node ? held_node->children : (struct u32_list){};
        struct u32_list new_children = item->children;
        // Equal ends keep their held links. If one of those children occurs
        // elsewhere in the change, that link still counts as a listing.
        if (!walk_all) {
            uint32_t prefix = 0, suffix = 0;
            while (prefix < old_children.count && prefix < new_children.count
                   && old_children.at[prefix] == new_children.at[prefix])
                prefix++;
            old_children.at += prefix;
            old_children.count -= prefix;
            new_children.at += prefix;
            new_children.count -= prefix;
            while (suffix < old_children.count && suffix < new_children.count
                   && old_children.at[old_children.count - 1 - suffix]
                          == new_children.at[new_children.count - 1 - suffix])
                suffix++;
            old_children.count -= suffix;
            new_children.count -= suffix;
        }
        EACH (child, old_children)
            snapshot_links_map_entry(&links, *child, nullptr)->before =
                (struct snapshot_listing){SNAPSHOT_LISTING_ONE, {true, p}};
        EACH (child, new_children)
            snapshot_listing_add(&snapshot_links_map_entry(&links, *child, nullptr)->after,
                                 (struct u32_option){true, p});
    }
    struct u32_u32_option_map parents = {};
    struct u32_list starts = {};
    bool reparented = walk_all;
    bool has_first = false;
    uint32_t first_node = 0;
    struct slice first_fix = {};
    EACH (entry, links) {
        uint32_t c = entry->key;
        struct snapshot_links link = entry->value;
        struct u32_option old_parent;
        if (link.before.kind == SNAPSHOT_LISTING_ONE && !walk_all)
            old_parent = link.before.parent;
        else
            old_parent = compact_map_get(held_parents, c);
        if (link.before.kind == SNAPSHOT_LISTING_MISSING && old_parent.some)
            snapshot_listing_add(&link.after, old_parent);
        struct ancestry *incoming = u32_ancestry_map_get(*upserts, c);
        bool held = !incoming && !link.removed && item_store_contains_key(held_items, c);
        bool listed = incoming || held;
        struct slice fix;
        if (listed && link.after.kind == SNAPSHOT_LISTING_MULTIPLE) {
            fix = TEXT("is listed more than once; publish its old parent and list it once");
        } else if (listed && link.after.kind == SNAPSHOT_LISTING_ONE && held
                   && !u32_option_same(old_parent, link.after.parent)) {
            fix = TEXT("moved to another parent without its record; publish every moved node");
        } else if (listed && link.after.kind == SNAPSHOT_LISTING_ONE) {
            struct u32_option p = link.after.parent;
            if (walk_all || !u32_option_same(old_parent, p)) {
                if (old_parent.some && p.some)
                    reparented = true;
                u32_u32_option_map_put(&parents, c, p);
                if (walk_all || (p.some && incoming && incoming->kind == ANCESTRY_BRANCH))
                    PUSH(&starts, c);
            }
            continue;
        } else if (!listed && link.after.kind == SNAPSHOT_LISTING_MISSING) {
            continue;
        } else if (listed && link.after.kind == SNAPSHOT_LISTING_MISSING) {
            fix = TEXT("has no parent and is not a root; publish every moved node");
        } else {
            fix = TEXT("is listed but has no record; publish it or its parent");
        }
        if (!has_first || c < first_node) {
            has_first = true;
            first_node = c;
            first_fix = fix;
        }
    }
    if (has_first) {
        *error = format("node {} {}", first_node, first_fix);
        return false;
    }
    // A cycle can use held links only if a held node gained a different parent.
    EACH (root, held_roots) {
        if (u32_u32_option_map_has(parents, *root)) {
            reparented = true;
            break;
        }
    }
    // Every new cycle crosses a changed edge with a non-leaf child. The held
    // tree was valid, so even a cycle through held links revisits an upsert.
    if (walk_all) {
        SORT(&starts, u32_order);
        EACH (entry, *upserts)
            entry->value = (struct ancestry){.kind = ANCESTRY_BRANCH};
    }
    EACH (start, starts) {
        uint32_t c = *start, at = c;
        for (;;) {
            struct ancestry *path = u32_ancestry_map_get(*upserts, at);
            if (path) {
                if (path->kind == ANCESTRY_SEEN_FROM) {
                    if (path->seen_from == c) {
                        *error = format("node {} is its own ancestor; publish one tree", c);
                        return false;
                    }
                    break;
                }
                *path = (struct ancestry){.kind = ANCESTRY_SEEN_FROM, .seen_from = c};
            }
            struct u32_option next = snapshot_tree_parent(&parents, reparented, held_parents, at);
            if (!next.some)
                break;
            at = next.value;
        }
    }
    *out = parents;
    return true;
}

// snapshot.rs:1085-1115
struct scene_entry_option_scene_entry_option_pair_list snapshot_navigation_changes(
    struct u64_scene_entry_slice_pair_map held, struct u64_scene_entry_slice_pair_map incoming,
    struct removal_list removals, uint64_t removal_mask) {
    struct scene_entry_option_scene_entry_option_pair_list changes = {};
    if (held.count == 0 && incoming.count == 0)
        return changes;
    EACH (row, incoming) {
        struct scene_entry_slice_pair *old_row = u64_scene_entry_slice_pair_map_get(held, row->key);
        struct scene_entry_option old =
            old_row ? (struct scene_entry_option){true, old_row->first} : (struct scene_entry_option){};
        if (!old.some
            || !u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple_equal(snapshot_entry_shape(old.value),
                                                                    snapshot_entry_shape(row->value.first)))
            PUSH(&changes, {old, {true, row->value.first}});
    }
    if ((removal_mask & scene_header_table_bit(SCENE_TABLE_ENTRY)) != 0) {
        EACH (removal, removals) {
            if (removal->table != SCENE_TABLE_ENTRY
                || u64_scene_entry_slice_pair_map_has(incoming, removal->key))
                continue;
            struct scene_entry_slice_pair *old_row = u64_scene_entry_slice_pair_map_get(held, removal->key);
            if (old_row)
                PUSH(&changes, {{true, old_row->first}, {}});
        }
    }
    return changes;
}

// snapshot.rs:1118-1130
// Fields that affect entry references or coverage. URL, route and Back guard can change alone.
static struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple snapshot_entry_shape(struct scene_entry entry) {
    return (struct u32_u32_u32_u32_u32_bool_bool_bool_bool_tuple){scene_entry_stack_order(&entry),
                                                                  entry.node,
                                                                  entry.outlet,
                                                                  entry.column & 3,
                                                                  entry.modal_group,
                                                                  entry.presentation
                                                                      == SCENE_PRESENTATION_SHEET,
                                                                  scene_entry_presenter_live(&entry),
                                                                  scene_entry_pane_hidden(&entry),
                                                                  scene_entry_stack(&entry).some};
}
