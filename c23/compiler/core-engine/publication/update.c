// engine/core-engine/src/publication/update.rs
#include "../core-engine.h"

#if EXACT_NATIVE
// The side table of a scene table, which `publication_side` and `publication_insert` take with each row.
static const struct side *update_side(enum scene_table table) {
    EACH_SIDE(side) {
        if (side->table == table)
            return side;
    }
    UNREACHABLE("scene table without a side");
}
#endif

static void update_count_compared(void *context, struct table_counters *c) {
    c->entries_compared += *(uint64_t *)context;
}

static void update_count_bytes(void *context, struct table_counters *c) {
    c->bytes_copied += *(uint64_t *)context;
}

#if EXACT_NATIVE
static void update_count_projected(void *context, struct table_counters *c) {
    (void)context;
    c->sites_projected += 1;
}
#endif

static void update_count_row(void *context, struct table_counters *c) {
    (void)context;
    c->sites_projected += 1;
    c->entries_compared += 1;
}

// The publication's site lookup, as `publish_reorder` takes it.
struct update_sites {
    struct publication_sites *self;
    const struct core_plan_paint_reader *core;
};

#if EXACT_NATIVE
static struct scene_kind_sites_site_pair_option update_site_of(void *context, struct slot_id id) {
    struct update_sites *sites = context;
    return publication_sites_site(sites->self, core_plan_paint_reader_deref(sites->core), id);
}
#endif

// Whether an entry of the scene leads to `node`, or to its outlet.
static bool update_entry_at(struct u64_scene_entry_slice_pair_map entries, uint32_t node) {
    EACH (e, entries) {
        if (e->value.first.node == node || e->value.first.outlet == node)
            return true;
    }
    return false;
}

// Two optional rows of a node's text are equal when both are absent or both are equal.
#if EXACT_NATIVE
static bool update_text_same(const struct scene_text_slice_pair *a, const struct scene_text_slice_pair *b) {
    if (!a || !b)
        return a == b;
    return scene_text_slice_pair_equal(a, b);
}

static int update_by_id(const void *a, const void *b) {
    const struct text_node *x = a, *y = b;
    return slot_id_compare(x->id, y->id);
}
#endif

static int update_by_place(const void *a, const void *b) {
    const struct size_scene_item_pair *x = a, *y = b;
    return x->first < y->first ? -1 : x->first > y->first;
}

// The in-place update refuses: the caller rebuilds the projection.
static bool update_refused(struct helpers_staged_option *out) {
    *out = (struct helpers_staged_option){};
    return true;
}

#if EXACT_NATIVE
// update.rs:8-41
struct scene_sides publication_sites_moves(struct publication_sites *self,
                                           const struct core_plan_paint_reader *core,
                                           const struct helpers_projection *last,
                                           struct pending_change *change) {
    (void)self;
    const struct core_session *session = core_plan_paint_reader_deref(core);
    struct scene_sides moves = {};
    const struct scene_sides *held = &last->tables.sides;
    uint32_t updated = change->updated.count;
    uint64_t moved_count = change->moved.count;
    table_work_table_work_count(core_session_table_work(session), update_count_compared, &moved_count);
    // The rows are drained: the loop below may extend `updated`, never `moved`.
    struct scene_delta_moved_list moved = change->moved;
    change->moved = (struct scene_delta_moved_list){};
    EACH (row, moved) {
        uint64_t key = row->number;
        struct f32_x2 from = {{bits_float(row->from.at[0]), bits_float(row->from.at[1])}};
        struct f32_x2 to = {{bits_float(row->to.at[0]), bits_float(row->to.at[1])}};
        struct transform_slice_pair *found = u64_transform_slice_pair_map_get(held->transforms, key);
        bool in_place = found && found->first.tx == from.at[0] && found->first.ty == from.at[1]
                        && found->first.scale == 1.0f && found->first.scale_y == 1.0f
                        && (to.at[0] != 0.0f || to.at[1] != 0.0f) && isfinite(to.at[0]) && isfinite(to.at[1])
                        && !u64_gesture_slice_pair_map_has(held->gestures, key);
        if (in_place) {
            struct transform next = transform_clone(&found->first);
            next.tx = to.at[0];
            next.ty = to.at[1];
            publication_side(update_side(SCENE_TABLE_TRANSFORM), &moves, &next);
        } else {
            struct reader_projection reader = core_session_reader(session);
            struct text_node_option got = reader_projection_get(&reader, row->id);
            if (got.some)
                PUSH(&change->updated, got.value);
        }
    }
    if (change->updated.count != updated)
        SORT(&change->updated, update_by_id);
    return moves;
}

