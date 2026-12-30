// engine/core-layout/src/table.rs
#include "core-layout.h"

#define CELL_PADDING 1.0f
#define SPACING 2.0f

static struct slot_id_option core_layout_driver_nearest_table_owner(struct core_layout_driver *self,
                                                                    struct slot_id slot);
static void core_layout_driver_mark_table_stale_for(struct core_layout_driver *self, struct slot_id slot);
static bool core_layout_driver_tracks_table_children(struct core_layout_driver *self, struct slot_id slot);
static void core_layout_driver_mark_stale_pair(struct core_layout_driver *self, struct slot_id id,
                                               struct slot_id_option parent);

// `self.nodes.find(&slot_key(slot))`
static struct node_meta *table_meta(struct core_layout_driver *self, struct slot_id slot) {
    return layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(slot)));
}

// `self.job`, the layout job that the driver's session holds.
static struct layout_job *table_job(struct core_layout_driver *self) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
}

// `self.job.tree()`.
static struct simple_tree *table_tree(struct core_layout_driver *self) {
    return layout_job_tree(table_job(self));
}

// `self.tables.as_ref()?.anon.get(&key)`
static struct layout_point *table_anon_offset(struct core_layout_driver *self, struct node_key key) {
    return self->tables ? node_key_layout_point_map_get(self->tables->anon, key) : nullptr;
}

// `list.contains(&id)`
static bool table_list_has(struct slot_id_list list, struct slot_id id) {
    EACH (item, list)
        if (slot_id_equal(*item, id))
            return true;
    return false;
}

// The context of a box that lays out its children as flex or grid items, or as blocks.
static enum table_context table_own_context(const struct node_meta *meta) {
    bool items = meta->style->display == VALUE_DISPLAY_FLEX || meta->style->display == VALUE_DISPLAY_GRID;
    return items ? TABLE_CONTEXT_ITEMS : TABLE_CONTEXT_BLOCK;
}

// table.rs:36-45
struct table_part_option table_part_of(enum layout_kind kind) {
    switch (kind) {
    case LAYOUT_KIND_TABLE:
        return (struct table_part_option){true, TABLE_PART_TABLE};
    case LAYOUT_KIND_TABLE_CAPTION:
        return (struct table_part_option){true, TABLE_PART_CAPTION};
    case LAYOUT_KIND_TABLE_HEAD:
    case LAYOUT_KIND_TABLE_BODY:
    case LAYOUT_KIND_TABLE_FOOT:
        return (struct table_part_option){true, TABLE_PART_GROUP};
    case LAYOUT_KIND_TABLE_ROW:
        return (struct table_part_option){true, TABLE_PART_ROW};
    case LAYOUT_KIND_TABLE_CELL:
        return (struct table_part_option){true, TABLE_PART_CELL};
    default:
        return (struct table_part_option){};
    }
}

// table.rs:99-101
bool table_tables_affects(const struct table_tables *self, struct slot_id id) {
    return slot_id_formed_map_has(self->formed, id) || slot_id_table_placed_map_has(self->placed, id);
}

// table.rs:104-107
void table_register_grid_and_table(struct solver_registry *reg) {
    layout_grid_register_measured_grid(reg);
    reg->table = reg->grid;
}

// table.rs:115-130
void table_apply_cell_padding(const struct computed_style *style, bool terminal,
                              struct style_box_style *out) {
    if (terminal)
        return;
    const struct style_prop_id pads[4] = {
        STYLE_PROP_ID_PAD_TOP,
        STYLE_PROP_ID_PAD_RIGHT,
        STYLE_PROP_ID_PAD_BOTTOM,
        STYLE_PROP_ID_PAD_LEFT,
    };
    for (size_t i = 0; i < 4; i++) {
        if (!computed_style_written(style, pads[i]))
            out->padding.at[i] = (struct length_value){.kind = LENGTH_VALUE_PX, .px = CELL_PADDING};
    }
}

