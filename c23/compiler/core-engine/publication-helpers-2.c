// engine/core-engine/src/publication_helpers.rs
#include "core-engine.h"

#if EXACT_NATIVE
static bool publication_sites_scene_wide(struct publication_sites *self);
static void publication_sites_publish_snap(struct publication_sites *self,
                                           const struct core_plan_paint_reader *core,
                                           const struct reader_projection *reader,
                                           const struct text_node *row, uint8_t snap,
                                           struct scene_sides *sides);
#endif

// The `table_work().count` closures of the walks: each adds the counted entries to the session's counters.
static void helpers_add_compared(void *context, struct table_counters *counts) {
    counts->entries_compared += *(const uint64_t *)context;
}

static void helpers_count_compared(const struct core_plan_paint_reader *core, uint64_t n) {
    table_work_table_work_count(core_session_table_work(core_plan_paint_reader_deref(core)),
                                helpers_add_compared, &n);
}

// The site of a node, as the closures that the paint and reorder code call take it.
struct helpers_site_scope {
    struct publication_sites *self;
    const struct core_plan_paint_reader *core;
};

static struct scene_kind_sites_site_pair_option helpers_site_of(void *context, struct slot_id id) {
    const struct helpers_site_scope *scope = context;
    return publication_sites_site(scope->self, core_plan_paint_reader_deref(scope->core), id);
}

static struct u32_option helpers_declared(void *context, struct slot_id id) {
    struct scene_kind_sites_site_pair_option site = helpers_site_of(context, id);
    if (!site.some)
        return (struct u32_option){};
    return (struct u32_option){true, site.value.second.declaration};
}

// The corners of a box as its last projection showed them, or `None` when the projection has no row for it.
struct helpers_shown_context {
    const struct helpers_projection *last;
    const struct node_numbers *numbers;
};

static struct f32_x2_x4_option helpers_shown_corners(void *context, struct slot_id id) {
    const struct helpers_shown_context *shown = context;
    if (!shown->last || !published_rows_index(&shown->last->rows, id).some)
        return (struct f32_x2_x4_option){};
    struct u32_option held = node_numbers_held(shown->numbers, id);
    if (!held.some)
        return (struct f32_x2_x4_option){};
    const struct scene_paint_slice_pair *paint =
        u64_scene_paint_slice_pair_map_get(shown->last->tables.sides.paints, held.value);
    struct f32_x2_x4 corners = {};
    if (paint) {
        const struct scene_paint *p = &paint->first;
        corners.at[0] = (struct f32_x2){{p->top_left_x, p->top_left_y}};
        corners.at[1] = (struct f32_x2){{p->top_right_x, p->top_right_y}};
        corners.at[2] = (struct f32_x2){{p->bottom_right_x, p->bottom_right_y}};
        corners.at[3] = (struct f32_x2){{p->bottom_left_x, p->bottom_left_y}};
    }
    return (struct f32_x2_x4_option){true, corners};
}

