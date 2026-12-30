// engine/core-engine/src/reorder.rs
#include "core-engine.h"

struct reorder_handle_row {
    uint32_t node, list, row;
    bool disabled;
    struct slice id;
};
LIST(collect_handle_rows, struct reorder_handle_row);
SET(collect_handled_lists, struct slot_id, slot_id_order);
#if EXACT_LIST_SELECTION
MAP(collect_active_lists, struct slot_id, struct u32_bool_pair, slot_id_order);
#else
MAP(collect_active_lists, struct slot_id, uint32_t, slot_id_order);
#endif

struct reorder_collect {
    const struct core_plan_paint_reader *core;
    const struct reader_projection *reader;
    const struct node_numbers *numbers;
    struct sites_site_option (*site_of)(void *context, struct slot_id);
    void *site_of_context;
    void (*publish)(void *context, struct reorder_part, uint32_t);
    void *publish_context;
};

// Whether a flag property of the row is `Some(true)`.
static bool reorder_flag(const struct properties_properties *props, enum generated_prop_id prop) {
    struct bool_option flag = properties_properties_flag(props, prop);
    return flag.some && flag.value;
}

static void reorder_count_compared(void *context, struct table_counters *c) {
    c->entries_compared += *(uint64_t *)context;
}

static bool reorder_is_handle_of(const struct reorder *part, uint32_t list_node) {
    return part->role == 2 && part->parent_list == list_node;
}

static bool reorder_handle_locked(const struct reader_projection *reader, const struct node_numbers *numbers,
                                  const struct reorder *part) {
    struct slot_id_option id = node_numbers_id(numbers, part->node);
    if (!id.some)
        return false;
    struct text_node_option row = reader_projection_get(reader, id.value);
    return row.some && reorder_flag(&row.value.properties, GENERATED_PROP_ID_ACCESSIBILITY_DISABLED);
}

// Whether one list with reorder rows keeps its place: the list's length and first place, or in a
// grouped list whether the handles of the list are disabled as the list is.
static bool reorder_list_keeps(const struct core_plan_paint_reader *core, const struct node_numbers *numbers,
                               const struct u64_reorder_slice_pair_map *held, const struct reorder *list) {
    struct slot_id_option id = node_numbers_id(numbers, list->node);
    if (!id.some)
        return false;
    // Everything that a grid's records hold is a property or the order of its nodes.
    if (TILE_REORDER && (list->flags & 4) != 0)
        return true;
    if (!SECTION_REORDER || (list->flags & 1) == 0) {
        struct u32_f32_pair extent = reorder_extent(core, id.value);
        return list->index == extent.first && list->first_y == extent.second;
    }
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
    bool live = reorder_slot_live(&reader, id.value);
    // Each handle can be disabled by itself in a list that is not.
    bool any_open = false;
    EACH (entry, *held) {
        if (reorder_is_handle_of(&entry->value.first, list->node) && entry->value.first.flags == 0)
            any_open = true;
    }
    if (any_open == live)
        return true;
    if (!live)
        return false;
    EACH (entry, *held) {
        const struct reorder *part = &entry->value.first;
        if (reorder_is_handle_of(part, list->node) && !reorder_handle_locked(&reader, numbers, part))
            return false;
    }
    return true;
}

#if EXACT_NATIVE
// reorder.rs:429-465
bool publication_sites_keeps_lists(struct publication_sites *self, const struct core_plan_paint_reader *core,
                                   const struct node_numbers *numbers,
                                   const struct helpers_projection *last) {
    (void)self;
    const struct u64_reorder_slice_pair_map *held = &last->tables.sides.reorders;
    uint64_t compared = held->count;
    table_work_table_work_count(core_session_table_work(core_plan_paint_reader_deref(core)),
                                reorder_count_compared, &compared);
    EACH (entry, *held) {
        if (entry->value.first.role == 0 && !reorder_list_keeps(core, numbers, held, &entry->value.first))
            return false;
    }
    return true;
}
#endif

#if EXACT_NATIVE
// The site of a slot from the publication's lookup, with its scene kind left out.
struct reorder_site_source {
    struct scene_kind_sites_site_pair_option (*site_of)(void *context, struct slot_id);
    void *context;
};

static struct sites_site_option reorder_site_only(void *context, struct slot_id slot) {
    struct reorder_site_source *source = context;
    struct scene_kind_sites_site_pair_option found = source->site_of(source->context, slot);
    if (!found.some)
        return (struct sites_site_option){};
    return (struct sites_site_option){true, found.value.second};
}

