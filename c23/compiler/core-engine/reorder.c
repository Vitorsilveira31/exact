// engine/core-engine/src/reorder.rs
#include "core-engine.h"

static struct slot_id_option core_engine_core_engine_find_unique_group_list(
    struct core_engine_core_engine *self, struct state_session *session,
    const struct reader_projection *reader, struct slice group, struct slice list_id);
bool core_engine_core_engine_is_list(struct core_engine_core_engine *self,
                                            struct state_session *session, struct slot_id slot);
static bool reorder_has_handle(const struct reader_projection *reader, struct slot_id row, struct slice id);

#if EXACT_NATIVE
// reorder.rs:13-32
enum verdict core_engine_core_engine_dispatch_native_reorder_drop(struct core_engine_core_engine *self,
                                                                  struct scene_target target,
                                                                  struct slice value,
                                                                  struct api_write_list *writes) {
    struct reorder_drop_payload_option parsed = reorder_payload_parse_reorder_drop_payload(value);
    if (!parsed.some)
        return VERDICT_APP_REFUSED;
    if (!core_engine_core_engine_navigable(self, target, NATIVE_EVENT_REORDER_DROP).some)
        return VERDICT_DROPPED;
    struct slot_id_plan_value_x3_pair_option drop =
        core_engine_core_engine_prepare_drop(self, target.node, target.generation, parsed.value);
    if (!drop.some)
        return VERDICT_DROPPED;
    struct plan_value_x3 args = drop.value.second;
    return core_engine_core_engine_deliver_action_args(
        self, drop.value.first, EVENT_KIND_REORDERDROP,
        LIST_OF(struct plan_value_list, args.at[0], args.at[1], args.at[2]), writes);
}
#endif

// The index of the first tile whose key is `key`.
static bool reorder_tile_position(struct slot_id_slice_pair_list tiles, struct slice key, uint32_t *at) {
    for (uint32_t i = 0; i < tiles.count; i++) {
        if (slice_equal(tiles.at[i].second, key)) {
            *at = i;
            return true;
        }
    }
    return false;
}

