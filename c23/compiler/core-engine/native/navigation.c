// engine/core-engine/src/native/navigation.rs
#include "../core-engine.h"

// Off on Apple AppKit hosts and on the Android canvas (`exact_host_appkit`, `exact_android_canvas`).
#define LEADING_TITLES                                                                                       \
    ((!EXACT_CORE_PRODUCT || EXACT_LEADING_TITLES) && !EXACT_HOST_APPKIT && !EXACT_ANDROID_CANVAS)

#if EXACT_NATIVE
static bool navigation_owned(const struct properties_properties *props, enum string_property field,
                             struct slice_option *out, struct slice *error) {
    struct core_fault fault = {};
    if (properties_properties_owned(props, field, out, &fault))
        return true;
    *error = TEXT("AllocationRefused");
    return false;
}

static struct slice navigation_text_identity(void *context, struct slice text) {
    (void)context;
    return text;
}

// The carried value of a property of the row, when it has one.
static const struct columns_value *navigation_carried(const struct text_node *row,
                                                      enum generated_prop_id key) {
    struct set *columns = properties_properties_carried(&row->properties);
    return columns ? columns->get(columns->self, key) : nullptr;
}

// navigation.rs:71-88
bool navigation_node_in_subtree(const struct reader_projection *reader, const struct node_numbers *numbers,
                                uint32_t node, struct slot_id root) {
    struct slot_id_option cur = node_numbers_resolve(numbers, reader, node);
    while (cur.some) {
        if (slot_id_equal(cur.value, root))
            return true;
        struct slot_id_option next = {};
        struct text_node_option row = reader_projection_get(reader, cur.value);
        if (row.some && row.value.layout.some)
            next = row.value.layout.value.parent;
        cur = next;
    }
    return false;
}
#endif

// navigation.rs:93-101
uint32_t route_tree_facts(const struct route_tree *self, uint32_t id) {
    const struct nav_node *node = u32_nav_node_map_get(self->first, id);
    if (!node)
        UNREACHABLE("route tree without the node");
    bool back =
        self->second.some && node->props.name.some && slice_equal(self->second.value, node->props.name.value);
    return node->props.facts | (back ? FACT_BACK : 0);
}

// navigation.rs:102-104
struct u32_list route_tree_children(const struct route_tree *self, uint32_t id) {
    const struct nav_node *node = u32_nav_node_map_get(self->first, id);
    if (!node)
        UNREACHABLE("route tree without the node");
    return u32_list_clone(node->children);
}

// navigation.rs:109-115
#if EXACT_NATIVE
struct core_engine_navigation_navigation_option
navigation_with_bar_4294967295_core_engine_navigation_navigation(
    struct core_engine_navigation_navigation_option tree) {
    return tree;
}
#endif

// navigation.rs:109-115
#if EXACT_NATIVE
struct core_engine_navigation_navigation *
navigation_with_bar_4294967295_core_engine_navigation_navigation_mut(
    struct core_engine_navigation_navigation *tree) {
    return tree;
}
#endif

// navigation.rs:109-115
#if EXACT_NATIVE
const struct core_engine_navigation_navigation *
navigation_with_bar_4294967295_core_engine_navigation_navigation_ref(
    const struct core_engine_navigation_navigation *tree) {
    return tree;
}
#endif

#if EXACT_NATIVE
// navigation.rs:120-148
bool helpers_projection_publish_bars_and_dialogs(struct helpers_projection *self,
                                                 const struct core_session *core,
                                                 const struct node_numbers *numbers, struct u64_set pushed,
                                                 const struct plan *plan, bool dialogs,
                                                 struct native_tables_option links, struct slice *error) {
    struct reader_projection reader = core_session_reader(core);
    struct u32_slice_pair_list backs = {};
    struct core_engine_navigation_navigation *nav =
        navigation_with_bar_4294967295_core_engine_navigation_navigation_mut(self->nav.some ? &self->nav.value
                                                                                            : nullptr);
    if (nav
        && !core_engine_navigation_navigation_publish(nav, &reader, numbers, &self->tables.sides, pushed,
                                                      plan, &backs, error))
        return false;
    if (dialogs
        && !dialogs_publish(&self->dialogs, &self->tables, links, numbers, &self->rows, &reader, core, error))
        return false;
    nav = navigation_with_bar_4294967295_core_engine_navigation_navigation_mut(
        self->nav.some ? &self->nav.value : nullptr);
    if (nav) {
        struct scene_sides *sides = &self->tables.sides;
        EACH (back, backs) {
            uint32_t control =
                core_engine_navigation_navigation_find_back_control(nav, back->first, back->second, sides);
            struct chrome_slice_pair *chrome = u64_chrome_slice_pair_map_get(sides->chrome, back->first);
            if (!chrome)
                UNREACHABLE("navigation route without its chrome");
            chrome->first.back = control;
            slice_set_add(&nav->watched_names, back->second);
        }
    }
    return true;
}