// table.rs:137-143
struct table_tables *core_layout_driver_tables_mut(struct core_layout_driver *self) {
    if (self->txn_active && !self->tables_before.some) {
        struct table_tables *copy = self->tables ? BOX(table_tables_clone(self->tables)) : nullptr;
        self->tables_before = (struct table_tables_box_option){true, copy};
    }
    if (!self->tables)
        self->tables = BOX((struct table_tables){});
    return self->tables;
}

// table.rs:145-147
struct f32_x2 core_layout_driver_spacing(struct core_layout_driver *self) {
    float space = self->terminal_tables ? 0.0f : SPACING;
    return (struct f32_x2){{space, space}};
}

// table.rs:149-152
struct table_part_option core_layout_driver_part_of(struct core_layout_driver *self, struct slot_id slot) {
    struct node_meta *meta = table_meta(self, slot);
    return meta ? table_part_of(meta->kind) : (struct table_part_option){};
}

// table.rs:155-159
bool core_layout_driver_is_plain(struct core_layout_driver *self, struct slot_id part) {
    struct node_meta *meta = table_meta(self, part);
    return meta && computed_style_written(meta->style, STYLE_PROP_ID_DISPLAY);
}

// table.rs:161-181
struct table_context_option core_layout_driver_table_context(struct core_layout_driver *self,
                                                             struct slot_id slot) {
    struct node_meta *meta = table_meta(self, slot);
    if (!meta)
        return (struct table_context_option){};
    struct table_part_option part = table_part_of(meta->kind);
    if (!part.some)
        return (struct table_context_option){};
    switch (part.value) {
    case TABLE_PART_TABLE:
        if (!computed_style_written(meta->style, STYLE_PROP_ID_DISPLAY))
            return (struct table_context_option){true, TABLE_CONTEXT_TABLE};
        return (struct table_context_option){true, table_own_context(meta)};
    case TABLE_PART_GROUP:
    case TABLE_PART_ROW: {
        if (!meta->parent.some || !core_layout_driver_part_of(self, meta->parent.value).some)
            return (struct table_context_option){};
        struct table_context_option up = core_layout_driver_table_context(self, meta->parent.value);
        bool item = up.some && up.value == TABLE_CONTEXT_ITEMS;
        bool plain = core_layout_driver_is_plain(self, slot) && meta->style->display != VALUE_DISPLAY_NONE;
        if (!item && !plain)
            return (struct table_context_option){};
        return (struct table_context_option){true, table_own_context(meta)};
    }
    default:
        return (struct table_context_option){};
    }
}

// table.rs:183-206
struct slot_id_option core_layout_driver_table_of(struct core_layout_driver *self, struct slot_id slot) {
    if (core_layout_driver_table_context(self, slot).some)
        return (struct slot_id_option){};
    struct node_meta *meta = table_meta(self, slot);
    if (!meta || !meta->parent.some)
        return (struct slot_id_option){};
    struct slot_id parent = meta->parent.value;
    struct table_part_option part = core_layout_driver_part_of(self, slot);
    struct table_part_option up = core_layout_driver_part_of(self, parent);
    if (!part.some || !up.some)
        return (struct slot_id_option){};
    enum table_part kind = part.value;
    if (up.value == TABLE_PART_TABLE
        && (kind == TABLE_PART_CAPTION || kind == TABLE_PART_GROUP || kind == TABLE_PART_ROW)) {
        struct table_context_option ctx = core_layout_driver_table_context(self, parent);
        bool items = ctx.some && ctx.value == TABLE_CONTEXT_ITEMS;
        return items ? (struct slot_id_option){} : (struct slot_id_option){true, parent};
    }
    if (kind == TABLE_PART_ROW && up.value == TABLE_PART_GROUP) {
        struct table_context_option ctx = core_layout_driver_table_context(self, parent);
        if (ctx.some && ctx.value == TABLE_CONTEXT_BLOCK)
            return (struct slot_id_option){true, parent};
        if (ctx.some && ctx.value == TABLE_CONTEXT_ITEMS)
            return (struct slot_id_option){};
        struct node_meta *group = table_meta(self, parent);
        if (!group || !group->parent.some)
            return (struct slot_id_option){};
        struct slot_id table = group->parent.value;
        struct table_part_option table_part = core_layout_driver_part_of(self, table);
        bool is_table = table_part.some && table_part.value == TABLE_PART_TABLE;
        return is_table ? (struct slot_id_option){true, table} : (struct slot_id_option){};
    }
    if (kind == TABLE_PART_CELL && up.value == TABLE_PART_ROW) {
        struct table_context_option ctx = core_layout_driver_table_context(self, parent);
        if (ctx.some && ctx.value == TABLE_CONTEXT_BLOCK)
            return core_layout_driver_is_plain(self, slot) ? (struct slot_id_option){}
                                                           : (struct slot_id_option){true, parent};
        return core_layout_driver_table_of(self, parent);
    }
    return (struct slot_id_option){};
}

