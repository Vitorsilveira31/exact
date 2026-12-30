// engine/core-layout/src/table.rs
#include "core-layout.h"

static struct formed_slot_id_table_placed_pair_list_pair core_layout_driver_form_grid(
    struct core_layout_driver *self, struct slot_id table, struct slot_id_list children,
    struct table_context_option ctx);
static bool core_layout_driver_make_table(struct core_layout_driver *self, struct slot_id table,
                                          struct core_fault *error);

// The rows of one row group, with the element that holds them if it has one.
struct form_group {
    struct slot_id_option part;
    struct slot_id_list rows;
};
LIST(form_group_list, struct form_group);

struct form_group_option {
    bool some;
    struct form_group value;
};

// A table that is rebuilt, with the number of its ancestors, so that outer tables come first.
struct table_stale {
    uint32_t depth;
    struct slot_id slot;
};
LIST(table_stale_list, struct table_stale);

LIST(slot_id_list_list, struct slot_id_list);

// `self.job.tree()`, reached through the driver's session.
static struct layout_job *table_job(struct core_layout_driver *self) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
}

static struct simple_tree *table_tree(struct core_layout_driver *self) {
    return layout_job_tree(table_job(self));
}

// `self.nodes.find(&slot_key(slot))`
static struct node_meta *table_find_node(struct core_layout_driver *self, struct slot_id slot) {
    return layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(slot)));
}

// `self.nodes.find(&slot_key(slot))?.parent`
static struct slot_id_option table_parent(struct core_layout_driver *self, struct slot_id slot) {
    struct node_meta *meta = table_find_node(self, slot);
    return meta ? meta->parent : (struct slot_id_option){};
}

// The number of the slot and of its ancestors.
static uint32_t table_depth(struct core_layout_driver *self, struct slot_id slot) {
    uint32_t depth = 0;
    for (struct slot_id_option at = {true, slot}; at.some; at = table_parent(self, at.value))
        depth++;
    return depth;
}

static int table_stale_order(const void *a, const void *b) {
    const struct table_stale *x = a, *y = b;
    return (x->depth > y->depth) - (x->depth < y->depth);
}

static int table_node_key_differs(const void *a, const void *b) {
    return !node_key_equal(*(const struct node_key *)a, *(const struct node_key *)b);
}

static struct length_value_x4 table_zero_lengths(void) {
    struct length_value zero = {.kind = LENGTH_VALUE_PX};
    return (struct length_value_x4){{zero, zero, zero, zero}};
}

static uint32_t form_saturating_add(uint32_t a, uint32_t b) {
    return a > UINT32_MAX - b ? UINT32_MAX : a + b;
}

// `of(s, part)` in `form_grid`
static bool form_grid_of(struct core_layout_driver *self, struct slot_id s, enum table_part part) {
    struct table_part_option found = core_layout_driver_part_of(self, s);
    return found.some && found.value == part && core_layout_driver_is_shown(self, s);
}

// `plain(row)` in `form_grid`: a plain box that is not the table itself.
static bool form_grid_plain(struct core_layout_driver *self, struct slot_id table, struct slot_id row) {
    return !slot_id_equal(row, table) && core_layout_driver_is_plain(self, row);
}

// `place(area, spans)` in `form_grid`
static struct table_placed form_grid_place(struct slot_id table, struct table_area area,
                                           struct u32_u32_pair spans) {
    return (struct table_placed){.table = table, .area = area, .spans = spans};
}

// `whole_item(slot, row, n)` in `form_grid`
static struct slot_id_table_placed_pair form_grid_whole(struct slot_id table, struct slot_id slot,
                                                        uint32_t row, uint32_t rows) {
    struct u32_u32_pair spans = {1, 1};
    return (struct slot_id_table_placed_pair){
        slot, form_grid_place(table, table_area_whole_rows(row, rows), spans)};
}

