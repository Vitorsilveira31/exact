// engine/core-engine/src/native/navigation/items.rs
#include "../../core-engine.h"

enum : uint32_t { TOOL = 64 };
enum : uint32_t { ITEMS_SPACE = 128 };
enum : uint32_t { READOUT = 32 };

LIST(navigation_item_list, struct chrome_item_slice_pair);

// The side of the scene table, which `publication_side` and `publication_insert` take with the row.
static const struct side *table_side(enum scene_table table) {
    EACH_SIDE(side)
    if (side->table == table)
        return side;
    UNREACHABLE("scene table without a side");
}

// A node that the navigation indexes by id: the Rust map index panics when the id is absent.
static const struct nav_node *nav_node_at(const struct core_engine_navigation_navigation *self, uint32_t id) {
    const struct nav_node *node = u32_nav_node_map_get(self->nodes, id);
    if (!node)
        UNREACHABLE("navigation node missing");
    return node;
}

#if EXACT_NATIVE
// items.rs:13-38
uint32_t core_engine_navigation_navigation_find_back_control(
    const struct core_engine_navigation_navigation *self, uint32_t route, struct slice back_name,
    const struct scene_sides *sides) {
    if (!slice_u32_set_map_has(self->names, back_name))
        return 0;
#if !EXACT_INVOKERS
    (void)sides;
#endif
    struct u32_list stack = {};
    PUSH(&stack, route);
    uint32_t *top;
    while ((top = POP(&stack))) {
        uint32_t cur = *top;
        const struct nav_node *node = u32_nav_node_map_get(self->nodes, cur);
        if (!node)
            continue;
        if (cur != route && (u32_nav_route_map_has(self->routes, cur) || (node->props.facts & FACT_HIDDEN)))
            continue;
        if (node->props.name.some && slice_equal(node->props.name.value, back_name)
            && ((node->props.facts & PRESS)
#if EXACT_INVOKERS
                || (self->modal_back && native_modal_target(sides->invocations, cur).some)
#endif
                    ))
            return cur;
        for (uint32_t i = node->children.count; i-- > 0;)
            PUSH(&stack, node->children.at[i]);
    }
    return 0;
}

// items.rs:41-84
// `search` says that the page's navigation item has room for a search controller.
void core_engine_navigation_navigation_publish_toolbar(const struct core_engine_navigation_navigation *self,
                                                       const struct reader_projection *reader,
                                                       const struct node_numbers *numbers,
                                                       struct scene_sides *sides, uint32_t route,
                                                       bool search) {
    const uint32_t *last = LAST(nav_node_at(self, route)->children);
    if (!last)
        return;
    uint32_t bar = *last;
    const struct nav_node *row = nav_node_at(self, bar);
    if (!row->props.bottom_toolbar || (row->props.facts & (FACT_HIDDEN | FACT_AUTHORED)))
        return;
    // Cover the row only when UIKit can represent every visible child.
    struct navigation_item_list items = {};
    for (size_t ordinal = 0; ordinal < row->children.count; ordinal++) {
        uint32_t id = row->children.at[ordinal];
        const struct nav_props *props = &nav_node_at(self, id)->props;
        if (props->facts & FACT_HIDDEN)
            continue;
        struct chrome_item_slice_pair_option item = {};
        if (props->facts & SEARCH) {
            if (search) {
                search = false;
                uint32_t flags =
                    core_engine_navigation_navigation_search_item(self, reader, numbers, id, route, bar)
                        .first;
                flags = TOOL | flags | ((uint32_t)props->disabled << 1);
                item = (struct chrome_item_slice_pair_option){
                    true,
                    {chrome_item_new(id, route, bar, (uint32_t)ordinal, flags, 0),
                     navigation_encode_chrome_spec(TEXT(""), TEXT(""), TEXT(""))},
                };
            }
        } else {
            item = core_engine_navigation_navigation_bar_item(self, sides, id, route, bar, ordinal, TOOL);
        }
        if (!item.some)
            return;
        PUSH(&items, item.value);
    }
    bool any_visible = false;
    EACH (item, items) {
        if ((item->first.flags & ITEMS_SPACE) == 0) {
            any_visible = true;
            break;
        }
    }
    if (!any_visible)
        return;
    struct scene_covered covered = scene_covered_new(bar, 1);
    publication_side(table_side(SCENE_TABLE_COVERED), sides, &covered);
    EACH (item, items)
        publication_insert(table_side(SCENE_TABLE_CHROME_ITEM), sides, &item->first, item->second);
}