// table.rs:208-220
static struct slot_id_option core_layout_driver_nearest_table_owner(struct core_layout_driver *self,
                                                                    struct slot_id slot) {
    struct slot_id_option cur = {true, slot};
    while (cur.some) {
        if (core_layout_driver_table_context(self, cur.value).some)
            return cur;
        struct slot_id_option table = core_layout_driver_table_placing(self, cur.value);
        if (table.some)
            return table;
        struct node_meta *meta = table_meta(self, cur.value);
        cur = meta ? meta->parent : (struct slot_id_option){};
    }
    return (struct slot_id_option){};
}

// The next box up from `child` in the chain of table.rs: for an absolute box an ancestor that is
// positioned or holds fixed boxes, for a fixed box one that holds fixed boxes, else the parent.
static struct node_meta *table_nested_up(struct core_layout_driver *self, const struct node_meta *child) {
    if (!child->parent.some)
        return nullptr;
    enum style_position position = CONVERT_POSITION.at[child->style->position];
    struct node_meta *up = table_meta(self, child->parent.value);
    while (up) {
        bool match;
        if (position == STYLE_POSITION_ABSOLUTE && up->style->position != 0)
            match = true;
        else if (position == STYLE_POSITION_ABSOLUTE || position == STYLE_POSITION_FIXED)
            match = convert_contains_fixed(up->kind, up->style);
        else
            match = true;
        if (match)
            return up;
        up = up->parent.some ? table_meta(self, up->parent.value) : nullptr;
    }
    return nullptr;
}

// table.rs:224-239
bool core_layout_driver_is_nested(struct core_layout_driver *self, struct slot_id table) {
    for (struct node_meta *meta = table_meta(self, table); meta; meta = table_nested_up(self, meta)) {
        if (meta->kind == LAYOUT_KIND_TABLE_CELL || meta->style->display == VALUE_DISPLAY_FLEX
            || meta->style->display == VALUE_DISPLAY_GRID)
            return true;
    }
    return false;
}

// table.rs:242-252
void core_layout_driver_mark_nested_tables(struct core_layout_driver *self) {
    if (!self->tables)
        return;
    struct slot_id_list changed = {};
    EACH (entry, self->tables->formed) {
        if (entry->value.nested != core_layout_driver_is_nested(self, entry->key))
            PUSH(&changed, entry->key);
    }
    if (!changed.count)
        return;
    struct table_tables *tables = core_layout_driver_tables_mut(self);
    EACH (slot, changed)
        slot_id_set_add(&tables->stale, *slot);
}

// table.rs:254-263
static void core_layout_driver_mark_table_stale_for(struct core_layout_driver *self, struct slot_id slot) {
    struct slot_id_option owner = core_layout_driver_nearest_table_owner(self, slot);
    struct slot_id_option placed = core_layout_driver_table_placing(self, slot);
    bool formed = self->tables && slot_id_formed_map_has(self->tables->formed, slot);
    if (!owner.some && !placed.some && !formed)
        return;
    struct table_tables *tables = core_layout_driver_tables_mut(self);
    if (owner.some)
        slot_id_set_add(&tables->stale, owner.value);
    if (placed.some)
        slot_id_set_add(&tables->stale, placed.value);
    if (formed)
        slot_id_set_add(&tables->stale, slot);
}

// table.rs:265-269
static bool core_layout_driver_tracks_table_children(struct core_layout_driver *self, struct slot_id slot) {
    struct node_meta *meta = table_meta(self, slot);
    return meta && table_tracks_dom_children(meta->kind);
}