// One run of visible children of a block, with the grid it forms, added to `formed` and `placed`.
static void form_block_run(struct core_layout_driver *self, struct slot_id table, struct slot_id_list run,
                           struct table_context_option context, struct formed *formed,
                           struct slot_id_table_placed_pair_list *placed) {
    struct formed_slot_id_table_placed_pair_list_pair grid =
        core_layout_driver_form_grid(self, table, run, context);
    if (!grid.first.parts.count)
        return;
    uint32_t grid_idx = formed->anon.count;
    EACH (item, grid.second) {
        item->second.grid = grid_idx;
        if (item->second.cell.some)
            item->second.cell.value = grid_idx + 1 + item->second.cell.value;
    }
    EXTEND(&formed->parts, grid.first.parts);
    PUSH(&formed->anon, ((struct table_anonymous){.columns = grid.first.columns, .parts = grid.first.parts}));
    EXTEND(&formed->anon, grid.first.anon);
    EXTEND(placed, grid.second);
}

// The key of the anonymous cell around `slot` when it has one, else of the box of `slot`.
static struct node_key_option table_part_key(struct core_layout_driver *self, const struct formed *formed,
                                             struct slot_id slot) {
    struct table_placed *placed =
        self->tables ? slot_id_table_placed_map_get(self->tables->placed, slot) : nullptr;
    if (placed && placed->cell.some) {
        struct node_key_option around = formed->anon.at[placed->cell.value].node;
        if (around.some)
            return around;
    }
    return core_layout_driver_flow_key(self, slot);
}

// The boxes of parts, or the anonymous cells around them; a repeat next to another is dropped.
static struct node_key_list table_part_keys(struct core_layout_driver *self, const struct formed *formed,
                                            struct slot_id_list parts) {
    struct node_key_list keys = {};
    EACH (part, parts) {
        struct node_key_option key = table_part_key(self, formed, *part);
        if (key.some)
            PUSH(&keys, key.value);
    }
    DEDUP(&keys, table_node_key_differs);
    return keys;
}

// table.rs:512-554
struct formed_slot_id_table_placed_pair_list_pair core_layout_driver_form(struct core_layout_driver *self,
                                                                          struct slot_id table) {
    struct table_context_option context = core_layout_driver_table_context(self, table);
    struct slot_id_list children = core_layout_driver_dom_children_of(self, table);
    struct formed formed = {.context = context};
    struct slot_id_table_placed_pair_list placed = {};
    if (!context.some || context.value == TABLE_CONTEXT_ITEMS)
        return (struct formed_slot_id_table_placed_pair_list_pair){formed, placed};
    if (context.value == TABLE_CONTEXT_TABLE)
        return core_layout_driver_form_grid(self, table, children, context);
    struct slot_id_list shown = {};
    EACH (c, children) {
        if (core_layout_driver_is_shown(self, *c))
            PUSH(&shown, *c);
    }
    // Visible children of another context separate anonymous grids.
    uint32_t start = 0;
    for (uint32_t i = 0; i <= shown.count; i++) {
        bool separator = i == shown.count;
        if (!separator) {
            struct slot_id_option owner = core_layout_driver_table_of(self, shown.at[i]);
            separator = !owner.some || !slot_id_equal(owner.value, table);
        }
        if (!separator)
            continue;
        if (i > start)
            form_block_run(self, table, SUBLIST(shown, start, i), context, &formed, &placed);
        start = i + 1;
    }
    return (struct formed_slot_id_table_placed_pair_list_pair){formed, placed};
}

