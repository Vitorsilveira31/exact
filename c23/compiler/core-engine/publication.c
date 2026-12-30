// engine/core-engine/src/publication.rs
#include "core-engine.h"

const enum control_kind UNNAMED_CONTROL = CONTROL_KIND_CHECKBOX;

static struct u64_option publication_parse_key(void *context, struct slice text) {
    (void)context;
    uint64_t id;
    return slice_u64(text, &id) ? (struct u64_option){true, id} : (struct u64_option){};
}

static struct slot_id_option publication_number_slot(void *context, uint32_t number) {
    return node_numbers_id(context, number);
}

static void publication_count_projected(void *context, struct table_counters *c) {
    (void)context;
    c->sites_projected += 1;
}

static void publication_count_compared(void *context, struct table_counters *c) {
    c->entries_compared += *(uint64_t *)context;
}

// publication.rs:15-37
bool publication_pane_matches(const struct reader_projection *reader, struct slot_id slot,
                              const struct scene_entry *pane, struct u64_scene_entry_slice_pair_map entries) {
    struct slot_id_option parent = {};
    struct text_node_option row = reader_projection_get(reader, slot);
    if (row.some && row.value.layout.some)
        parent = row.value.layout.value.parent;
    while (parent.some) {
        struct text_node_option found = reader_projection_get(reader, parent.value);
        if (!found.some)
            break;
        if (helpers_has_back_action(&found.value))
            break;
        struct scene_delta_text_option key =
            properties_properties_string(&found.value.properties, STRING_PROPERTY_NAVIGATION_KEY);
        if (key.some) {
            struct u64_option id =
                scene_delta_text_with_str_u64_option(&key.value, publication_parse_key, nullptr);
            struct scene_entry_slice_pair *owner =
                id.some ? u64_scene_entry_slice_pair_map_get(entries, id.value) : nullptr;
            return owner && owner->first.route == pane->route
                   && u32_option_equal(scene_entry_stack(&owner->first), scene_entry_stack(pane));
        }
        parent = found.value.layout.some ? found.value.layout.value.parent : (struct slot_id_option){};
    }
    return true;
}

// publication.rs:165-167
void publication_side(const struct side *side, struct scene_sides *sides, const void *row) {
    publication_insert(side, sides, row, (struct slice){});
}

// publication.rs:168-170
void publication_insert(const struct side *side, struct scene_sides *sides, const void *row,
                        struct slice text) {
    side_insert(side, side_of_mut(side, sides), side_key(side, row), row, text);
}