// items.rs:87-114
// The tabs of the header's tab list, each with the list it belongs to.
void core_engine_navigation_navigation_publish_segments(const struct core_engine_navigation_navigation *self,
                                                        struct scene_sides *sides, uint32_t list,
                                                        uint32_t route, uint32_t header) {
    size_t ordinal = 0;
    struct u32_list stack = {};
    PUSH(&stack, list);
    uint32_t *top;
    while ((top = POP(&stack))) {
        uint32_t id = *top;
        const struct nav_node *node = u32_nav_node_map_get(self->nodes, id);
        if (!node)
            continue;
        if (node->props.facts & (FACT_HIDDEN | FACT_LAYER))
            continue;
        struct chrome_item_slice_pair_option item = {};
        if (id != list)
            item =
                core_engine_navigation_navigation_bar_item(self, sides, id, route, header, ordinal, SEGMENT);
        if (item.some && (item.value.first.flags & READOUT))
            item = (struct chrome_item_slice_pair_option){};
        if (!item.some) {
            for (uint32_t i = node->children.count; i-- > 0;)
                PUSH(&stack, node->children.at[i]);
            continue;
        }
        const struct scene_authored_slice_pair *role =
            u64_scene_authored_slice_pair_map_get(sides->roles, (uint64_t)id);
        bool selected = role && (role->first.state & STATE_SELECTED);
        item.value.first.flags |= selected ? ITEMS_SELECTED : 0;
        item.value.first.results = list;
        publication_insert(table_side(SCENE_TABLE_CHROME_ITEM), sides, &item.value.first, item.value.second);
        ordinal++;
    }
}

// items.rs:116-161
struct chrome_item_slice_pair_option core_engine_navigation_navigation_bar_item(
    const struct core_engine_navigation_navigation *self, const struct scene_sides *sides, uint32_t id,
    uint32_t route, uint32_t bar, size_t ordinal, uint32_t flags) {
    const struct nav_node *node = u32_nav_node_map_get(self->nodes, id);
    if (!node)
        return (struct chrome_item_slice_pair_option){};
    uint32_t facts = node->props.facts;
    bool action = (facts & (PRESS | OPENS | FACT_DISABLED | FACT_LINK)) != 0;
    bool readout = flags != TOOL && node->props.readout_kind && node->children.count == 0
                   && (facts & STATUS) != 0 && !action;
    if (!action && !readout) {
        if (flags == TOOL && facts == FACT_BOX && node->children.count == 0)
            return (struct chrome_item_slice_pair_option){
                true,
                {chrome_item_new(id, route, bar, (uint32_t)ordinal, flags | ITEMS_SPACE, 0),
                 (struct slice){}},
            };
        return (struct chrome_item_slice_pair_option){};
    }
    struct slice_slice_slice_triple spec =
        core_engine_navigation_navigation_chrome_item_spec(self, id, sides);
    uint32_t role = node->props.button_role;
    if (!readout && role == 0 && spec.first.length == 0 && spec.second.length == 0 && spec.third.length == 0)
        return (struct chrome_item_slice_pair_option){};
    bool disabled = node->props.disabled
                    || (!readout && (facts & (PRESS | OPENS)) == 0
                        && !u64_scene_href_slice_pair_map_has(sides->hrefs, (uint64_t)id));
    uint32_t row_flags = flags | ((uint32_t)disabled << 1) | (readout ? READOUT : 0) | (role << 13);
    if (node->props.search_control) {
        const struct scene_authored_slice_pair *p =
            u64_scene_authored_slice_pair_map_get(sides->roles, (uint64_t)id);
        bool pressed = p && (p->first.state & PRESSED);
        bool selector = (facts & PRESS) == 0;
        row_flags |= (1u << 11) | ((uint32_t)pressed << 9) | ((uint32_t)selector << 10)
                     | ((uint32_t)node->props.scopes_on_entry << 15);
    }
    return (struct chrome_item_slice_pair_option){
        true,
        {chrome_item_new(id, route, bar, (uint32_t)ordinal, row_flags, 0),
         navigation_encode_chrome_spec(spec.first, spec.second, spec.third)},
    };
}
#endif
