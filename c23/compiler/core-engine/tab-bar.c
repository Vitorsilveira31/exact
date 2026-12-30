// engine/core-engine/src/tab_bar.rs
#include "core-engine.h"

#if EXACT_NATIVE
static bool core_engine_navigation_navigation_watches(const struct core_engine_navigation_navigation *self,
                                                      struct slice_option name);
static bool core_engine_navigation_navigation_same_row(const struct core_engine_navigation_navigation *self,
                                                       uint32_t node, const struct nav_update *update);
#endif

#if EXACT_NATIVE
// tab_bar.rs:25-33
void publication_sites_publish_tab_bars(struct publication_sites *self,
                                        const struct reader_projection *reader,
                                        const struct node_numbers *numbers, struct scene_tables *tables,
                                        bool tabbed) {
    tab_bar_publish(tabbed, reader, numbers, tables, !self->drawn_bars);
}
#endif

#if EXACT_NATIVE
// tab_bar.rs:55-60, the closure `same`: whether the row is a bar row that the published navigation
// still says, that is, `same(row) == Some(true)`.
static bool keeps_row(struct publication_sites *self, const struct core_plan_paint_reader *core,
                      const struct node_numbers *numbers, const struct core_engine_navigation_navigation *nav,
                      const struct text_node *row) {
    struct u32_option node = node_numbers_held(numbers, row->id);
    if (!node.some)
        return false;
    struct scene_kind_sites_site_pair_option site = publication_sites_site(self, core->core, row->id);
    if (!site.some)
        return false;
    struct nav_update update = {};
    struct slice error = {};
    if (!core_engine_navigation_navigation_extract(node.value, row, site.value.second, self->plan,
                                                   (struct u32_list_option){}, &update, &error))
        return false;
    return core_engine_navigation_navigation_same_row(nav, node.value, &update);
}
#endif

#if EXACT_NATIVE
// tab_bar.rs:36-62
bool publication_sites_keeps_bars(struct publication_sites *self, const struct core_plan_paint_reader *core,
                                  const struct node_numbers *numbers, const struct helpers_projection *last,
                                  struct text_node_list updates, struct u64_set pushed,
                                  const struct snapshot_snapshot *scene) {
    // The default SELECT (`u32::MAX`) has the native bar flag, so the check for its absence is dropped.
    if (!last->nav.some)
        return !self->navigation;
    const struct core_engine_navigation_navigation *nav = &last->nav.value;
    if (!u64_set_equal(nav->last_pushed, pushed))
        return false;
    struct bar_reads reads = bar_reads_new(nav, &last->tables.sides, scene);
    EACH (row, updates) {
        struct u32_option node = node_numbers_held(numbers, row->id);
        if (!node.some || bar_reads_touch(&reads, node.value))
            return false;
    }
    EACH (row, updates) {
        if (!keeps_row(self, core, numbers, nav, row))
            return false;
    }
    return true;
}

// tab_bar.rs:69-98
bool core_engine_navigation_navigation_unchanged(const struct core_engine_navigation_navigation *self,
                                                 struct size_u32_u64_triple_list removed,
                                                 struct u32_list rebuilt,
                                                 struct u32_nav_update_pair_list nav_updates,
                                                 struct u64_set pushed, const struct scene_sides *sides,
                                                 const struct snapshot_snapshot *scene) {
#if EXACT_ROUTE_FLIGHTS
    EACH (r, removed) {
        if (core_engine_navigation_navigation_shared_name(self, r->second).some)
            return false;
    }
#endif
    if (!u64_set_equal(self->last_pushed, pushed))
        return false;
    EACH (r, removed) {
        struct nav_node *old = u32_nav_node_map_get(self->nodes, r->second);
        struct slice_option name = old ? old->props.name : (struct slice_option){};
        if (u32_nav_route_map_has(self->routes, r->second)
            || core_engine_navigation_navigation_watches(self, name))
            return false;
    }
    EACH (pair, nav_updates) {
        if (!core_engine_navigation_navigation_same_row(self, pair->first, &pair->second))
            return false;
    }
    struct bar_reads reads = bar_reads_new(self, sides, scene);
    EACH (node, rebuilt) {
        if (bar_reads_touch(&reads, *node))
            return false;
    }
    return true;
}

// tab_bar.rs:100-102
static bool core_engine_navigation_navigation_watches(const struct core_engine_navigation_navigation *self,
                                                      struct slice_option name) {
    return name.some && slice_set_has(self->watched_names, name.value);
}