static const struct side *reorder_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_REORDER)
            return side;
    }
    UNREACHABLE("scene table without a side");
}

// Stores one part as a `Reorder` row of the scene sides.
static void reorder_publish_part(void *context, struct reorder_part part, uint32_t flags) {
    struct scene_sides *sides = context;
    struct reorder record = {};
    struct slice text = {};
    switch (part.kind) {
    case REORDER_PART_LIST:
        record = reorder_new(part.list.node, 0, 0, 0, flags, part.list.count, part.list.id.length,
                             part.list.first_y);
        text = format("{}{}", part.list.id, part.list.group);
        break;
    case REORDER_PART_ROW:
        record = reorder_new(part.row.node, 1, part.row.list, part.row.node, flags, part.row.index, 0, 0);
        text = part.row.key;
        break;
    case REORDER_PART_HANDLE:
        record = reorder_new(part.handle.node, 2, part.handle.list, part.handle.row,
                             (uint32_t)part.handle.disabled, 0, 0, 0);
        text = part.handle.id;
        break;
    }
    publication_insert(reorder_side(), sides, &record, text);
}
#endif

#if EXACT_NATIVE
// reorder.rs:469-515
void reorder_publish_reorder(const struct core_plan_paint_reader *core,
                             const struct reader_projection *reader, const struct node_numbers *numbers,
                             struct scene_kind_sites_site_pair_option (*site_of)(void *context,
                                                                                 struct slot_id),
                             void *context, struct scene_sides *sides) {
    struct reorder_site_source source = {site_of, context};
    reorder_collect_reorder(core, reader, numbers, reorder_site_only, &source, reorder_publish_part, sides);
}
#endif

// The site of a slot when it is a list.
static struct sites_site_option reorder_list_site(const struct reorder_collect *c, struct slot_id slot) {
    struct sites_site_option site = c->site_of(c->site_of_context, slot);
    if (site.some && site.value.node_type == IDS_NODE_TYPE_LIST)
        return site;
    return (struct sites_site_option){};
}

static void reorder_emit(const struct reorder_collect *c, struct reorder_part part, uint32_t flags) {
    c->publish(c->publish_context, part, flags);
}

// The position of a row as `(position as i64).saturating_sub(1).max(0) as u32`.
static uint32_t reorder_logical_index(double position) {
    int64_t n;
    if (position != position)
        n = 0;
    else if (position >= 9223372036854775808.0)
        n = INT64_MAX;
    else if (position <= -9223372036854775808.0)
        n = INT64_MIN;
    else
        n = (int64_t)position;
    n = n == INT64_MIN ? INT64_MIN : n - 1;
    if (n < 0)
        n = 0;
    return (uint32_t)n;
}