// update.rs:45-84
bool publication_sites_update(struct publication_sites *self, const struct core_plan_paint_reader *core,
                              struct node_numbers *numbers, const struct helpers_projection *last,
                              struct text_node_list updates, const struct routing_entries *entries,
                              struct helpers_projection *out, struct slice *error) {
    const struct core_session *session = core_plan_paint_reader_deref(core);
    struct helpers_projection next = helpers_projection_clone(last);
    // Tables::extent is (0, 0) without debug assertions, so its byte count adds nothing.
    struct reader_projection reader = core_session_reader(session);
    publication_sites_add_parents(self, core, numbers, last, &updates);
    struct size_text_node_pair_list changes = {};
    struct core_fault fault_error = {};
    if (!published_rows_changes(&next.rows, updates, &changes, &fault_error)) {
        *error = helpers_fault(fault_error);
        return false;
    }
    EACH (change, changes) {
        size_t at = change->first;
        uint32_t node = 0;
        if (!node_numbers_number(numbers, &reader, change->second.id, &node, &fault_error)) {
            *error = helpers_fault(fault_error);
            return false;
        }
        struct u32_list children = TAKE(&next.tables.items.at[at].children);
        scene_sides_remove(&next.tables.sides, removal_new(node, SCENE_TABLE_NODE));
        struct host_row host = {};
        if (!host_row_update(node, change->second, children, &host, &fault_error)) {
            *error = helpers_fault(fault_error);
            return false;
        }
        struct core_engine_navigation_navigation *nav =
            navigation_with_bar_4294967295_core_engine_navigation_navigation_mut(
                next.nav.some ? &next.nav.value : nullptr);
        if (nav) {
            struct scene_kind_sites_site_pair_option site =
                publication_sites_site(self, session, host.row.id);
            if (!site.some) {
                *error = TEXT("missing mounted site");
                return false;
            }
            struct nav_update update = {};
            if (!core_engine_navigation_navigation_extract(node, &host.row, site.value.second, self->plan,
                                                           (struct u32_list_option){}, &update, error))
                return false;
            core_engine_navigation_navigation_apply(nav, node, update);
        }
        if (self->dialogs) {
            struct dialog_entry entry = {};
            if (!publication_sites_dialog_entry(self, core, &host, &entry, error))
                return false;
            dialogs_apply(&next.dialogs, node, entry);
        }
        struct scene_item item = {};
        if (!publication_sites_row(self, core, host, &next.tables.sides, &item, error))
            return false;
        next.tables.items.at[at] = item;
        publication_sites_keep_paint_order(self, node, &last->tables.sides, &next.tables.sides);
        table_work_table_work_count(core_session_table_work(session), update_count_projected, nullptr);
    }
    if (!publication_sites_publish_controls(self, &next, session, numbers, entries, error))
        return false;
    publication_sites_publish_scene_wide(
        self, core, numbers, (struct scene_item_list_option){true, next.tables.items}, &next.tables.sides);
    *out = next;
    return true;
}

#endif