// table.rs:556-685
static struct formed_slot_id_table_placed_pair_list_pair core_layout_driver_form_grid(
    struct core_layout_driver *self, struct slot_id table, struct slot_id_list children,
    struct table_context_option ctx) {
    struct slot_id_table_placed_pair_list out = {};
    struct table_anonymous_list anon = {};
    uint32_t y = 0;
    EACH (c, children) {
        if (form_grid_of(self, *c, TABLE_PART_CAPTION)) {
            PUSH(&out, form_grid_whole(table, *c, y, 1));
            y += 1;
        }
    }
    struct form_group_list groups = {};
    struct form_group_option head = {}, foot = {};
    struct slot_id_list run = {};
    struct table_part_option own = core_layout_driver_part_of(self, table);
    if (own.some && own.value == TABLE_PART_TABLE) {
        EACH (c, children) {
            if (form_grid_of(self, *c, TABLE_PART_ROW)
                || (form_grid_of(self, *c, TABLE_PART_GROUP) && core_layout_driver_is_plain(self, *c))) {
                PUSH(&run, *c);
                continue;
            }
            if (run.count) {
                struct form_group taken = {.rows = TAKE(&run)};
                PUSH(&groups, taken);
            }
            if (form_grid_of(self, *c, TABLE_PART_GROUP)) {
                struct slot_id_list rows = {};
                struct slot_id_list below = core_layout_driver_dom_children_of(self, *c);
                EACH (r, below) {
                    if (form_grid_of(self, *r, TABLE_PART_ROW))
                        PUSH(&rows, *r);
                }
                struct form_group group = {.part = {true, *c}, .rows = rows};
                struct node_meta *meta = table_find_node(self, *c);
                if (meta && meta->kind == LAYOUT_KIND_TABLE_HEAD && !head.some)
                    head = (struct form_group_option){true, group};
                else if (meta && meta->kind == LAYOUT_KIND_TABLE_FOOT && !foot.some)
                    foot = (struct form_group_option){true, group};
                else
                    PUSH(&groups, group);
            }
        }
        if (run.count) {
            struct form_group rest = {.rows = run};
            PUSH(&groups, rest);
        }
    }
    if (own.some && own.value == TABLE_PART_GROUP) {
        struct form_group group = {};
        EACH (s, children) {
            if (form_grid_of(self, *s, TABLE_PART_ROW))
                PUSH(&group.rows, *s);
        }
        PUSH(&groups, group);
    } else if (own.some && own.value == TABLE_PART_ROW) {
        struct form_group group = {};
        PUSH(&group.rows, table);
        PUSH(&groups, group);
    }
    struct form_group_list order = {};
    if (head.some)
        PUSH(&order, head.value);
    EXTEND(&order, groups);
    if (foot.some)
        PUSH(&order, foot.value);

    uint32_t columns = 0;
    EACH (group, order) {
        // Plain boxes next to each other share one anonymous row.
        struct slot_id_list_list rows = {};
        for (uint32_t start = 0; start < group->rows.count;) {
            uint32_t end = start + 1;
            while (end < group->rows.count && form_grid_plain(self, table, group->rows.at[end - 1])
                   && form_grid_plain(self, table, group->rows.at[end]))
                end++;
            PUSH(&rows, SUBLIST(group->rows, start, end));
            start = end;
        }
        if (group->part.some)
            PUSH(&out, form_grid_whole(table, group->part.value, y, rows.count));
        struct table_group slots = table_group_new(y, rows.count);
        EACH (boxes, rows) {
            table_group_start_row(&slots);
            struct slot_id row = boxes->at[0];
            struct slot_id_list cells = {};
            if (form_grid_plain(self, table, row)) {
                cells = *boxes;
            } else if (slot_id_equal(row, table)) {
                cells = children;
            } else {
                PUSH(&out, form_grid_whole(table, row, y, 1));
                cells = core_layout_driver_dom_children_of(self, row);
            }
            bool open_some = false;
            struct table_placed open_item = {};
            EACH (cell, cells) {
                bool keep =
                    core_layout_driver_is_shown(self, *cell)
                    && (form_grid_plain(self, table, row) || form_grid_of(self, *cell, TABLE_PART_CELL));
                if (!keep)
                    continue;
                // One anonymous cell holds all plain boxes next to each other (CSS Tables 3 §2.2.1).
                bool plain = core_layout_driver_is_plain(self, *cell);
                struct table_placed item = {};
                if (open_some && plain) {
                    item = open_item;
                } else {
                    struct u32_u32_pair spans =
                        plain ? (struct u32_u32_pair){1, 1} : core_layout_driver_cell_spans(self, *cell);
                    item = form_grid_place(table, table_group_cell(&slots, spans.first, spans.second), spans);
                    if (plain) {
                        PUSH(&anon, ((struct table_anonymous){.cell = true}));
                        item.cell = (struct size_option){true, anon.count - 1};
                    }
                }
                open_some = plain;
                open_item = item;
                if (item.cell.some)
                    PUSH(&anon.at[item.cell.value].parts, *cell);
                uint32_t reach = form_saturating_add(item.area.column, item.area.columns);
                if (reach > columns)
                    columns = reach;
                PUSH(&out, ((struct slot_id_table_placed_pair){.first = *cell, .second = item}));
            }
            y += 1;
        }
    }
    columns = columns < MAX_TABLE_COLUMNS ? columns : MAX_TABLE_COLUMNS;
    EACH (item, out)
        item->second.columns = columns;
    struct formed formed = {.columns = columns, .context = ctx, .anon = anon};
    EACH (item, out)
        PUSH(&formed.parts, item->first);
    return (struct formed_slot_id_table_placed_pair_list_pair){formed, out};
}

