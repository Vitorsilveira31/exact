// engine/core-engine/src/native/navigation/shared.rs
#include "../../core-engine.h"

// The elements of one name on a page, by the visit of the page that holds them; None when the page holds two.
MAP(shared_visit_holders, uint64_t, struct u32_option, u64_order);

// The side of the scene table, which `publication_insert` takes with the row.
static const struct side *table_side(enum scene_table table) {
    EACH_SIDE(side)
    if (side->table == table)
        return side;
    UNREACHABLE("scene table without a side");
}

// The visit of the page that the element is on, or the page beneath its stack, found through the
// element's host number; None when the page is not shown.
static struct u64_option shared_page(const struct reader_projection *reader,
                                     const struct node_numbers *numbers, const struct scene_sides *sides,
                                     uint32_t node) {
    struct slot_id_option slot = node_numbers_resolve(numbers, reader, node);
    while (slot.some) {
        struct text_node_option row = reader_projection_get(reader, slot.value);
        if (!row.some || !row.value.layout.some)
            return (struct u64_option){};
        struct layout_output layout = row.value.layout.value;
        if (layout.display == VALUE_DISPLAY_NONE)
            return (struct u64_option){};
        struct u32_option held = node_numbers_held(numbers, slot.value);
        EACH (entry, sides->entries) {
            if (held.some && entry->value.first.node == held.value)
                return (struct u64_option){true, entry->value.first.visit};
        }
        slot = layout.parent;
    }
    return (struct u64_option){};
}

#if EXACT_NATIVE && EXACT_ROUTE_FLIGHTS
// shared.rs:11-14
struct slice_option shared_name(const struct text_node *row) {
    struct slice_option name = carried_owned_text(&row->properties, GENERATED_PROP_ID_SHARED_ELEMENT);
    if (name.some && name.value.length == 0)
        return (struct slice_option){};
    return name;
}

// shared.rs:17-26
void shared_names_set(struct shared_names *self, uint32_t node, struct slice_option name) {
    const struct slice *old = u32_slice_map_get(self->by_node, node);
    bool same = old ? (name.some && slice_equal(*old, name.value)) : !name.some;
    if (same)
        return;
    struct slice removed;
    struct slice_option previous = {};
    if (u32_slice_map_remove(&self->by_node, node, &removed))
        previous = (struct slice_option){true, removed};
    native_remove_named_node(&self->nodes, previous, node);
    if (name.some) {
        struct u32_set *set = slice_u32_set_map_entry(&self->nodes, name.value, nullptr);
        u32_set_add(set, node);
        u32_slice_map_put(&self->by_node, node, name.value);
    }
}

// shared.rs:30-72
// Give each element the one of the same name on the page beneath. A name that a page has
// twice pairs nothing (D1).
void shared_names_publish(const struct shared_names *self, const struct reader_projection *reader,
                          const struct node_numbers *numbers, struct scene_sides *sides) {
    struct route_source_list rows = {};
    EACH (names, self->nodes) {
        if (names->value.count < 2)
            continue;
        struct shared_visit_holders holders = {};
        EACH (node_ptr, names->value) {
            uint32_t node = *node_ptr;
            struct u64_option visit = shared_page(reader, numbers, sides, node);
            if (!visit.some)
                continue;
            bool fresh;
            struct u32_option *holder = shared_visit_holders_entry(&holders, visit.value, &fresh);
            if (fresh)
                *holder = (struct u32_option){true, node};
            else if (holder->some && holder->value != node)
                *holder = (struct u32_option){};
        }
        EACH (held, holders) {
            struct u32_option source = {};
            const struct scene_entry *beneath = core_engine_navigation_navigation_beneath(held->key, sides);
            if (beneath) {
                const struct u32_option *found = shared_visit_holders_get(holders, beneath->visit);
                if (found)
                    source = *found;
            }
            if (held->value.some && source.some)
                PUSH(&rows, route_source_new(held->value.value, source.value));
        }
    }
    EACH (row, rows)
        publication_insert(table_side(SCENE_TABLE_ROUTE_SOURCE), sides, row, (struct slice){});
}

// shared.rs:76-78
struct slice_option core_engine_navigation_navigation_shared_name(
    const struct core_engine_navigation_navigation *self, uint32_t node) {
    const struct slice *name = u32_slice_map_get(self->shared.by_node, node);
    return name ? (struct slice_option){true, *name} : (struct slice_option){};
}
#endif