// publication_helpers.rs:384-440
struct slot_id_stacking_inputs_pair_list_option publication_sites_structure_keeps_stacking(
    struct publication_sites *self, const struct core_plan_paint_reader *core,
    const struct helpers_projection *last, const struct pending_change *change,
    const struct node_numbers *numbers) {
    if (!self->stacking)
        return (struct slot_id_stacking_inputs_pair_list_option){true, {}};
    // A positioned descendant can isolate a later sibling of its wrapper.
    // Each such source has a paint row even if its wrapper has none. The old
    // subtree includes any removed or moved child. New children are checked below.
    const struct u64_scene_paint_order_slice_pair_map *ranks = &last->tables.sides.stacking;
    if (ranks->count) {
        EACH (parent, change->parents) {
            struct size_option start = published_rows_index(&last->rows, *parent);
            if (!start.some)
                return (struct slot_id_stacking_inputs_pair_list_option){};
            size_t end = start.value;
            for (;;) {
                uint32_t *node = LAST(last->tables.items.at[end].children);
                if (!node)
                    break;
                struct slot_id_option id = node_numbers_id(numbers, *node);
                if (!id.some)
                    return (struct slot_id_stacking_inputs_pair_list_option){};
                struct size_option next = published_rows_index(&last->rows, id.value);
                if (!next.some)
                    return (struct slot_id_stacking_inputs_pair_list_option){};
                end = next.value;
            }
            // Items are in preorder. Probe the smaller of this interval and
            // the sparse paint table, without fetching any retained core row.
            if (end - start.value <= ranks->count) {
                for (size_t i = start.value + 1; i <= end; i++) {
                    helpers_count_compared(core, 1);
                    if (u64_scene_paint_order_slice_pair_map_has(*ranks, last->tables.items.at[i].node.node))
                        return (struct slot_id_stacking_inputs_pair_list_option){};
                }
            } else {
                EACH (key, *ranks) {
                    helpers_count_compared(core, 1);
                    struct slot_id_option id = node_numbers_id(numbers, (uint32_t)key->key);
                    if (!id.some)
                        return (struct slot_id_stacking_inputs_pair_list_option){};
                    struct size_option at = published_rows_index(&last->rows, id.value);
                    if (!at.some)
                        return (struct slot_id_stacking_inputs_pair_list_option){};
                    if (start.value < at.value && at.value <= end)
                        return (struct slot_id_stacking_inputs_pair_list_option){};
                }
            }
        }
    }
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
    struct slot_id_stacking_inputs_pair_list fresh = {};
    EACH (id, change->created) {
        struct text_node_option row = reader_projection_get(&reader, *id);
        if (!row.some)
            return (struct slot_id_stacking_inputs_pair_list_option){};
        struct scene_kind_sites_site_pair_option site =
            helpers_site_of(&(struct helpers_site_scope){self, core}, *id);
        if (!site.some)
            return (struct slot_id_stacking_inputs_pair_list_option){};
        struct stacking_inputs inputs =
            publication_sites_stacking_inputs(core, &row.value, site.value.first, site.value.second);
        if (stacking_inputs_has_effect(inputs))
            return (struct slot_id_stacking_inputs_pair_list_option){};
        if (stacking_can_change(self->plan, site.value.second))
            PUSH(&fresh, ((struct slot_id_stacking_inputs_pair){*id, inputs}));
    }
    return (struct slot_id_stacking_inputs_pair_list_option){true, fresh};
}

// publication_helpers.rs:458-475
void helpers_staged_install(struct helpers_staged self, struct helpers_projection *last,
                            struct scene_sides rows, struct removal_list removals) {
#if EXACT_NATIVE
    EACH (update, self.dialog_updates)
        dialogs_apply(&last->dialogs, update->first, update->second);
#endif
    EACH (item, self.items)
        last->tables.items.at[item->first].node = item->second.node;
    EACH (removal, removals)
        scene_sides_remove(&last->tables.sides, *removal);
    scene_sides_merge(&last->tables.sides, rows);
}

// publication_helpers.rs:480-493
void publication_sites_round(struct publication_sites *self, const struct core_plan_paint_reader *core,
                             const struct text_node *row, struct paint_inputs *paint) {
    struct helpers_site_scope scope = {self, core};
    const struct concentric_following *code = paint_inputs_round(paint, core, helpers_declared, &scope, row);
    if (!code)
        return;
    // The first box held keeps its code; the box that follows only adds its row.
    struct concentric_following_ref_slot_id_list_pair *held = self->concentric;
    self->concentric = nullptr;
    if (!held)
        held = BOX(((struct concentric_following_ref_slot_id_list_pair){code, {}}));
    PUSH(&held->second, row->id);
    self->concentric = held;
}

// publication_helpers.rs:497-525
void publication_sites_add_concentric(struct publication_sites *self,
                                      const struct core_plan_paint_reader *core,
                                      const struct node_numbers *numbers,
                                      struct helpers_projection_ref_text_node_list_mut_pair_option change) {
    struct concentric_following_ref_slot_id_list_pair *held = self->concentric;
    if (!held)
        return;
    self->concentric = nullptr;
    struct helpers_site_scope scope = {self, core};
    struct helpers_shown_context shown = {change.some ? change.value.first : nullptr, numbers};
    struct text_node_list *changed = change.some ? change.value.second : nullptr;
    held->first->refresh(core, helpers_declared, &scope, helpers_shown_corners, &shown, &held->second,
                         changed);
    self->concentric = held;
}