// tab_bar.rs:105-117
// Whether a row says what it said when the bars were published, or is new and not named.
static bool core_engine_navigation_navigation_same_row(const struct core_engine_navigation_navigation *self,
                                                       uint32_t node, const struct nav_update *update) {
#if EXACT_ROUTE_FLIGHTS
    // An edit can give a row the name a later push will look for.
    struct slice_option shared = core_engine_navigation_navigation_shared_name(self, node);
    if (shared.some != update->shared.some
        || (shared.some && !slice_equal(shared.value, update->shared.value)))
        return false;
#endif
    if (update->route.some || u32_nav_route_map_has(self->routes, node))
        return false;
    struct nav_node *old = u32_nav_node_map_get(self->nodes, node);
    if (!old)
        return !core_engine_navigation_navigation_watches(self, update->props.name);
    return nav_props_equal(&old->props, &update->props);
}
#endif

#if EXACT_NATIVE
// The nodes above `tip`, its ancestors included, in `above`; a node already there ends the walk.
static void add_ancestors(struct u32_set *above, const struct snapshot_snapshot *scene, uint32_t tip) {
    struct u32_option next = {true, tip};
    while (next.some && u32_set_add(above, next.value))
        next = snapshot_snapshot_parent(scene, next.value);
}
#endif

#if EXACT_NATIVE
// tab_bar.rs:132-152
struct bar_reads bar_reads_new(const struct core_engine_navigation_navigation *nav,
                               const struct scene_sides *sides, const struct snapshot_snapshot *scene) {
    struct u32_set above = {};
    EACH (entry, sides->chrome) {
        if (entry->value.first.back != 0)
            add_ancestors(&above, scene, entry->value.first.back);
    }
    EACH (route, nav->routes)
        add_ancestors(&above, scene, route->key);
    struct u32_set entries = {};
    if (nav->tabbed) {
        EACH (entry, sides->entries)
            u32_set_add(&entries, entry->value.first.node);
    }
    return (struct bar_reads){nav, sides, scene, above, entries};
}

// tab_bar.rs:155-174
bool bar_reads_touch(const struct bar_reads *self, uint32_t node) {
    if (u32_set_has(self->above, node))
        return true;
    uint32_t cur = node;
    bool in_entry = false;
    while (true) {
        const struct nav_node *n = u32_nav_node_map_get(self->nav->nodes, cur);
        if ((n && (n->props.bottom_toolbar || (n->props.facts & FACT_HEADER) != 0))
            || u64_scene_covered_slice_pair_map_has(self->sides->covered, cur)
            || u64_chrome_item_slice_pair_map_has(self->sides->chrome_items, cur))
            return true;
        in_entry = in_entry || (cur != node && u32_set_has(self->entries, cur));
        struct u32_option parent = snapshot_snapshot_parent(self->scene, cur);
        if (!parent.some)
            return self->nav->tabbed && !in_entry;
        cur = parent.value;
    }
}
#endif

#if EXACT_NATIVE
// publication.rs:165-169, `side` and `insert` for the four rows that the bars publish.
static void side_covered(struct scene_sides *sides, struct scene_covered row) {
    u64_scene_covered_slice_pair_map_put(scene_covered_of_mut(sides), scene_covered_key(row),
                                         (struct scene_covered_slice_pair){.first = row});
}

static void side_accessory(struct scene_sides *sides, struct tab_bar_accessory row) {
    u64_tab_bar_accessory_slice_pair_map_put(tab_bar_accessory_of_mut(sides), tab_bar_accessory_key(row),
                                             (struct tab_bar_accessory_slice_pair){.first = row});
}

static void side_tab_bar(struct scene_sides *sides, struct tab_bar row) {
    u64_tab_bar_slice_pair_map_put(tab_bar_of_mut(sides), tab_bar_key(row),
                                   (struct tab_bar_slice_pair){.first = row});
}

static void insert_item(struct scene_sides *sides, struct tab_bar_item row, struct slice text) {
    u64_tab_bar_item_slice_pair_map_put(tab_bar_item_of_mut(sides), tab_bar_item_key(row),
                                        (struct tab_bar_item_slice_pair){row, text});
}

// The reader of a text property's value, as the `word` closure reads it: the value's code, or 0.
static uint32_t carried_word(struct set *carried, enum generated_prop_id key,
                             uint32_t (*code)(void *context, struct slice word)) {
    const struct columns_value *value = carried ? carried->get(carried->self, key) : nullptr;
    if (!value || value->kind != COLUMNS_VALUE_STR)
        return 0;
    return scene_delta_text_with_str_u32(&value->str, code, nullptr);
}