// reorder.rs:34-118
struct slot_id_plan_value_x3_pair_option core_engine_core_engine_prepare_drop(
    struct core_engine_core_engine *self, uint32_t node, uint32_t generation, struct reorder_drop_payload p) {
    if (!self->session.some)
        return (struct slot_id_plan_value_x3_pair_option){};
    struct state_session *session = &self->session.value;
    struct slot_id_option shown = state_session_shown_target(session, &self->view.numbers, node, generation);
    if (!shown.some)
        return (struct slot_id_plan_value_x3_pair_option){};
    struct slot_id target_id = shown.value;
    if (!state_session_handler(session, target_id, EVENT_KIND_REORDERDROP).some)
        return (struct slot_id_plan_value_x3_pair_option){};
    struct reader_projection reader = state_session_reader(session);
    if (!reorder_slot_live(&reader, target_id))
        return (struct slot_id_plan_value_x3_pair_option){};
    struct text_node_option target_row = reader_projection_get(&reader, target_id);
    if (!target_row.some)
        return (struct slot_id_plan_value_x3_pair_option){};
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), target_id);
    if (!site.some)
        return (struct slot_id_plan_value_x3_pair_option){};
    if (site.value.second.node_type != GENERATED_NODE_TYPE_LIST
        || !reorder_named(&target_row.value, p.to_list_id))
        return (struct slot_id_plan_value_x3_pair_option){};
    struct slice_option target_group =
        carried_owned_text(&target_row.value.properties, GENERATED_PROP_ID_REORDER_GROUP);
    struct slot_id source_id = target_id;
    if (!slice_equal(p.from_list_id, p.to_list_id)) {
        if (!target_group.some || !target_group.value.length)
            return (struct slot_id_plan_value_x3_pair_option){};
        struct slot_id_option source = core_engine_core_engine_find_unique_group_list(
            self, session, &reader, target_group.value, p.from_list_id);
        if (!source.some)
            return (struct slot_id_plan_value_x3_pair_option){};
        source_id = source.value;
    }

    bool several = state_session_drops_several(session, target_id);
    struct slice_list moved = {};
    struct slice_option next = p.before_key;
    struct core_plan_paint_reader core = state_session_style_reader(session);
    if (TILE_REORDER && core_plan_paint_reader_tile_reorder(&core, site.value.second.declaration)) {
        if (!slot_id_equal(source_id, target_id) || target_group.some)
            return (struct slot_id_plan_value_x3_pair_option){};
        struct slot_id_slice_pair_list_option tiles = reorder_tiles(&core, &reader, target_id);
        if (!tiles.some)
            return (struct slot_id_plan_value_x3_pair_option){};
        uint32_t at = 0;
        if (!reorder_tile_position(tiles.value, p.item_key, &at))
            return (struct slot_id_plan_value_x3_pair_option){};
        uint32_t to = tiles.value.count;
        if (p.before_key.some && !reorder_tile_position(tiles.value, p.before_key.value, &to))
            return (struct slot_id_plan_value_x3_pair_option){};
        if (to == at || to == at + 1 || !reorder_has_handle(&reader, tiles.value.at[at].first, p.to_list_id))
            return (struct slot_id_plan_value_x3_pair_option){};
        PUSH(&moved, p.item_key);
    } else if (SECTION_REORDER
               && core_plan_paint_reader_section_reorder(&core, site.value.second.declaration)) {
        if (!slot_id_equal(source_id, target_id) || target_group.some)
            return (struct slot_id_plan_value_x3_pair_option){};
        struct section_row_list_option rows = reorder_section_rows(&core, &reader, target_id, p.to_list_id);
        if (!rows.some)
            return (struct slot_id_plan_value_x3_pair_option){};
        uint32_t at = 0;
        bool found = false;
        for (uint32_t i = 0; i < rows.value.count && !found; i++) {
            if (slice_equal(rows.value.at[i].key, p.item_key) && !rows.value.at[i].disabled) {
                at = i;
                found = true;
            }
        }
        if (!found)
            return (struct slot_id_plan_value_x3_pair_option){};
        struct slice_option after = {};
        if (at + 1 < rows.value.count)
            after = (struct slice_option){true, rows.value.at[at + 1].key};
        if (slice_option_equal(p.before_key, after))
            return (struct slot_id_plan_value_x3_pair_option){};
        if (p.before_key.some) {
            bool known = false;
            for (uint32_t i = 0; i < rows.value.count && !known; i++)
                known = slice_equal(rows.value.at[i].key, p.before_key.value);
            if (!known)
                return (struct slot_id_plan_value_x3_pair_option){};
        }
        PUSH(&moved, p.item_key);
    } else {
        struct slice item = format("s:{}", p.item_key);
        struct slice_option before = {};
        if (next.some)
            before = (struct slice_option){true, format("s:{}", next.value)};
        struct slice_list_slice_option_pair_option dropped =
            state_session_reorder_drop(session, source_id, target_id, item, before, several);
        if (!dropped.some)
            return (struct slot_id_plan_value_x3_pair_option){};
        struct slice_list idents = dropped.value.first;
        struct slice_option new_before = dropped.value.second;
        EACH (ident, idents) {
            struct slice key = {};
            if (!slice_strip_prefix(*ident, TEXT("s:"), &key))
                return (struct slot_id_plan_value_x3_pair_option){};
            PUSH(&moved, key);
        }
        next = (struct slice_option){};
        struct slice new_key = {};
        if (new_before.some && slice_strip_prefix(new_before.value, TEXT("s:"), &new_key))
            next = (struct slice_option){true, new_key};

        // Record PendingDrop anchor exclusion before running the action.
        struct slice_set rows = {};
        EACH (ident, idents)
            slice_set_add(&rows, *ident);
        if (!slot_id_equal(source_id, target_id))
            state_session_list_remember_reorder_drop(session, source_id, slice_set_clone(rows));
        state_session_list_remember_reorder_drop(session, target_id, rows);
    }

    struct plan_value keys = {};
    if (several) {
        struct plan_value_list items = {};
        EACH (key, moved)
            PUSH(&items, plan_value_str(*key));
        keys = plan_value_list(items);
    } else {
        if (!moved.count)
            return (struct slot_id_plan_value_x3_pair_option){};
        keys = plan_value_str(moved.at[0]);
    }
    struct plan_value next_value = next.some ? plan_value_some(plan_value_str(next.value)) : PLAN_VALUE_NONE;
    struct plan_value event = plan_value_record(
        LIST_OF(struct plan_value_list, plan_value_str(p.from_list_id), plan_value_str(p.to_list_id)));
    return (struct slot_id_plan_value_x3_pair_option){true, {target_id, {.at = {keys, next_value, event}}}};
}