// navigation.rs:152-165
struct core_engine_navigation_navigation core_engine_navigation_navigation_new(const struct plan *plan,
                                                                               bool drawn_bars,
                                                                               bool modal_back) {
    struct core_engine_navigation_navigation nav = {};
    nav.drawn_bars = drawn_bars;
    nav.modal_back = modal_back;
    uint32_t tabs = 0;
    EACH (route, plan->routes)
        if (route->tab)
            tabs++;
    nav.tabbed = tabs >= 2;
    EACH (split, plan->route_splits)
        PUSH(&nav.column_routes, split->route + 1);
    EACH (inspector, plan->route_inspectors)
        PUSH(&nav.column_routes, inspector->route + 1);
    return nav;
}

// navigation.rs:167-247
bool core_engine_navigation_navigation_extract(uint32_t node, const struct text_node *row,
                                               struct sites_site site, const struct plan *plan,
                                               struct u32_list_option children, struct nav_update *out,
                                               struct slice *error) {
    const struct properties_properties *props_read = &row->properties;
    struct bar_node bar = {};
    TRY(bar_read(row, site, plan, &bar, error));
    struct slice_option image = {};
    if (!navigation_owned(props_read, STRING_PROPERTY_IMAGE_SOURCE, &image, error))
        return false;
    struct slice_option symbol = {};
    if (image.some) {
        struct slice rest = {};
        if (slice_strip_prefix(image.value, TEXT("symbol:"), &rest))
            symbol = (struct slice_option){true, symbols_apple_symbol_name(rest)};
    }
    bool leading_title = LEADING_TITLES && (bar.facts & FACT_HEADING) != 0 && row->layout.some
                         && text_presentation_own_alignment(row->layout.value.text)
                         && (row->layout.value.text.alignment == 1 || row->layout.value.text.alignment == 5);
    struct slice_option name = {};
    if (!navigation_owned(props_read, STRING_PROPERTY_ID, &name, error))
        return false;
    struct slice_option key = {};
    if (!navigation_owned(props_read, STRING_PROPERTY_NAVIGATION_KEY, &key, error))
        return false;
    struct slice_option scroll_selector = {};
    if (!navigation_owned(props_read, STRING_PROPERTY_NAVIGATION_SCROLL, &scroll_selector, error))
        return false;
    struct nav_route_option route = {};
    if (key.some || bar.bar.some || scroll_selector.some) {
        struct slice mode_text = bar.bar.some ? bar.bar.value : TEXT("auto");
        uint32_t mode = 0;
        struct core_fault fault = {};
        if (!properties_properties_navigation_mode(mode_text, &mode, &fault)) {
            *error = format("navigationBar `{}` is unknown; use auto, none, transparent, clear or opaque",
                            mode_text);
            return false;
        }
        struct slice_option back = {};
        if (!navigation_owned(props_read, STRING_PROPERTY_NAVIGATION_BACK, &back, error))
            return false;
        struct u64_option parsed_key = {};
        uint64_t key_number = 0;
        if (key.some && slice_u64(key.value, &key_number))
            parsed_key = (struct u64_option){true, key_number};
        struct slice_option source_selector = {};
        const struct columns_value *source = navigation_carried(row, GENERATED_PROP_ID_NAVIGATION_SOURCE);
        if (source && source->kind == COLUMNS_VALUE_STR)
            source_selector = (struct slice_option){
                true, core_scene_delta_text_with_str_slice(&source->str, navigation_text_identity, nullptr)};
        route = (struct nav_route_option){true,
                                          {.node = node,
                                           .key = parsed_key,
                                           .back = back,
                                           .mode = mode,
                                           .scroll_selector = scroll_selector,
                                           .source_selector = source_selector}};
    }
    bool scrolls =
        bar.node_type == GENERATED_NODE_TYPE_SCROLL_VIEW || bar.node_type == GENERATED_NODE_TYPE_LIST;
    bool implicit_background =
        (route.some || (scrolls && name.some)) && sites_site_implicit_background(&site, plan);
    bool bottom_toolbar = false;
    if (EXACT_IOS && bar.role.some && slice_is(bar.role.value, "toolbar")) {
        const struct columns_value *placement = navigation_carried(row, GENERATED_PROP_ID_TOOLBAR_PLACEMENT);
        bottom_toolbar = placement && placement->kind == COLUMNS_VALUE_STR
                         && scene_delta_text_equal_slice(&placement->str, TEXT("bottom"));
    }
    struct slice_option control = sites_site_control(&site, plan);
    bool progress = control.some && slice_is(control.value, "progress");
    bool readout_kind = bar.node_type == GENERATED_NODE_TYPE_TEXT
                        || bar.node_type == GENERATED_NODE_TYPE_IMAGE
                        || (bar.node_type == GENERATED_NODE_TYPE_CONTROL && progress);
    *out = (struct nav_update){
        .props =
            {
                .facts = bar.facts,
                .name = name,
                .bottom_toolbar = bottom_toolbar,
                .search_control = bar.search_control,
                .scopes_on_entry = bar.scopes_on_entry,
                .button_role = bar.button_role,
                .scrolls = scrolls,
                .implicit_background = implicit_background,
                .disabled = bar.disabled,
                .readout_kind = readout_kind,
                .leading_title = leading_title,
                .symbol = symbol,
            },
        .children = children,
        .route = route,
#if EXACT_ROUTE_FLIGHTS
        .shared = shared_name(row),
#endif
    };
    return true;
}