static uint32_t minimize_code(void *context, struct slice word) {
    (void)context;
    if (slice_is(word, "never"))
        return 1;
    if (slice_is(word, "on-scroll-down"))
        return 2;
    if (slice_is(word, "on-scroll-up"))
        return 3;
    return 0;
}

static uint32_t adaptive_code(void *context, struct slice word) {
    (void)context;
    return slice_is(word, "sidebar-adaptable");
}

static bool is_vertical(void *context, struct slice word) {
    (void)context;
    return slice_equal_ignore_case(word, TEXT("vertical"));
}

// tab_bar.rs:259-268, the accessibility orientation of a row is vertical.
static bool carried_vertical(struct set *carried) {
    const struct columns_value *value =
        carried ? carried->get(carried->self, GENERATED_PROP_ID_ACCESSIBILITY_ORIENTATION) : nullptr;
    return value && value->kind == COLUMNS_VALUE_STR
           && scene_delta_text_with_str_bool(&value->str, is_vertical, nullptr);
}

// tab_bar.rs:265-268, the role tokens have the word `tablist`.
static bool has_tablist_word(struct slice roles) {
    EACH (word, slice_split_ascii_whitespace(roles)) {
        if (slice_equal_ignore_case(*word, TEXT("tablist")))
            return true;
    }
    return false;
}

// tab_bar.rs:288-292, every tab has a symbol and a title.
static bool all_tabs_named(struct tab_spec_list tabs) {
    EACH (tab, tabs) {
        if (tab->symbol.length == 0 || tab->title.length == 0)
            return false;
    }
    return true;
}
#endif

// A node of the walk over the root subtrees: the node, its parent, and whether an ancestor is hidden or inert.
struct tab_walk {
    uint32_t node;
    struct u32_option parent;
    bool ancestor_hidden;
    bool inert;
};
LIST(tab_walk_list, struct tab_walk);

// A tab list that the walk found: its node and parent, its tabs and the two modes of its bar.
struct tab_bar_found {
    uint32_t node;
    struct u32_option parent;
    bool ancestor_hidden;
    bool hidden;
    struct tab_spec_list tabs;
    uint32_t minimize, adaptive;
};