#if EXACT_NATIVE
// publication_helpers.rs:530-532
static bool publication_sites_scene_wide(struct publication_sites *self) {
    return self->snap || self->reorder;
}
#endif

#if EXACT_NATIVE
// A moved item that has children on both sides: its position changes what its snap rows hold.
static bool helpers_moved(const struct helpers_projection *last, const struct size_scene_item_pair *change) {
    const struct scene_item *old = &last->tables.items.at[change->first];
    const struct scene_item *next = &change->second;
    return old->children.count && next->children.count
           && (old->node.x != next->node.x || old->node.y != next->node.y);
}

static bool helpers_same_port(const struct snap_port_slice_pair *a, const struct snap_port_slice_pair *b) {
    if (!a || !b)
        return a == b;
    return snap_port_slice_pair_equal(a, b);
}

static bool helpers_same_area(const struct snap_area_slice_pair *a, const struct snap_area_slice_pair *b) {
    if (!a || !b)
        return a == b;
    return snap_area_slice_pair_equal(a, b);
}

// Whether the rows of one node that the key names stand as they were held.
static bool helpers_snap_key_keeps(struct publication_sites *self, const struct core_plan_paint_reader *core,
                                   const struct node_numbers *numbers, const struct helpers_projection *last,
                                   const struct scene_sides *rows, const struct reader_projection *reader,
                                   uint64_t key, struct scene_sides *now) {
    struct slot_id_option id = node_numbers_id(numbers, (uint32_t)key);
    // A removed node takes its rows with it.
    struct text_node_option row =
        id.some ? reader_projection_get(reader, id.value) : (struct text_node_option){};
    if (!row.some)
        return true;
    publication_sites_snap_row(self, core, reader, &row.value, now);
    const struct scene_sides *held = &last->tables.sides;
    const struct snap_area_slice_pair *area = u64_snap_area_slice_pair_map_get(now->snapareas, key);
    const struct snap_area_slice_pair *held_area = u64_snap_area_slice_pair_map_get(held->snapareas, key);
    const struct snap_area_slice_pair *rows_area = u64_snap_area_slice_pair_map_get(rows->snapareas, key);
    return helpers_same_port(u64_snap_port_slice_pair_map_get(now->snapports, key),
                             u64_snap_port_slice_pair_map_get(held->snapports, key))
           && (helpers_same_area(area, held_area) || (area && helpers_same_area(area, rows_area)));
}

// publication_helpers.rs:539-586
bool publication_sites_keeps_snap(struct publication_sites *self, const struct core_plan_paint_reader *core,
                                  const struct node_numbers *numbers, const struct helpers_projection *last,
                                  struct size_scene_item_pair_list items, const struct scene_sides *rows,
                                  struct removal_list removals) {
    const struct scene_sides *held = &last->tables.sides;
    if (rows->snapports.count)
        return false;
    EACH (removal, removals) {
        if (removal->table == SCENE_TABLE_SNAP_PORT)
            return false;
    }
    if (held->snapports.count == 0)
        return true;
    if (!self->snap_spacing) {
        bool moved = false;
        EACH (item, items) {
            if (helpers_moved(last, item)) {
                moved = true;
                break;
            }
        }
        if (!moved)
            return true;
    }
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
    struct scene_sides now = {};
    helpers_count_compared(core, held->snapports.count + held->snapareas.count);
    EACH (entry, held->snapports) {
        if (!helpers_snap_key_keeps(self, core, numbers, last, rows, &reader, entry->key, &now))
            return false;
    }
    EACH (entry, held->snapareas) {
        if (!helpers_snap_key_keeps(self, core, numbers, last, rows, &reader, entry->key, &now))
            return false;
    }
    return true;
}

// publication_helpers.rs:588-599
void publication_sites_snap_row(struct publication_sites *self, const struct core_plan_paint_reader *core,
                                const struct reader_projection *reader, const struct text_node *row,
                                struct scene_sides *sides) {
    struct extended_option extended = reader_projection_extended(reader, row->id);
    uint8_t snap = extended.some ? extended.value.snap : 0;
    if (snap != 0)
        publication_sites_publish_snap(self, core, reader, row, snap, sides);
}