// table.rs:688-703
// Rebuild all stale table grids before the next layout pass.
bool core_layout_driver_refresh_tables(struct core_layout_driver *self, struct core_fault *error) {
    for (uint32_t round = 0; round < 4; round++) {
        if (!self->tables || !self->tables->stale.count)
            return true;
        struct table_tables *tables = core_layout_driver_tables_mut(self);
        struct slot_id_set taken = TAKE(&tables->stale);
        // A table before the parts in it, whose rows' boxes it may still hold.
        struct table_stale_list stale = {};
        EACH (slot, taken) {
            struct table_stale entry = {.depth = table_depth(self, *slot), .slot = *slot};
            PUSH(&stale, entry);
        }
        SORT(&stale, table_stale_order);
        EACH (entry, stale)
            TRY(core_layout_driver_make_table(self, entry->slot, error));
    }
    return true;
}

// table.rs:705-714
void core_layout_driver_set_solver_children(struct core_layout_driver *self, struct node_key parent_key,
                                            struct node_key_list desired) {
    for (size_t idx = 0; idx < desired.count; idx++) {
        struct node_key child_key = desired.at[idx];
        struct simple_tree *tree = table_tree(self);
        struct node_key_option parent = simple_tree_parent(tree, child_key);
        struct size_option index = simple_tree_child_index(tree, child_key);
        if (!parent.some || !node_key_equal(parent.value, parent_key) || !index.some || index.value != idx)
            layout_job_txn_reparent(table_job(self), child_key, parent_key, idx);
    }
}