// table.rs:271-287
void core_layout_driver_table_on_mount(struct core_layout_driver *self, struct slot_id id,
                                       struct slot_id_option parent, enum layout_kind kind) {
    struct slot_id_option tracked = {};
    if (parent.some && core_layout_driver_tracks_table_children(self, parent.value))
        tracked = parent;
    if (!layout_kind_is_table_part(kind) && !tracked.some)
        return;
    struct table_tables *tables = core_layout_driver_tables_mut(self);
    struct slot_id_slot_id_list_map *children = &tables->dom_children;
    if (table_tracks_dom_children(kind))
        slot_id_slot_id_list_map_entry(children, id, nullptr);
    if (tracked.some) {
        struct slot_id_list *list = slot_id_slot_id_list_map_entry(children, tracked.value, nullptr);
        if (!table_list_has(*list, id))
            PUSH(list, id);
    }
    core_layout_driver_mark_stale_pair(self, id, parent);
}

// table.rs:289-294
static void core_layout_driver_mark_stale_pair(struct core_layout_driver *self, struct slot_id id,
                                               struct slot_id_option parent) {
    core_layout_driver_mark_table_stale_for(self, id);
    if (parent.some)
        core_layout_driver_mark_table_stale_for(self, parent.value);
}

// table.rs:298-313
bool core_layout_driver_table_place_before(struct core_layout_driver *self, struct slot_id id,
                                           struct slot_id parent, struct slot_id_option before) {
    if (!core_layout_driver_tracks_table_children(self, parent))
        return false;
    struct table_tables *tables = core_layout_driver_tables_mut(self);
    struct slot_id_list *list = slot_id_slot_id_list_map_entry(&tables->dom_children, parent, nullptr);
    RETAIN(child, list, !slot_id_equal(*child, id));
    uint32_t at = list->count;
    if (before.some) {
        for (uint32_t i = 0; i < list->count; i++) {
            if (slot_id_equal(list->at[i], before.value)) {
                at = i;
                break;
            }
        }
    }
    INSERT(list, at, id);
    core_layout_driver_mark_table_stale_for(self, parent);
    return core_layout_driver_table_context(self, parent).some
           || core_layout_driver_table_of(self, parent).some;
}

// table.rs:315-329
void core_layout_driver_table_on_style(struct core_layout_driver *self, struct slot_id id,
                                       enum layout_kind kind) {
    bool part = layout_kind_is_table_part(kind);
    if (!self->tables && !part)
        return;
    struct node_meta *meta = table_meta(self, id);
    struct slot_id_option parent = meta ? meta->parent : (struct slot_id_option){};
    bool involved = part
                    || (self->tables
                        && (table_tables_affects(self->tables, id)
                            || (parent.some && slot_id_formed_map_has(self->tables->formed, parent.value))));
    if (!involved)
        return;
    struct table_tables *tables = core_layout_driver_tables_mut(self);
    slot_id_set_add(&tables->dirty_parts, id);
    core_layout_driver_mark_stale_pair(self, id, parent);
}

// table.rs:331-352
void core_layout_driver_table_on_kind(struct core_layout_driver *self, struct slot_id id,
                                      enum layout_kind old_kind, enum layout_kind new_kind) {
    if (!layout_kind_is_table_part(old_kind) && !layout_kind_is_table_part(new_kind))
        return;
    if (table_tracks_dom_children(new_kind)) {
        struct slot_id_list children = {};
        struct node_key_option key = core_layout_driver_key_of(self, id);
        if (key.some) {
            struct node_key_list kids = simple_tree_children(table_tree(self), key.value);
            EACH (kid, kids) {
                struct slot_id_option child =
                    layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(*kid));
                if (child.some)
                    PUSH(&children, child.value);
            }
        }
        struct table_tables *tables = core_layout_driver_tables_mut(self);
        bool fresh;
        struct slot_id_list *list = slot_id_slot_id_list_map_entry(&tables->dom_children, id, &fresh);
        if (fresh)
            *list = children;
    }
    struct table_tables *tables = core_layout_driver_tables_mut(self);
    slot_id_set_add(&tables->dirty_parts, id);
    struct node_meta *meta = table_meta(self, id);
    core_layout_driver_mark_stale_pair(self, id, meta ? meta->parent : (struct slot_id_option){});
}