// reorder.rs:120-137
static struct slot_id_option core_engine_core_engine_find_unique_group_list(
    struct core_engine_core_engine *self, struct state_session *session,
    const struct reader_projection *reader, struct slice group, struct slice list_id) {
    struct slot_id_option found = {};
    for (uint32_t i = 0; i < reader_projection_len(reader); i++) {
        struct text_node_option row = reader_projection_node_at(reader, i);
        if (!row.some || !core_engine_core_engine_is_list(self, session, row.value.id)
            || !reorder_named(&row.value, list_id))
            continue;
        struct slice_option row_group =
            carried_owned_text(&row.value.properties, GENERATED_PROP_ID_REORDER_GROUP);
        if (!row_group.some || !slice_equal(row_group.value, group)
            || !reorder_slot_live(reader, row.value.id))
            continue;
        if (found.some)
            return (struct slot_id_option){};
        found = (struct slot_id_option){true, row.value.id};
    }
    return found;
}

// reorder.rs:139-144
bool core_engine_core_engine_is_list(struct core_engine_core_engine *self,
                                            struct state_session *session, struct slot_id slot) {
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), slot);
    return site.some && site.value.second.node_type == GENERATED_NODE_TYPE_LIST;
}

// reorder.rs:255-259
bool reorder_named(const struct text_node *row, struct slice id) {
    return properties_properties_string_eq(&row->properties, STRING_PROPERTY_ID, id);
}

// Whether a flag of the properties is set.
static bool reorder_flag_on(const struct properties_properties *props, enum generated_prop_id prop) {
    struct bool_option flag = properties_properties_flag(props, prop);
    return flag.some && flag.value;
}

// Whether the element or one of its ancestors is hidden, disabled or inert: `context` is the reader.
static bool reorder_slot_dead(void *context, struct slot_id slot) {
    const struct reader_projection *reader = context;
    struct text_node_option row = reader_projection_get(reader, slot);
    if (!row.some)
        return true;
    return (row.value.layout.some && row.value.layout.value.display == VALUE_DISPLAY_NONE)
           || reorder_flag_on(&row.value.properties, GENERATED_PROP_ID_DISABLED)
           || reorder_flag_on(&row.value.properties, GENERATED_PROP_ID_INERT);
}

// reorder.rs:261-274
bool reorder_slot_live(const struct reader_projection *reader, struct slot_id id) {
    return !reader_projection_ancestor(reader, id, reorder_slot_dead, (void *)reader).some;
}

// reorder.rs:276-282
struct f64_option reorder_carried_num(const struct properties_properties *props,
                                      enum generated_prop_id prop) {
    struct set *columns = properties_properties_carried(props);
    if (!columns)
        return (struct f64_option){};
    const struct columns_value *value = columns->get(columns->self, prop);
    if (!value)
        return (struct f64_option){};
    switch (value->kind) {
    case COLUMNS_VALUE_INT:
        return (struct f64_option){true, (double)value->int_};
    case COLUMNS_VALUE_FLOAT:
        return (struct f64_option){true, bits_double(value->float_)};
    default:
        return (struct f64_option){};
    }
}

// reorder.rs:291-294
struct slot_id_list reorder_children(const struct reader_projection *reader, struct slot_id parent) {
    struct child_order order = reader_projection_child_order(reader, parent);
    struct slot_id_list children = {};
    for (uint32_t i = 0; i < child_order_len(&order); i++) {
        struct slot_id_option child = child_order_get(&order, i);
        if (child.some)
            PUSH(&children, child.value);
    }
    return children;
}

// The first child of `row`, when that child is a handle of the list `id`.
static struct slot_id_option reorder_grip(const struct reader_projection *reader, struct slot_id row,
                                          struct slice id) {
    struct slot_id_list children = reorder_children(reader, row);
    if (!children.count)
        return (struct slot_id_option){};
    struct slot_id child = children.at[0];
    struct text_node_option props = reader_projection_get(reader, child);
    if (!props.some)
        return (struct slot_id_option){};
    struct slice_option target = carried_owned_text(&props.value.properties, GENERATED_PROP_ID_REORDER_FOR);
    if (!target.some || !slice_equal(target.value, id))
        return (struct slot_id_option){};
    return (struct slot_id_option){true, child};
}