// publication.rs:178-303
bool publication_sites_project(struct publication_sites *self, const struct core_plan_paint_reader *core,
                               const struct routing_entries *entries, struct node_numbers *numbers,
                               struct helpers_projection *out, struct slice *error) {
    const struct core_session *session = core_plan_paint_reader_deref(core);
    struct reader_projection reader = core_session_reader(session);
    struct scene_tables tables = {};
    struct core_fault fault_error = {};
    if (!node_numbers_numbers(numbers, &reader, self->roots, &tables.roots, &fault_error)) {
        *error = helpers_fault(fault_error);
        return false;
    }
    struct published_rows rows = published_rows_default();
    struct helpers_keyed keyed = {};
    bool has_stacking = self->stacking;
    struct stacking stacking =
        has_stacking ? stacking_with_capacity(reader_projection_len(&reader)) : (struct stacking){};
    struct scene_stacking_retained_slot_id stacking_inputs =
        scene_stacking_retained_slot_id_new(self->stacking_written);
    tables.sides.entries = u64_scene_entry_slice_pair_map_clone(entries->rows);
#if EXACT_NATIVE
    struct core_engine_navigation_navigation_option navigation = {};
    if (self->navigation)
        navigation = (struct core_engine_navigation_navigation_option){
            true, core_engine_navigation_navigation_new(self->plan, self->drawn_bars, self->modal_back)};
    navigation = navigation_with_bar_4294967295_core_engine_navigation_navigation(navigation);
    struct dialogs dialogs = {};
#endif
    struct host_row_core_fault_result_list records =
        node_numbers_walk(numbers, &reader, self->roots, entries->rows.count != 0);
    EACH (record, records) {
        if (!record->ok) {
            *error = helpers_fault(record->error);
            return false;
        }
        struct host_row host = record->value;
        struct u64_option row_key = host.key;
        if (!row_key.some && helpers_is_split_placeholder(&host.row))
            row_key = (struct u64_option){true, PLACEHOLDER_VISIT_BIT};
        helpers_keyed_walked_with_key(&keyed, &host, row_key);
        published_rows_insert(&rows, host.row.id, tables.items.count);
        if (host.outlet.some && row_key.some) {
            uint32_t outlet = host.outlet.value;
            uint64_t key = row_key.value;
            if (key == PLACEHOLDER_VISIT_BIT) {
                EACH (e, tables.sides.entries) {
                    if ((e->key & PLACEHOLDER_VISIT_BIT) != 0 && e->value.first.node == 0
                        && publication_pane_matches(&reader, host.row.id, &e->value.first, entries->rows)) {
                        e->value.first.node = host.node;
                        e->value.first.outlet = outlet;
                    }
                }
            } else {
                struct scene_entry_slice_pair *entry =
                    u64_scene_entry_slice_pair_map_get(tables.sides.entries, key);
                if (entry && entry->first.node == 0) {
                    entry->first.node = host.node;
                    entry->first.outlet = outlet;
                }
            }
        }
        struct scene_kind_sites_site_pair_option site_pair =
            publication_sites_site(self, session, host.row.id);
        if (!site_pair.some) {
            *error = TEXT("missing mounted site");
            return false;
        }
#if EXACT_NATIVE
        struct core_engine_navigation_navigation *tree =
            navigation_with_bar_4294967295_core_engine_navigation_navigation_mut(
                navigation.some ? &navigation.value : nullptr);
        if (tree && !core_engine_navigation_navigation_node(tree, &host, site_pair.value, self->plan, error))
            return false;
        if (self->dialogs) {
            struct dialog_entry entry = {};
            if (!publication_sites_dialog_entry(self, core, &host, &entry, error))
                return false;
            dialogs_apply(&dialogs, host.node, entry);
        }
#endif
        if (has_stacking) {
            enum scene_kind kind = site_pair.value.first;
            struct sites_site site = site_pair.value.second;
            struct stacking_inputs inputs = publication_sites_stacking_inputs(core, &host.row, kind, site);
            if (stacking_can_change(self->plan, site))
                scene_stacking_retained_slot_id_insert(&stacking_inputs, host.row.id, inputs);
            stacking_visit(&stacking, inputs);
        }
#if EXACT_NATIVE
        if (self->snap)
            publication_sites_snap_row(self, core, &reader, &host.row, &tables.sides);
#endif
        struct scene_item item = {};
        if (!publication_sites_row_with_site(self, core, host, site_pair.value, &tables.sides, &item, error))
            return false;
        PUSH(&tables.items, item);
        table_work_table_work_count(core_session_table_work(session), publication_count_projected, nullptr);
    }
    if (self->plan->route_splits.count && tables.sides.entries.count) {
        // At most one entry is a pane, and its visit bit sorts it last.
        struct u64_scene_entry_slice_pair_map_entry *last =
            &tables.sides.entries.at[tables.sides.entries.count - 1];
        uint64_t visit = last->key;
        struct scene_entry entry = last->value.first;
        struct slice url = last->value.second;
        if (visit & PLACEHOLDER_VISIT_BIT)
            structure_unstack_if_absent(&entry);
        u64_scene_entry_slice_pair_map_put(&tables.sides.entries, visit,
                                           (struct scene_entry_slice_pair){entry, url});
    }
    struct helpers_projection projection = {
        .rows = rows,
        .tables = tables,
        .keyed = keyed,
        .stacking_inputs =
            scene_stacking_retained_slot_id_is_empty(&stacking_inputs) ? nullptr : BOX(stacking_inputs),
#if EXACT_NATIVE
        .nav = navigation,
        .dialogs = dialogs,
#endif
    };
#if EXACT_NATIVE
    if (!publication_sites_publish_controls(self, &projection, session, numbers, entries, error))
        return false;
#endif
    publication_sites_apply_back_guards(self, session, publication_number_slot, numbers,
#if EXACT_NATIVE
                                        projection.tables.sides.invocations,
#endif
                                        &projection.tables.sides.entries);
#if EXACT_NATIVE
    if (self->reorder)
        publication_sites_publish_scene_wide(self, core, numbers, (struct scene_item_list_option){},
                                             &projection.tables.sides);
#endif
    if (has_stacking) {
        uint64_t compared = stacking_publish(stacking, &projection.tables);
        table_work_table_work_count(core_session_table_work(session), publication_count_compared, &compared);
    }
    if (projection.tables.items.count != reader_projection_len(&reader)) {
        *error = TEXT("publish every core node in a rooted scene tree");
        return false;
    }
    *out = projection;
    return true;
}

// publication.rs:305-316
struct stacking_inputs publication_sites_stacking_inputs(const struct core_plan_paint_reader *core,
                                                         const struct text_node *row, enum scene_kind kind,
                                                         struct sites_site site) {
    bool button = kind == SCENE_KIND_BUTTON && site.node_type == GENERATED_NODE_TYPE_CONTROL
                  && carried_button_policy(&row->properties);
    return stacking_read(core, row, site, button);
}

// publication.rs:318-325
void publication_sites_keep_paint_order(struct publication_sites *self, uint32_t node,
                                        const struct scene_sides *held, struct scene_sides *new) {
    if (self->stacking) {
        uint64_t key = node;
        const struct scene_paint_order_slice_pair *row =
            u64_scene_paint_order_slice_pair_map_get(held->stacking, key);
        if (row)
            u64_scene_paint_order_slice_pair_map_put(&new->stacking, key,
                                                     scene_paint_order_slice_pair_clone(row));
    }
}

// publication.rs:328-336
bool publication_sites_row(struct publication_sites *self, const struct core_plan_paint_reader *core,
                           struct host_row host, struct scene_sides *sides, struct scene_item *out,
                           struct slice *error) {
    struct scene_kind_sites_site_pair_option site_pair =
        publication_sites_site(self, core_plan_paint_reader_deref(core), host.row.id);
    if (!site_pair.some) {
        *error = TEXT("missing mounted site");
        return false;
    }
    return publication_sites_row_with_site(self, core, host, site_pair.value, sides, out, error);
}