// table.rs:354-361
void core_layout_driver_table_set_span(struct core_layout_driver *self, struct slot_id id, bool row,
                                       struct u32_option span) {
    struct table_tables *tables = core_layout_driver_tables_mut(self);
    struct u32_option_u32_option_pair *entry =
        slot_id_u32_option_u32_option_pair_map_entry(&tables->spans, id, nullptr);
    struct u32_option *field = row ? &entry->second : &entry->first;
    if (u32_option_equal(*field, span))
        return;
    *field = span;
    core_layout_driver_mark_table_stale_for(self, id);
}

// table.rs:363-420
struct slot_id_list core_layout_driver_table_before_unmount(struct core_layout_driver *self,
                                                            struct slot_id id, struct slot_id_option parent) {
    if (!self->tables)
        return (struct slot_id_list){};
    const struct table_tables *tables = self->tables;
    bool parent_tracked = parent.some && slot_id_slot_id_list_map_has(tables->dom_children, parent.value);
    if (!parent_tracked && !table_tables_affects(tables, id)
        && !slot_id_slot_id_list_map_has(tables->dom_children, id)
        && !slot_id_u32_option_u32_option_pair_map_has(tables->spans, id)
        && !slot_id_set_has(tables->stale, id) && !slot_id_set_has(tables->dirty_parts, id))
        return (struct slot_id_list){};
    if (parent.some) {
        core_layout_driver_mark_table_stale_for(self, parent.value);
        struct table_tables *owner = core_layout_driver_tables_mut(self);
        struct slot_id_list *list = slot_id_slot_id_list_map_get(owner->dom_children, parent.value);
        if (list) {
            RETAIN(child, list, !slot_id_equal(*child, id));
        }
    }
    core_layout_driver_mark_table_stale_for(self, id);
    struct table_tables *t = core_layout_driver_tables_mut(self);
    slot_id_set_remove(&t->stale, id);
    slot_id_set_remove(&t->dirty_parts, id);
    slot_id_slot_id_list_map_remove(&t->dom_children, id, nullptr);
    slot_id_table_placed_map_remove(&t->placed, id, nullptr);
    slot_id_u32_option_u32_option_pair_map_remove(&t->spans, id, nullptr);
    struct formed removed = {};
    slot_id_formed_map_remove(&t->formed, id, &removed);
    EACH (part, removed.parts) {
        struct table_placed *placed = slot_id_table_placed_map_get(t->placed, *part);
        if (placed && slot_id_equal(placed->table, id))
            slot_id_table_placed_map_remove(&t->placed, *part, nullptr);
    }
    struct node_key_list anon_nodes = {};
    EACH (anon, removed.anon) {
        if (!anon->node.some)
            continue;
        node_key_layout_point_map_remove(&t->anon, anon->node.value, nullptr);
        PUSH(&anon_nodes, anon->node.value);
    }
    EACH (anon, anon_nodes) {
        struct node_key_option table_key = core_layout_driver_key_of(self, id);
        if (table_key.some) {
            struct node_key_list kids = COPY(simple_tree_children(table_tree(self), *anon));
            size_t at = simple_tree_children(table_tree(self), table_key.value).count;
            EACH (kid, kids) {
                layout_job_txn_reparent(table_job(self), *kid, table_key.value, at);
                at++;
            }
        }
        core_layout_driver_remove_anon_grid(self, *anon);
    }
    return removed.parts;
}