// Whether some row of the card has a grip for the list `id`.
static bool reorder_card_has_grip(const struct reader_projection *reader, struct slot_id card,
                                  struct slice id) {
    struct slot_id_list rows = reorder_children(reader, card);
    EACH (row, rows) {
        if (reorder_grip(reader, *row, id).some)
            return true;
    }
    return false;
}

// reorder.rs:296-332
// The grouped sheet puts a section's rows in one card. Resolve the card once,
// then read its direct children that have a grip in current scene order.
struct section_row_list_option reorder_section_rows(const struct core_plan_paint_reader *core,
                                                    const struct reader_projection *reader,
                                                    struct slot_id list, struct slice id) {
    struct slot_id_list cards = {};
    struct slot_id_list sections = reorder_children(reader, list);
    EACH (section, sections) {
        struct slot_id_list section_cards = reorder_children(reader, *section);
        EACH (card, section_cards) {
            if (reorder_card_has_grip(reader, *card, id))
                PUSH(&cards, *card);
        }
    }
    if (cards.count != 1)
        return (struct section_row_list_option){};
    struct section_row_list rows = {};
    struct slot_id_list card_rows = reorder_children(reader, cards.at[0]);
    EACH (row, card_rows) {
        struct slot_id_option grip = reorder_grip(reader, *row, id);
        if (!grip.some)
            continue;
        struct slice_option key = core_plan_paint_reader_row_string_key(core, *row);
        if (!key.some)
            return (struct section_row_list_option){};
        bool disabled = !reorder_slot_live(reader, grip.value);
        if (!disabled) {
            struct text_node_option grip_row = reader_projection_get(reader, grip.value);
            if (!grip_row.some)
                return (struct section_row_list_option){};
            disabled = reorder_flag_on(&grip_row.value.properties, GENERATED_PROP_ID_ACCESSIBILITY_DISABLED);
        }
        PUSH(&rows, ((struct section_row){*row, grip.value, key.value, disabled}));
    }
    return (struct section_row_list_option){true, rows};
}

// reorder.rs:335-343
struct slot_id_slice_pair_list_option reorder_tiles(const struct core_plan_paint_reader *core,
                                                    const struct reader_projection *reader,
                                                    struct slot_id list) {
    struct slot_id_slice_pair_list tiles = {};
    struct slot_id_list children = reorder_children(reader, list);
    EACH (tile, children) {
        struct slice_option key = core_plan_paint_reader_row_string_key(core, *tile);
        if (!key.some)
            return (struct slot_id_slice_pair_list_option){};
        PUSH(&tiles, ((struct slot_id_slice_pair){*tile, key.value}));
    }
    return (struct slot_id_slice_pair_list_option){true, tiles};
}

// reorder.rs:346-353
// Whether an enabled handle of the list `id` is at `row` or inside it.
static bool reorder_has_handle(const struct reader_projection *reader, struct slot_id row, struct slice id) {
    struct text_node_option node = reader_projection_get(reader, row);
    bool handle = false;
    if (node.some) {
        struct slice_option target =
            carried_owned_text(&node.value.properties, GENERATED_PROP_ID_REORDER_FOR);
        handle = target.some && slice_equal(target.value, id)
                 && !reorder_flag_on(&node.value.properties, GENERATED_PROP_ID_ACCESSIBILITY_DISABLED);
    }
    if (handle && reorder_slot_live(reader, row))
        return true;
    struct slot_id_list children = reorder_children(reader, row);
    EACH (child, children) {
        if (reorder_has_handle(reader, *child, id))
            return true;
    }
    return false;
}

// reorder.rs:357-365
// A list's length, and where a first item goes while it is empty. An empty
// destination has no mounted wrapper to supply the release target.
struct u32_f32_pair reorder_extent(const struct core_plan_paint_reader *core, struct slot_id list) {
    struct u32_option total = core_plan_paint_reader_list_total_count(core, list);
    uint32_t count = total.some ? total.value : 0;
    if (count)
        return (struct u32_f32_pair){count, 0.f};
    struct scroll_port_option port = core_session_scroll_port(core_plan_paint_reader_deref(core), list);
    float release = port.some ? port.value.top + port.value.padding.at[0] : 0.f;
    return (struct u32_f32_pair){0, release};
}