// table.rs:716-849
static bool core_layout_driver_make_table(struct core_layout_driver *self, struct slot_id table,
                                          struct core_fault *error) {
    struct node_key_option key = core_layout_driver_key_of(self, table);
    if (!key.some)
        return true;
    struct node_key table_key = key.value;
    struct formed_slot_id_table_placed_pair_list_pair form = core_layout_driver_form(self, table);
    struct formed formed = form.first;
    struct slot_id_table_placed_pair_list placed = form.second;
    bool laid = formed.context.some && formed.context.value == TABLE_CONTEXT_TABLE;
    struct writing writing = simple_tree_style(table_tree(self), table_key)->writing;
    struct f32_x2 spacing = core_layout_driver_spacing(self);
    formed.nested = core_layout_driver_is_nested(self, table);

    struct node_key_list prior_anon = {};
    struct formed *prior = self->tables ? slot_id_formed_map_get(self->tables->formed, table) : nullptr;
    if (prior) {
        EACH (grid, prior->anon) {
            if (grid->node.some)
                PUSH(&prior_anon, grid->node.value);
        }
    }
    struct table_tables *tables = core_layout_driver_tables_mut(self);
    struct formed before = {};
    slot_id_formed_map_remove(&tables->formed, table, &before);
    struct slot_id_table_placed_map was = {};
    EACH (slot, before.parts) {
        struct table_placed *at = slot_id_table_placed_map_get(tables->placed, *slot);
        if (at && slot_id_equal(at->table, table)) {
            struct table_placed removed = {};
            slot_id_table_placed_map_remove(&tables->placed, *slot, &removed);
            slot_id_table_placed_map_put(&was, *slot, removed);
        }
    }
    EACH (p, placed)
        slot_id_table_placed_map_put(&tables->placed, p->first, p->second);
    for (uint32_t i = 0; i < formed.anon.count; i++) {
        struct table_anonymous *grid = &formed.anon.at[i];
        struct style_box_style anon_style = style_box_style_default();
        anon_style.writing = writing;
        if (grid->cell) {
            struct table_placed first =
                *slot_id_table_placed_map_get(core_layout_driver_tables_mut(self)->placed, grid->parts.at[0]);
            anon_style.display = STYLE_DISPLAY_BLOCK;
            anon_style.part = (struct box_part_option){true, BOX_PART_TABLE_CELL};
            anon_style.align_self = STYLE_ALIGN_SELF_BASELINE;
            table_area_place(first.area, first.columns, &anon_style);
        } else {
            table_set_table_tracks(grid->columns, spacing, &anon_style);
        }
        struct node_key node;
        if (i < prior_anon.count) {
            node = prior_anon.at[i];
            layout_job_txn_set_shared_style(table_job(self), node, BOX(anon_style));
        } else {
            node = layout_job_txn_insert_shared(table_job(self), (struct node_key_option){true, table_key},
                                                BOX(anon_style));
            node_key_layout_point_map_put(&core_layout_driver_tables_mut(self)->anon, node,
                                          (struct layout_point){});
        }
        grid->node = (struct node_key_option){true, node};
    }
    TRY(core_layout_driver_restore_table_parts(self, before.parts, error));

    for (size_t n = 0; n < formed.anon.count; n++) {
        struct table_anonymous *grid = &formed.anon.at[n];
        struct node_key_list items = grid->cell ? core_layout_driver_slot_keys(self, grid->parts)
                                                : table_part_keys(self, &formed, grid->parts);
        core_layout_driver_set_solver_children(self, grid->node.value, items);
    }
    // The table around a part has set its children and its style.
    bool is_part = !formed.context.some && core_layout_driver_table_placing(self, table).some;
    // In document order, but for the parts of a table that is laid out as one grid.
    for (size_t n = 0; n <= formed.parts.count; n++) {
        struct slot_id owner = n == 0 ? table : formed.parts.at[n - 1];
        bool own = slot_id_equal(owner, table);
        if ((own && is_part) || (!own && core_layout_driver_table_context(self, owner).some))
            continue;
        struct node_key_list keys = {};
        if (own && laid)
            keys = table_part_keys(self, &formed, formed.parts);
        struct size_option last = {};
        struct slot_id_list children = core_layout_driver_dom_children_of(self, owner);
        EACH (child, children) {
            struct table_placed *p =
                self->tables ? slot_id_table_placed_map_get(self->tables->placed, *child) : nullptr;
            if (!p) {
                struct node_key_option flow = core_layout_driver_flow_key(self, *child);
                if (flow.some)
                    PUSH(&keys, flow.value);
            } else if (own && !laid && slot_id_equal(p->table, table)
                       && !(last.some && last.value == p->grid)) {
                last = (struct size_option){true, p->grid};
                struct node_key_option node = formed.anon.at[p->grid].node;
                if (node.some)
                    PUSH(&keys, node.value);
            }
        }
        struct node_key_option owner_key = core_layout_driver_key_of(self, owner);
        if (owner_key.some)
            core_layout_driver_set_solver_children(self, owner_key.value, keys);
    }

    EACH (anon, prior_anon) {
        bool used = false;
        EACH (g, formed.anon) {
            if (g->node.some && node_key_equal(g->node.value, *anon)) {
                used = true;
                break;
            }
        }
        if (!used) {
            node_key_layout_point_map_remove(&core_layout_driver_tables_mut(self)->anon, *anon, nullptr);
            core_layout_driver_remove_anon_grid(self, *anon);
        }
    }

    // Restyle child contexts if formatting context changed.
    struct slot_id_list child_contexts = {};
    struct slot_id_list kids = core_layout_driver_dom_children_of(self, table);
    EACH (c, kids) {
        struct table_context_option ctx = core_layout_driver_table_context(self, *c);
        struct formed *prev = self->tables ? slot_id_formed_map_get(self->tables->formed, *c) : nullptr;
        bool changed = !prev || !table_context_option_equal(prev->context, ctx);
        if ((ctx.some || prev) && (!table_context_option_equal(before.context, formed.context) || changed))
            PUSH(&child_contexts, *c);
    }
    if (child_contexts.count) {
        struct table_tables *stale_owner = core_layout_driver_tables_mut(self);
        EACH (c, child_contexts)
            slot_id_set_add(&stale_owner->stale, *c);
    }

    if (formed.context.some)
        slot_id_formed_map_put(&core_layout_driver_tables_mut(self)->formed, table, formed);
    bool restyled = false;
    if (!is_part)
        TRY(core_layout_driver_restyle_slot(self, table, &restyled, error));
    EACH (p, placed) {
        bool dirty = slot_id_set_remove(&core_layout_driver_tables_mut(self)->dirty_parts, p->first);
        struct table_placed *old = slot_id_table_placed_map_get(was, p->first);
        if (dirty || !old || !table_placed_equal(old, &p->second))
            TRY(core_layout_driver_restyle_slot(self, p->first, &restyled, error));
    }
    return true;
}