// update.rs:92-255
bool publication_sites_update_in_place(struct publication_sites *self,
                                       const struct core_plan_paint_reader *core,
                                       const struct node_numbers *numbers,
                                       const struct helpers_projection *last, struct text_node_list *updates,
#if EXACT_NATIVE
                                       bool navigation, struct snapshot_snapshot_ref_u64_set_pair arg6,
#else
                                       bool navigation,
#endif
                                       struct helpers_staged_option *out, struct slice *error) {
#if EXACT_NATIVE
    const struct snapshot_snapshot *scene = arg6.first;
    struct u64_set pushed = arg6.second;
#endif
    const struct core_session *session = core_plan_paint_reader_deref(core);
#if EXACT_NATIVE
    publication_sites_add_parents(self, core, numbers, last, updates);
    if (!publication_sites_keeps_bars(self, core, numbers, last, *updates, pushed, scene))
        return update_refused(out);
#endif
    struct slot_id_stacking_inputs_pair_list_option stacking_updates =
        publication_sites_check_stacking_updates(self, core, numbers, last, *updates);
    if (!stacking_updates.some)
        return update_refused(out);
    struct reader_projection reader = core_session_reader(session);
    struct helpers_staged staged = {};
    staged.stacking_updates = stacking_updates.value;
    struct scene_sides fresh = {};
#if EXACT_NATIVE
    if (self->reorder) {
        bool reads = false;
        for (uint32_t i = 0; i < updates->count && !reads; i++)
            reads = publication_sites_reads_reorder(self, core, numbers, last, &updates->at[i], false);
        if (reads || !publication_sites_keeps_lists(self, core, numbers, last)) {
            struct update_sites sites = {self, core};
            reorder_publish_reorder(core, &reader, numbers, update_site_of, &sites, &fresh);
            struct u64_reorder_slice_pair_map held = last->tables.sides.reorders;
            uint64_t held_count = held.count;
            table_work_table_work_count(core_session_table_work(session), update_count_compared, &held_count);
            if (!u64_reorder_slice_pair_map_equal(fresh.reorders, held))
                return update_refused(out);
        }
    }
    // `keeps_bars` has refused every visit and every node around one.
    const struct core_engine_navigation_navigation *last_nav = last->nav.some ? &last->nav.value : nullptr;
    bool visits_refused =
        navigation_with_bar_4294967295_core_engine_navigation_navigation_ref(last_nav) != nullptr;
#else
    bool visits_refused = false;
#endif
    struct u32_list stand_in = {};
    struct core_fault fault_error = {};
    // The scratch keys stay within one block even for a whole page of edits.
    uint64_t keys[64] = {};
    for (uint32_t start = 0; start < updates->count; start += 64) {
        uint32_t end = start + 64 < updates->count ? start + 64 : updates->count;
        for (uint32_t i = start; i < end; i++) {
            const struct text_node *row = &updates->at[i];
            struct size_option at_option = published_rows_index(&last->rows, row->id);
            if (!at_option.some) {
                *error = helpers_fault((struct core_fault){.kind = CORE_FAULT_STALE_SLOT});
                return false;
            }
            size_t at = at_option.value;
            const struct scene_item *held = &last->tables.items.at[at];
            uint32_t node = held->node.node;
            // Only an existing mount can keep its number without staging a new one.
            struct u32_option reader_node = reader_projection_number(&reader, row->id);
            struct u32_option held_node = node_numbers_held(numbers, row->id);
            if (!reader_node.some || reader_node.value != node || !held_node.some || held_node.value != node)
                return update_refused(out);
            // A keyed row, a back action or an entry's node is the structural builder's.
            bool keyed_row =
                navigation && (helpers_navigates(row) || helpers_keyed_holds(&last->keyed, node));
            if (keyed_row || (!visits_refused && update_entry_at(last->tables.sides.entries, node)))
                return update_refused(out);
#if EXACT_NATIVE
            publication_sites_keep_reorder(self, node, &last->tables.sides, &fresh);
            if (self->snap)
                publication_sites_snap_row(self, core, &reader, row, &fresh);
#endif
            // The record reads only whether the node has children; its children stay.
            stand_in.count = 0;
            if (held->children.count)
                PUSH(&stand_in, held->children.at[0]);
            struct host_row host = {};
            if (!host_row_update(node, text_node_clone(row), TAKE(&stand_in), &host, &fault_error)) {
                *error = helpers_fault(fault_error);
                return false;
            }
#if EXACT_NATIVE
            bool has_dialog = self->dialogs;
            struct dialog_entry entry = {};
            if (has_dialog && !publication_sites_dialog_entry(self, core, &host, &entry, error))
                return false;
#endif
            struct scene_item built = {};
            if (!publication_sites_row(self, core, host, &fresh, &built, error))
                return false;
            stand_in = built.children;
            struct scene_node record = built.node;
#if EXACT_NATIVE
            if (has_dialog) {
                struct context_menu_option menu = dialogs_menu_for(&last->dialogs, scene, node, &entry);
                if (menu.some)
                    publication_side(update_side(SCENE_TABLE_CONTEXT_MENU), &fresh, &menu.value);
                if (dialogs_independent(&last->dialogs, scene, node, &entry)) {
                    PUSH(&staged.dialog_updates,
                         ((struct u32_dialog_entry_pair){.first = node, .second = entry}));
                } else {
                    const struct scene_sides *sides = &last->tables.sides;
                    uint64_t key = node;
                    if (!dialogs_keeps_dialog(&last->dialogs, scene, node, &entry)
                        || record.kind != held->node.kind
                        || !update_text_same(u64_scene_text_slice_pair_map_get(fresh.texts, key),
                                             u64_scene_text_slice_pair_map_get(sides->texts, key)))
                        return update_refused(out);
                    struct scene_dialog_slice_pair *root =
                        u64_scene_dialog_slice_pair_map_get(sides->dialogs, key);
                    if (root)
                        publication_insert(update_side(SCENE_TABLE_DIALOG), &fresh, &root->first,
                                           root->second);
                    struct dialog_part_slice_pair *part =
                        u64_dialog_part_slice_pair_map_get(sides->dialogparts, key);
                    if (part)
                        publication_side(update_side(SCENE_TABLE_DIALOG_PART), &fresh, &part->first);
                    struct scene_invocation_slice_pair *command =
                        u64_scene_invocation_slice_pair_map_get(sides->invocations, key);
                    if (command)
                        publication_side(update_side(SCENE_TABLE_INVOCATION), &fresh, &command->first);
                    struct access_actions_slice_pair *actions =
                        u64_access_actions_slice_pair_map_get(sides->access_actions, key);
                    if (actions)
                        publication_insert(update_side(SCENE_TABLE_ACCESS_ACTIONS), &fresh, &actions->first,
                                           actions->second);
                    struct access_details_slice_pair *details =
                        u64_access_details_slice_pair_map_get(sides->access_details, key);
                    if (details)
                        publication_insert(update_side(SCENE_TABLE_ACCESS_DETAILS), &fresh, &details->first,
                                           details->second);
                }
            }
#endif
            table_work_table_work_count(core_session_table_work(session), update_count_row, nullptr);
            // A changed record is published with its children, as the wire carries it.
            if (!scene_node_equal(&record, &held->node)) {
                struct u32_list children = u32_list_clone(held->children);
                uint64_t bytes = 4 * (uint64_t)children.count;
                table_work_table_work_count(core_session_table_work(session), update_count_bytes, &bytes);
                PUSH(&staged.items,
                     ((struct size_scene_item_pair){.first = at, .second = {record, children}}));
            }
            keys[i - start] = node;
        }
        struct u64_list batch = {keys, end - start, end - start};
        uint64_t compared = scene_sides_diff_nodes(&last->tables.sides, batch, self->stacking, &fresh, true,
                                                   &staged.rows, &staged.removals);
        table_work_table_work_count(core_session_table_work(session), update_count_compared, &compared);
    }
#if EXACT_NATIVE
    if (self->snap
        && !publication_sites_keeps_snap(self, core, numbers, last, staged.items, &staged.rows,
                                         staged.removals))
        return update_refused(out);
#endif
    // The comparison's order: items in preorder, removals by table, then key.
    SORT(&staged.items, update_by_place);
    helpers_sort_removals(&staged.removals);
    *out = (struct helpers_staged_option){true, staged};
    return true;
}