#if EXACT_NATIVE
// tab_bar.rs:179-377
void tab_bar_publish(bool tabbed, const struct reader_projection *reader, const struct node_numbers *numbers,
                     struct scene_tables *tables, bool emit_covered) {
    tables->sides.tab_bars = (struct u64_tab_bar_slice_pair_map){};
    tables->sides.tab_bar_items = (struct u64_tab_bar_item_slice_pair_map){};
    tables->sides.tab_bar_accessories = (struct u64_tab_bar_accessory_slice_pair_map){};

    // Only project native tab bar chrome for plans declaring >= 2 `tab` routes (`LLP 1212`).
    if (!tabbed)
        return;

    // Collect every route entry node and find the currently presented non-modal outlet
    // (`presented_stack != 0` when tabbed, falling back to the first non-modal outlet).
    struct u32_set route_nodes = {};
    uint32_t presented_outlet = 0, fallback_outlet = 0;
    EACH (entry_pair, tables->sides.entries) {
        const struct scene_entry *entry = &entry_pair->value.first;
        if (entry->node != 0)
            u32_set_add(&route_nodes, entry->node);
        if (entry->modal_group == 0 && entry->outlet != 0) {
            if (entry->presented_stack != 0 && presented_outlet == 0)
                presented_outlet = entry->outlet;
            if (fallback_outlet == 0)
                fallback_outlet = entry->outlet;
        }
    }
    uint32_t primary_outlet = presented_outlet != 0 ? presented_outlet : fallback_outlet;
    if (primary_outlet == 0)
        return;

    struct u32_size_map item_index = {};
    for (uint32_t i = 0; i < tables->items.count; i++)
        u32_size_map_put(&item_index, tables->items.at[i].node.node, i);

    // Walk root subtrees outside route content tracking ancestor `display: none`. The first
    // shown list is the native bar. With none shown, the first list stays published as hidden.
    bool have_unshown = false;
    struct tab_bar_found unshown = {};
    struct tab_walk_list stack = {};
    EACH_BACK (root, tables->roots)
        PUSH(&stack, ((struct tab_walk){*root, {}, false, false}));
    struct tab_bar_found found = {};
    while (true) {
        struct tab_walk *top = POP(&stack);
        if (!top) {
            if (!have_unshown)
                return;
            found = unshown;
            break;
        }
        struct tab_walk walk = *top;
        if (u32_set_has(route_nodes, walk.node))
            continue;
        size_t *item_at = u32_size_map_get(item_index, walk.node);
        if (!item_at)
            continue;
        size_t idx = *item_at;
        struct slot_id_option slot = node_numbers_resolve(numbers, reader, walk.node);
        if (!slot.some)
            continue;
        struct text_node_option row = reader_projection_get(reader, slot.value);
        if (!row.some)
            continue;
        bool self_hidden = row.value.layout.some && row.value.layout.value.display == VALUE_DISPLAY_NONE;
        bool hidden = walk.ancestor_hidden || self_hidden;
        bool inert = walk.inert || (tables->items.at[idx].node.flags & AUTHOREDINERT) != 0;
        struct slice_option role = {};
        struct core_fault fault = {};
        if (!properties_properties_owned(&row.value.properties, STRING_PROPERTY_ROLE_TOKENS, &role, &fault))
            role = (struct slice_option){};
        if (role.some && has_tablist_word(role.value)) {
            bool authored_none = row.value.layout.some && (row.value.layout.value.appearance & 0x0b) == 10;
            struct set *carried = properties_properties_carried(&row.value.properties);
            bool vertical = carried_vertical(carried);
            if (!authored_none && !vertical) {
                struct tab_spec_list_option tabs = tab_bar_collect_tabs(tables->items.at[idx].children, inert,
                                                                        reader, numbers, item_index, tables
#if EXACT_TAB_IMAGES
                                                                        ,
                                                                        emit_covered
#endif
                );
                if (tabs.some && tabs.value.count >= 2 && all_tabs_named(tabs.value)) {
                    uint32_t minimize =
                        carried_word(carried, GENERATED_PROP_ID_TAB_BAR_MINIMIZE, minimize_code);
                    uint32_t adaptive =
                        carried_word(carried, GENERATED_PROP_ID_TOOLBAR_PLACEMENT, adaptive_code);
                    struct tab_bar_found bar = {
                        walk.node, walk.parent, walk.ancestor_hidden, hidden, tabs.value, minimize, adaptive};
                    if (!hidden) {
                        found = bar;
                        break;
                    }
                    if (!have_unshown) {
                        unshown = bar;
                        have_unshown = true;
                    }
                }
            }
            continue;
        }
        EACH_BACK (child, tables->items.at[idx].children)
            PUSH(&stack, ((struct tab_walk){*child, {true, walk.node}, hidden, inert}));
    }

    uint32_t accessory = tab_bar_find_accessory(found.parent, found.ancestor_hidden, route_nodes, reader,
                                                numbers, item_index, tables);

    uint32_t selected_index = 0;
    for (uint32_t i = 0; i < found.tabs.count; i++) {
        if (found.tabs.at[i].selected) {
            selected_index = i;
            break;
        }
    }

    // UIKit replaces every such row with a bar of its own, AppKit only one that asks for a sidebar.
    if (emit_covered && (found.adaptive != 0 || !EXACT_HOST_APPKIT))
        side_covered(&tables->sides, scene_covered_new(found.node, 1));
    if (accessory != 0)
        side_accessory(&tables->sides, tab_bar_accessory_new(accessory, found.node));
    side_tab_bar(&tables->sides,
                 tab_bar_new(found.node, primary_outlet, accessory, found.hidden, selected_index,
                             found.tabs.count, found.minimize, found.adaptive));
    for (uint32_t i = 0; i < found.tabs.count; i++) {
        const struct tab_spec *tab = &found.tabs.at[i];
#if EXACT_TAB_IMAGES
        if (tab->image.some)
            side_covered(&tables->sides, scene_covered_new(tab->image.value, 1));
#endif
        uint32_t flags = (uint32_t)tab->selected | ((uint32_t)tab->disabled << 1)
                         | ((uint32_t)tab->is_search << 2) | ((uint32_t)tab->untitled << 3)
                         | ((uint32_t)tab->inert << 4);
        struct slice spec = tab_bar_encode_tab_spec(tab->title, tab->symbol, tab->badge);
        insert_item(&tables->sides, tab_bar_item_new(tab->node, found.node, i, flags), spec);
    }
}
#endif