// The site of the node `id` when it is a list.
static struct sites_site_option reorder_list_site(struct publication_sites *self,
                                                  const struct core_plan_paint_reader *core,
                                                  struct slot_id id) {
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(self, core_plan_paint_reader_deref(core), id);
    if (!site.some || site.value.second.node_type != GENERATED_NODE_TYPE_LIST)
        return (struct sites_site_option){};
    return (struct sites_site_option){true, site.value.second};
}

#if EXACT_NATIVE
// reorder.rs:371-378
// Whether `row` alone can give a list its first reorder rows: a handle, or a list that
// shares its items with others.
bool publication_sites_starts_reorder(struct publication_sites *self, const struct text_node *row) {
    (void)self;
    struct set *set = properties_properties_carried(&row->properties);
    return set
           && (carried_column_text(set, GENERATED_PROP_ID_REORDER_FOR)
               || carried_column_text(set, GENERATED_PROP_ID_REORDER_GROUP));
}
#endif

// The scope of `reorder_reads_part`: what a list reads of the held rows.
struct reorder_reads_scope {
    struct publication_sites *self;
    const struct core_plan_paint_reader *core;
    const struct node_numbers *numbers;
    struct u64_reorder_slice_pair_map held;
};

// Whether the node `id` is held with a reorder row, or is a list that can be reordered.
static bool reorder_reads_part(void *context, struct slot_id id) {
    const struct reorder_reads_scope *scope = context;
    struct u32_option node = node_numbers_held(scope->numbers, id);
    if (node.some && u64_reorder_slice_pair_map_has(scope->held, (uint64_t)node.value))
        return true;
    struct sites_site_option site = reorder_list_site(scope->self, scope->core, id);
    return (SECTION_REORDER || TILE_REORDER) && site.some
           && core_plan_paint_reader_section_reorder(scope->core, site.value.declaration);
}

// A handle can already name the list by its new name.
static bool reorder_reads_names_list(struct publication_sites *self,
                                     const struct core_plan_paint_reader *core, const struct text_node *row) {
    return properties_properties_string(&row->properties, STRING_PROPERTY_ID).some
           && reorder_list_site(self, core, row->id).some;
}

#if EXACT_NATIVE
// reorder.rs:384-412
// Whether a list reads the change of the held `row`. A list with reorder rows reads the
// properties and the child order of itself and of every node inside it, but no place,
// size or text. A grouped list without such rows can gain them from the same changes.
// It also reads `display`, which the compiler takes above the list but not inside it.
bool publication_sites_reads_reorder(struct publication_sites *self,
                                     const struct core_plan_paint_reader *core,
                                     const struct node_numbers *numbers,
                                     const struct helpers_projection *last, const struct text_node *row,
                                     bool reordered) {
    const struct core_session *session = core_plan_paint_reader_deref(core);
    bool written = core_session_pending_property_change(session, row->id);
    if (!written && !reordered)
        return false;
    // A list that keeps its rows mounted can lose its records and need them again.
    const bool eager = SECTION_REORDER || TILE_REORDER;
    struct u64_reorder_slice_pair_map held = last->tables.sides.reorders;
    if (written && (publication_sites_starts_reorder(self, row) || reorder_reads_names_list(self, core, row)))
        return true;
    if (!eager && !held.count)
        return false;
    struct reader_projection reader = core_session_reader(session);
    struct reorder_reads_scope scope = {self, core, numbers, held};
    return reader_projection_ancestor(&reader, row->id, reorder_reads_part, &scope).some;
}

// reorder.rs:415-425
// A rebuilt node keeps the reorder row that a list gave it.
void publication_sites_keep_reorder(struct publication_sites *self, uint32_t node,
                                    const struct scene_sides *held, struct scene_sides *fresh) {
    uint64_t key = node;
    struct reorder_slice_pair *row = u64_reorder_slice_pair_map_get(held->reorders, key);
    if (row && self->reorder)
        u64_reorder_slice_pair_map_put(&fresh->reorders, key, reorder_slice_pair_clone(row));
}
#endif