// navigation.rs:249-259
bool core_engine_navigation_navigation_node(struct core_engine_navigation_navigation *self,
                                            const struct host_row *host,
                                            struct scene_kind_sites_site_pair site, const struct plan *plan,
                                            struct slice *error) {
    struct nav_update update = {};
    struct u32_list_option children = {true, u32_list_clone(host->children)};
    TRY(core_engine_navigation_navigation_extract(host->node, &host->row, site.second, plan, children,
                                                  &update, error));
    core_engine_navigation_navigation_apply(self, host->node, update);
    return true;
}

// navigation.rs:261-280
void core_engine_navigation_navigation_apply(struct core_engine_navigation_navigation *self, uint32_t node,
                                             struct nav_update update) {
#if EXACT_ROUTE_FLIGHTS
    shared_names_set(&self->shared, node, update.shared);
#endif
    struct nav_node *held = u32_nav_node_map_entry(&self->nodes, node, nullptr);
    if (!slice_option_equal(held->props.name, update.props.name)) {
        native_remove_named_node(&self->names, TAKE(&held->props.name), node);
        if (update.props.name.some) {
            struct u32_set *set = slice_u32_set_map_entry(&self->names, update.props.name.value, nullptr);
            u32_set_add(set, node);
        }
    }
    held->props = update.props;
    if (update.children.some)
        held->children = update.children.value;
    if (update.route.some)
        u32_nav_route_map_put(&self->routes, node, update.route.value);
    else
        u32_nav_route_map_remove(&self->routes, node, nullptr);
}

// navigation.rs:282-288
void core_engine_navigation_navigation_remove(struct core_engine_navigation_navigation *self, uint32_t node) {
#if EXACT_ROUTE_FLIGHTS
    shared_names_set(&self->shared, node, (struct slice_option){});
#endif
    u32_nav_route_map_remove(&self->routes, node, nullptr);
    struct nav_node removed = {};
    struct slice_option name = {};
    if (u32_nav_node_map_remove(&self->nodes, node, &removed))
        name = removed.props.name;
    native_remove_named_node(&self->names, name, node);
}

// navigation.rs:291-304
const struct scene_entry *core_engine_navigation_navigation_beneath(uint64_t key,
                                                                    const struct scene_sides *sides) {
    struct scene_entry_slice_pair *page = u64_scene_entry_slice_pair_map_get(sides->entries, key);
    if (!page)
        return nullptr;
    const struct scene_entry *best = nullptr;
    uint32_t best_order = 0;
    EACH (pair, sides->entries) {
        const struct scene_entry *entry = &pair->value.first;
        if (entry->outlet != page->first.outlet || entry->modal_group != page->first.modal_group
            || entry->presented_stack != page->first.presented_stack)
            continue;
        uint32_t order = scene_entry_stack_order(entry);
        if (order >= scene_entry_stack_order(&page->first))
            continue;
        if (!best || order >= best_order) {
            best = entry;
            best_order = order;
        }
    }
    return best;
}

// navigation.rs:307-320
struct u32_option core_engine_navigation_navigation_source_beneath(
    const struct core_engine_navigation_navigation *self, const struct reader_projection *reader,
    const struct node_numbers *numbers, const struct nav_route *route, struct slice name,
    const struct scene_sides *sides) {
    struct u32_set *named = slice_u32_set_map_get(self->names, name);
    if (!named || !route->key.some)
        return (struct u32_option){};
    const struct scene_entry *beneath = core_engine_navigation_navigation_beneath(route->key.value, sides);
    if (!beneath)
        return (struct u32_option){};
    struct slot_id_option root = node_numbers_resolve(numbers, reader, beneath->node);
    if (!root.some)
        return (struct u32_option){};
    struct u32_set candidates = *named;
    EACH (node, candidates) {
        if (navigation_node_in_subtree(reader, numbers, *node, root.value))
            return (struct u32_option){true, *node};
    }
    return (struct u32_option){};
}
#endif