// Hand each part to `publish` with its flags. Bit 0 says that the list is one grouped section.
// Bit 1 says that a list lifts its selected rows together, and that a row is one of them.
// Bit 2 says that the list is a grid of mounted tiles.
// reorder.rs:544-753
void reorder_collect_reorder(const struct core_plan_paint_reader *core,
                             const struct reader_projection *reader, const struct node_numbers *numbers,
                             struct sites_site_option (*site_of)(void *context, struct slot_id),
                             void *site_of_context,
                             void (*publish)(void *context, struct reorder_part, uint32_t),
                             void *publish_context) {
    struct reorder_collect c = {core, reader, numbers, site_of, site_of_context, publish, publish_context};
    struct collect_handle_rows handle_rows = {};
    struct collect_handled_lists handled = {};
    for (uint32_t i = 0; i < reader_projection_len(reader); i++) {
        struct text_node_option at = reader_projection_node_at(reader, i);
        if (!at.some)
            continue;
        const struct text_node *row = &at.value;
        struct slice_option target = carried_owned_text(&row->properties, GENERATED_PROP_ID_REORDER_FOR);
        if (!target.some || !target.value.length)
            continue;
        struct u32_option handle_node = node_numbers_held(numbers, row->id);
        if (!handle_node.some)
            continue;
        struct slot_id_option cur = {true, row->id};
        uint32_t row_node = 0;
        struct slot_id_option list_slot = {};
        bool disabled = false;
        struct slot_id child = row->id;
        while (cur.some) {
            struct text_node_option cur_at = reader_projection_get(reader, cur.value);
            if (!cur_at.some)
                break;
            const struct text_node *cur_row = &cur_at.value;
            struct slot_id slot = cur.value;
            if (reorder_flag(&cur_row->properties, GENERATED_PROP_ID_DISABLED)
                || reorder_flag(&cur_row->properties, GENERATED_PROP_ID_INERT))
                disabled = true;
            if (row_node == 0) {
                struct slice_option key =
                    carried_owned_text(&cur_row->properties, GENERATED_PROP_ID_LIST_ITEM_KEY);
                if (key.some && slice_starts(key.value, TEXT("s:"))) {
                    struct u32_option held = node_numbers_held(numbers, slot);
                    row_node = held.some ? held.value : 0;
                }
            }
            struct sites_site_option list = {};
            if ((slot.slot != row->id.slot || slot.generation != row->id.generation)
                && reorder_named(cur_row, target.value))
                list = reorder_list_site(&c, slot);
            if (list.some) {
                if (TILE_REORDER && core_plan_paint_reader_tile_reorder(core, list.value.declaration)) {
                    struct u32_option held = node_numbers_held(numbers, child);
                    row_node = held.some ? held.value : 0;
                    disabled |= reorder_flag(&row->properties, GENERATED_PROP_ID_ACCESSIBILITY_DISABLED);
                }
                list_slot = (struct slot_id_option){true, slot};
                break;
            }
            child = slot;
            cur = cur_row->layout.some ? cur_row->layout.value.parent : (struct slot_id_option){};
        }
        if (list_slot.some) {
            struct u32_option list_node = node_numbers_held(numbers, list_slot.value);
            if (list_node.some && row_node != 0) {
                collect_handled_lists_add(&handled, list_slot.value);
                struct reorder_handle_row handle = {handle_node.value, list_node.value, row_node, disabled,
                                                    target.value};
                PUSH(&handle_rows, handle);
            }
        }
    }

    struct collect_active_lists active = {};
    for (uint32_t i = 0; i < reader_projection_len(reader); i++) {
        struct text_node_option at = reader_projection_node_at(reader, i);
        if (!at.some)
            continue;
        const struct text_node *row = &at.value;
        struct sites_site_option site = reorder_list_site(&c, row->id);
        if (!site.some)
            continue;
        struct slice_option id = {};
        struct core_fault fault = {};
        if (!properties_properties_owned(&row->properties, STRING_PROPERTY_ID, &id, &fault) || !id.some)
            continue;
        if (!id.value.length)
            continue;
        struct u32_option list_node = node_numbers_held(numbers, row->id);
        if (!list_node.some)
            continue;
        if (TILE_REORDER && core_plan_paint_reader_tile_reorder(core, site.value.declaration)) {
            bool grips = collect_handled_lists_has(handled, row->id);
            struct slot_id_slice_pair_list_option tiles = {};
            if (grips)
                tiles = reorder_tiles(core, reader, row->id);
            if (!tiles.some) {
                RETAIN(h, &handle_rows, h->list != list_node.value);
                continue;
            }
            struct reorder_part list = {.kind = REORDER_PART_LIST,
                                        .list = {list_node.value, tiles.value.count, 0, id.value, {}}};
            reorder_emit(&c, list, 4);
            for (uint32_t t = 0; t < tiles.value.count; t++) {
                struct slot_id_slice_pair *tile = &tiles.value.at[t];
                struct u32_option node = node_numbers_held(numbers, tile->first);
                if (!node.some)
                    continue;
                struct reorder_part part = {.kind = REORDER_PART_ROW,
                                            .row = {node.value, list_node.value, t, tile->second}};
                reorder_emit(&c, part, 0);
            }
            continue;
        }
        if (SECTION_REORDER && core_plan_paint_reader_section_reorder(core, site.value.declaration)) {
            struct section_row_list_option members = reorder_section_rows(core, reader, row->id, id.value);
            if (!members.some)
                continue;
            struct reorder_part list = {.kind = REORDER_PART_LIST,
                                        .list = {list_node.value, members.value.count, 0, id.value, {}}};
            reorder_emit(&c, list, 1);
            for (uint32_t m = 0; m < members.value.count; m++) {
                struct section_row *member = &members.value.at[m];
                struct u32_option node = node_numbers_held(numbers, member->row);
                struct u32_option grip = node_numbers_held(numbers, member->grip);
                if (!node.some || !grip.some)
                    continue;
                struct reorder_part item = {.kind = REORDER_PART_ROW,
                                            .row = {node.value, list_node.value, m, member->key}};
                reorder_emit(&c, item, 1);
                struct reorder_part handle = {
                    .kind = REORDER_PART_HANDLE,
                    .handle = {grip.value, list_node.value, node.value, member->disabled, id.value}};
                reorder_emit(&c, handle, 1);
            }
            continue;
        }
        struct slice_option group_text =
            carried_owned_text(&row->properties, GENERATED_PROP_ID_REORDER_GROUP);
        struct slice group = group_text.some ? group_text.value : (struct slice){};
        if (!group.length && !collect_handled_lists_has(handled, row->id))
            continue;
#if EXACT_LIST_SELECTION
        // lists.rs: a list lifts its selection when it drops several and its selection selects no one.
        struct nodes_row declared = plan_node(core->plan, site.value.declaration);
        bool several = lists_drops_several(core->plan, &declared);
        struct u32_option bind = lists_selection(core->plan, &declared);
        bool lifts = several && bind.some && !lists_selects_one(core->plan, bind.value);
#endif
        struct u32_f32_pair extent = reorder_extent(core, row->id);
        struct reorder_part list = {.kind = REORDER_PART_LIST,
                                    .list = {list_node.value, extent.first, extent.second, id.value, group}};
#if EXACT_LIST_SELECTION
        reorder_emit(&c, list, (uint32_t)several << 1);
        collect_active_lists_put(&active, row->id, (struct u32_bool_pair){list_node.value, lifts});
#else
        // No list selection: the flag that a list of several drops sets is never set.
        reorder_emit(&c, list, 0);
        collect_active_lists_put(&active, row->id, list_node.value);
#endif
    }

    for (uint32_t i = 0; i < reader_projection_len(reader); i++) {
        struct text_node_option at = reader_projection_node_at(reader, i);
        if (!at.some)
            continue;
        const struct text_node *row = &at.value;
        struct slice_option list_key = carried_owned_text(&row->properties, GENERATED_PROP_ID_LIST_ITEM_KEY);
        if (!list_key.some || !slice_starts(list_key.value, TEXT("s:")))
            continue;
        struct slice raw_key = slice_from(list_key.value, 2);
        if (!row->layout.some || !row->layout.value.parent.some)
            continue;
#if EXACT_LIST_SELECTION
        const struct u32_bool_pair *active_list =
            collect_active_lists_get(active, row->layout.value.parent.value);
        if (!active_list)
            continue;
#else
        const uint32_t *list_node = collect_active_lists_get(active, row->layout.value.parent.value);
        if (!list_node)
            continue;
#endif
        struct u32_option row_node = node_numbers_held(numbers, row->id);
        if (!row_node.some)
            continue;
        struct f64_option position =
            reorder_carried_num(&row->properties, GENERATED_PROP_ID_ACCESSIBILITY_POS_IN_SET);
        uint32_t index = position.some ? reorder_logical_index(position.value) : 0;
#if EXACT_LIST_SELECTION
        bool selected = false;
        if (active_list->second) {
            struct slot_id_list kids = reorder_children(reader, row->id);
            if (kids.count) {
                struct text_node_option root = reader_projection_get(reader, kids.at[0]);
                selected = root.some
                           && reorder_flag(&root.value.properties, GENERATED_PROP_ID_ACCESSIBILITY_SELECTED);
            }
        }
        struct reorder_part item = {.kind = REORDER_PART_ROW,
                                    .row = {row_node.value, active_list->first, index, raw_key}};
        reorder_emit(&c, item, (uint32_t)selected << 1);
#else
        // No row lifts its selection (list selection is off), so the flags carry no bit 1.
        struct reorder_part item = {.kind = REORDER_PART_ROW,
                                    .row = {row_node.value, *list_node, index, raw_key}};
        reorder_emit(&c, item, 0);
#endif
    }

    for (uint32_t h = 0; h < handle_rows.count; h++) {
        struct reorder_handle_row *handle = &handle_rows.at[h];
        struct reorder_part part = {
            .kind = REORDER_PART_HANDLE,
            .handle = {handle->node, handle->list, handle->row, handle->disabled, handle->id}};
        reorder_emit(&c, part, 0);
    }
}