// The port that a snap area with a bit set in its high nibble belongs to: the nearest ancestor that
// scrolls, with the offset of the area inside it, and whether that ancestor lays out right to left.
static struct u32_u8_bool_f32_x2_tuple_option helpers_snap_port(struct publication_sites *self,
                                                                const struct core_plan_paint_reader *core,
                                                                const struct reader_projection *reader,
                                                                const struct text_node *row,
                                                                struct f32_x4 frame) {
    struct u32_u8_bool_f32_x2_tuple_option none = {};
    if (!row->layout.some || !row->layout.value.parent.some)
        return none;
    struct slot_id at = row->layout.value.parent.value;
    float x = frame.at[0], y = frame.at[1];
    for (;;) {
        struct scene_kind_sites_site_pair_option site =
            helpers_site_of(&(struct helpers_site_scope){self, core}, at);
        if (!site.some)
            return none;
        if (scene_kind_flags(site.value.first) & SCROLLS) {
            struct extended_option extended = reader_projection_extended(reader, at);
            uint8_t bits = extended.some ? extended.value.snap : 0;
            struct text_node_option node = reader_projection_get(reader, at);
            if (!node.some || !node.value.layout.some)
                return none;
            bool rtl = node.value.layout.value.direction == VALUE_DIRECTION_RTL;
            struct u32_option number = reader_projection_number(reader, at);
            if (!number.some)
                return none;
            return (struct u32_u8_bool_f32_x2_tuple_option){true, {number.value, bits & 0x0f, rtl, {{x, y}}}};
        }
        struct text_node_option parent = reader_projection_get(reader, at);
        if (!parent.some)
            return none;
        struct f32_x4 parent_frame =
            core_session_host_frame(core_plan_paint_reader_deref(core), &parent.value);
        x += parent_frame.at[0];
        y += parent_frame.at[1];
        if (!parent.value.layout.some || !parent.value.layout.value.parent.some)
            return none;
        at = parent.value.layout.value.parent.value;
    }
}

// A snap area depends on every ancestor up to its nearest scroller.
static void publication_sites_publish_snap(struct publication_sites *self,
                                           const struct core_plan_paint_reader *core,
                                           const struct reader_projection *reader,
                                           const struct text_node *row, uint8_t snap,
                                           struct scene_sides *sides) {
    struct f32_x4 frame = core_session_host_frame(core_plan_paint_reader_deref(core), row);
    struct u32_u8_bool_f32_x2_tuple_option owner = {};
    if ((snap >> 4) != 0)
        owner = helpers_snap_port(self, core, reader, row, frame);
    if (!self->native || !self->native->snap)
        UNREACHABLE("selected snap publisher");
    self->native->snap(core_plan_paint_reader_deref(core), row->id, row->number, snap, frame, owner, sides);
}

// publication_helpers.rs:636-665
void publication_sites_publish_scene_wide(struct publication_sites *self,
                                          const struct core_plan_paint_reader *core,
                                          const struct node_numbers *numbers,
                                          struct scene_item_list_option items, struct scene_sides *sides) {
    if (!publication_sites_scene_wide(self))
        return;
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
    if (self->reorder) {
        sides->reorders.count = 0;
        struct helpers_site_scope scope = {self, core};
        reorder_publish_reorder(core, &reader, numbers, helpers_site_of, &scope, sides);
    }
    // A full walk already emitted snap rows with each node.
    if (items.some && self->snap) {
        sides->snapports.count = 0;
        sides->snapareas.count = 0;
        EACH (item, items.value) {
            struct slot_id_option id = node_numbers_id(numbers, item->node.node);
            if (!id.some)
                UNREACHABLE("published node");
            struct extended_option extended = reader_projection_extended(&reader, id.value);
            uint8_t snap = extended.some ? extended.value.snap : 0;
            if (snap != 0) {
                struct text_node_option row = reader_projection_get(&reader, id.value);
                if (!row.some)
                    UNREACHABLE("mounted snap node");
                publication_sites_publish_snap(self, core, &reader, &row.value, snap, sides);
            }
        }
    }
}
#endif