// table.rs:423-442
bool core_layout_driver_restore_table_parts(struct core_layout_driver *self, struct slot_id_list parts,
                                            struct core_fault *error) {
    EACH (slot, parts) {
        if (core_layout_driver_table_placing(self, *slot).some)
            continue;
        struct node_key_option key = core_layout_driver_key_of(self, *slot);
        if (!key.some)
            continue;
        // One with a context of its own sees to its children.
        if (!core_layout_driver_table_context(self, *slot).some) {
            struct node_key_list kids =
                core_layout_driver_slot_keys(self, core_layout_driver_dom_children_of(self, *slot));
            core_layout_driver_set_solver_children(self, key.value, kids);
        }
        bool restyled;
        if (!core_layout_driver_restyle_slot(self, *slot, &restyled, error))
            return false;
    }
    return true;
}

// table.rs:444-446
struct node_key_list core_layout_driver_slot_keys(struct core_layout_driver *self,
                                                  struct slot_id_list slots) {
    struct node_key_list keys = {};
    EACH (slot, slots) {
        struct node_key_option key = core_layout_driver_flow_key(self, *slot);
        if (key.some)
            PUSH(&keys, key.value);
    }
    return keys;
}

// table.rs:449-452
struct node_key_option core_layout_driver_flow_key(struct core_layout_driver *self, struct slot_id slot) {
    struct node_meta *meta = table_meta(self, slot);
    if (!meta || !meta->key.some || node_meta_viewport(meta).some)
        return (struct node_key_option){};
    return meta->key;
}

// table.rs:454-457
void core_layout_driver_remove_anon_grid(struct core_layout_driver *self, struct node_key anon) {
    struct layout_job *job = table_job(self);
    layout_job_txn_remove_begin(job, anon);
    while (!layout_job_txn_remove_step(job)) {
    }
}

// table.rs:459-470
bool core_layout_driver_table_record_anon_placement(struct core_layout_driver *self, struct node_key key,
                                                    struct layout_point_option offset) {
    bool owned = self->tables && node_key_layout_point_map_has(self->tables->anon, key);
    if (offset.some && owned)
        node_key_layout_point_map_put(&core_layout_driver_tables_mut(self)->anon, key, offset.value);
    return owned;
}

// table.rs:473-475
struct slot_id_option core_layout_driver_table_placing(struct core_layout_driver *self, struct slot_id slot) {
    if (!self->tables)
        return (struct slot_id_option){};
    struct table_placed *placed = slot_id_table_placed_map_get(self->tables->placed, slot);
    return placed ? (struct slot_id_option){true, placed->table} : (struct slot_id_option){};
}

// table.rs:478-490
struct node_key_option_layout_point_pair core_layout_driver_placement_past_tables(
    struct core_layout_driver *self, const struct node_meta *meta) {
    struct node_key_option parent = meta->placed_parent;
    struct layout_point at = meta->placed_offset;
    while (parent.some) {
        struct layout_point *offset = table_anon_offset(self, parent.value);
        if (!offset)
            break;
        at.x = layout_unit_add_add(at.x, offset->x);
        at.y = layout_unit_add_add(at.y, offset->y);
        parent = simple_tree_parent(table_tree(self), parent.value);
    }
    return (struct node_key_option_layout_point_pair){parent, at};
}

// table.rs:492-497
struct u32_u32_pair core_layout_driver_cell_spans(struct core_layout_driver *self, struct slot_id slot) {
    struct u32_option_u32_option_pair spans = {};
    if (self->tables) {
        struct u32_option_u32_option_pair *found =
            slot_id_u32_option_u32_option_pair_map_get(self->tables->spans, slot);
        if (found)
            spans = *found;
    }
    uint32_t col = spans.first.some ? spans.first.value : 1;
    uint32_t row = spans.second.some ? spans.second.value : 1;
    return (struct u32_u32_pair){col, row};
}

// table.rs:499-504
struct slot_id_list core_layout_driver_dom_children_of(struct core_layout_driver *self, struct slot_id slot) {
    if (!self->tables)
        return (struct slot_id_list){};
    struct slot_id_list *children = slot_id_slot_id_list_map_get(self->tables->dom_children, slot);
    return children ? *children : (struct slot_id_list){};
}

// table.rs:506-510
bool core_layout_driver_is_shown(struct core_layout_driver *self, struct slot_id slot) {
    struct node_meta *meta = table_meta(self, slot);
    return meta && meta->style->display != VALUE_DISPLAY_NONE && !meta->is_caption;
}