// table.rs:852-902
// A change of environment or visibility can restyle a box without reforming its grid.
void core_layout_driver_apply_table_style(struct core_layout_driver *self, struct slot_id id,
                                          enum layout_kind kind, const struct computed_style *style,
                                          struct style_box_style *out) {
    if (out->display == STYLE_DISPLAY_NONE)
        return;
    if (!self->tables)
        UNREACHABLE("a table part is restyled only when the driver has tables");
    struct table_tables *tables = self->tables;
    struct formed *grid = slot_id_formed_map_get(tables->formed, id);
    if (grid && grid->context.some && grid->context.value == TABLE_CONTEXT_TABLE) {
        table_set_table_tracks(grid->columns, core_layout_driver_spacing(self), out);
        out->part =
            grid->nested ? (struct box_part_option){true, BOX_PART_NESTED_TABLE} : (struct box_part_option){};
        if (!computed_style_written(style, STYLE_PROP_ID_BOX_SIZING))
            out->box_sizing = STYLE_BOX_SIZING_BORDER_BOX;
        return;
    }
    struct table_placed *p = slot_id_table_placed_map_get(tables->placed, id);
    if (!p || p->cell.some)
        return;
    struct table_part_option found = table_part_of(kind);
    if (!found.some)
        return;
    if (found.value == TABLE_PART_TABLE)
        return;
    if (found.value == TABLE_PART_CAPTION) {
        out->part = (struct box_part_option){true, BOX_PART_TABLE_CAPTION};
    } else {
        enum box_part part = BOX_PART_TABLE_BODY;
        if (kind == LAYOUT_KIND_TABLE_ROW)
            part = BOX_PART_TABLE_ROW;
        else if (kind == LAYOUT_KIND_TABLE_HEAD)
            part = BOX_PART_TABLE_HEAD;
        else if (kind == LAYOUT_KIND_TABLE_FOOT)
            part = BOX_PART_TABLE_FOOT;
        else if (kind == LAYOUT_KIND_TABLE_CELL)
            part = BOX_PART_TABLE_CELL;
        out->margin = table_zero_lengths();
        table_set_part_sizes(part, simple_tree_calc_table(table_tree(self)), out);
        if (part != BOX_PART_TABLE_CELL) {
            out->padding = table_zero_lengths();
            out->border = (struct layout_sides){};
            out->overflow = (struct overflow_x2){{OVERFLOW_VISIBLE, OVERFLOW_VISIBLE}};
        } else if (out->display == STYLE_DISPLAY_BLOCK) {
            out->align_content = STYLE_ALIGN_CONTENT_CENTER;
        }
    }
    table_area_place(p->area, p->columns, out);
}

// table.rs:905-907
bool table_tracks_dom_children(enum layout_kind kind) {
    struct table_part_option part = table_part_of(kind);
    return part.some
           && (part.value == TABLE_PART_TABLE || part.value == TABLE_PART_GROUP
               || part.value == TABLE_PART_ROW);
}
