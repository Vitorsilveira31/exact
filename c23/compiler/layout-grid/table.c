// layout/grid/src/table.rs
#include "layout-grid.h"

static void table_group_merge_next(struct table_group *self);

// A grid line `n + 1` for a slot `n`. A line past the largest i32 becomes i16::MAX.
static struct style_grid_line table_area_line(uint32_t n) {
    uint32_t one_based = n >= UINT32_MAX ? UINT32_MAX : n + 1;
    int32_t line = one_based <= INT32_MAX ? (int32_t)one_based : INT16_MAX;
    return (struct style_grid_line){STYLE_GRID_LINE_LINE, .line = line};
}

static struct style_grid_line table_area_span(uint32_t span) {
    return (struct style_grid_line){STYLE_GRID_LINE_SPAN, .span = span};
}

// table.rs:27-33
struct table_area table_area_whole_rows(uint32_t row, uint32_t rows) {
    return (struct table_area){.row = row, .rows = rows};
}

// table.rs:36-54
// Places a part in its table's grid of `columns`. One that covers no row is not laid out.
void table_area_place(struct table_area self, uint32_t columns, struct style_box_style *out) {
    struct style_grid_line_x2 across, down;
    if (self.columns > 0) {
        uint32_t start = self.column < MAX_TABLE_COLUMNS - 1 ? self.column : MAX_TABLE_COLUMNS - 1;
        uint32_t span = self.columns < MAX_TABLE_COLUMNS - start ? self.columns : MAX_TABLE_COLUMNS - start;
        across.at[0] = table_area_line(start);
        across.at[1] = table_area_span(span);
    } else if (columns == 0) {
        across.at[0] = table_area_line(0);
        across.at[1] = table_area_span(1);
    } else {
        across.at[0] = table_area_line(0);
        across.at[1] = (struct style_grid_line){STYLE_GRID_LINE_LINE, .line = -1};
    }
    down.at[0] = table_area_line(self.row);
    down.at[1] = table_area_span(self.rows > 1 ? self.rows : 1);
    out->grid_item.placement.at[0] = across;
    out->grid_item.placement.at[1] = down;
    if (self.rows == 0)
        out->display = STYLE_DISPLAY_NONE;
}

// table.rs:83-90
struct table_group table_group_new(uint32_t first_row, uint32_t rows) {
    return (struct table_group){.first_row = first_row, .rows = rows, .first_end = UINT32_MAX};
}

// table.rs:92-105
void table_group_start_row(struct table_group *self) {
    if (self->next.count)
        table_group_merge_next(self);
    uint32_t row = self->started;
    if (row >= self->first_end) {
        RETAIN(cell, &self->downward, cell->end_row > row);
        uint32_t first_end = UINT32_MAX;
        EACH (cell, self->downward)
            if (cell->end_row < first_end)
                first_end = cell->end_row;
        self->first_end = first_end;
    }
    self->started += 1;
    self->column = 0;
    self->cursor = 0;
}

// table.rs:108-134
// Places the row's next cell. A row span of zero reaches the end of the group.
struct table_area table_group_cell(struct table_group *self, uint32_t columns, uint32_t rows) {
    while (self->cursor < self->downward.count) {
        struct downward *cell = &self->downward.at[self->cursor];
        if (cell->start > self->column)
            break;
        if (cell->end > self->column)
            self->column = cell->end;
        self->cursor++;
    }
    uint32_t row = self->started - 1;
    uint32_t left = self->rows - row;
    uint32_t span = rows == 0 ? left : (rows < left ? rows : left);
    uint32_t start = self->column;
    self->column = columns > UINT32_MAX - start ? UINT32_MAX : start + columns;
    if (span > 1) {
        struct downward reach = {start, self->column, row + span};
        PUSH(&self->next, reach);
    }
    return (struct table_area){
        .row = self->first_row + row,
        .rows = span,
        .column = start,
        .columns = columns,
    };
}

// The order of `downward`: by start, then the wider cell first.
static int table_downward_order(const void *a, const void *b) {
    const struct downward *x = a, *y = b;
    if (x->start != y->start)
        return x->start < y->start ? -1 : 1;
    if (x->end != y->end)
        return y->end < x->end ? -1 : 1;
    return 0;
}

// table.rs:136-150
static void table_group_merge_next(struct table_group *self) {
    EACH (cell, self->next)
        if (cell->end_row < self->first_end)
            self->first_end = cell->end_row;
    EXTEND(&self->downward, self->next);
    self->next = (struct downward_list){};
    SORT(&self->downward, table_downward_order);
    // A cell that joins the one before it, with the same last row, extends it. A cell that the
    // one before covers is dropped.
    uint32_t kept = self->downward.count > 0;
    for (uint32_t i = kept; i < self->downward.count; i++) {
        struct downward *cell = &self->downward.at[i];
        struct downward *prev = &self->downward.at[kept - 1];
        bool joins = prev->end_row == cell->end_row && prev->end >= cell->start;
        if (joins)
            prev->end = prev->end > cell->end ? prev->end : cell->end;
        if (joins || (prev->end >= cell->end && prev->end_row >= cell->end_row))
            continue;
        self->downward.at[kept++] = *cell;
    }
    self->downward.count = kept;
}

// table.rs:155-162
// The cells fill their slots, so the alignment of the table's items does not apply (CSS Align 3
// §5.2, §6.2).
void table_set_table_tracks(uint32_t columns, struct f32_x2 spacing, struct style_box_style *out) {
    out->display = STYLE_DISPLAY_TABLE;
    out->gap = (struct length_value_x2){
        .at = {{LENGTH_VALUE_PX, .px = spacing.at[0]}, {LENGTH_VALUE_PX, .px = spacing.at[1]}}};
    out->align_items = STYLE_ALIGN_ITEMS_STRETCH;
    out->grid_container.justify_items = grid_alignment_default();
    uint32_t count = columns < MAX_TABLE_COLUMNS ? columns : MAX_TABLE_COLUMNS;
    struct grid_track_size auto_size = {GRID_TRACK_SIZE_AUTO};
    out->grid.columns = (struct grid_track_size_list){};
    for (uint32_t i = 0; i < count; i++)
        PUSH(&out->grid.columns, auto_size);
}

// table.rs:168-186
// A part always fills its slots and its height is a minimum (CSS 2.2 §17.5.3). A sum of a length
// and a percentage counts as `auto` (CSS Values 3 §8.1.3).
void table_set_part_sizes(enum box_part part, const struct calc_table *calc, struct style_box_style *out) {
    struct length_value_x2 *sizes[] = {&out->size, &out->min_size, &out->max_size};
    for (size_t i = 0; i < 3; i++)
        for (size_t axis = 0; axis < 2; axis++) {
            struct length_value *size = &sizes[i]->at[axis];
            if (size->kind == LENGTH_VALUE_CALC && length_value_reads_basis(*size, calc))
                *size = (struct length_value){LENGTH_VALUE_AUTO};
        }
    out->min_size.at[1] = TAKE(&out->size.at[1]);
    out->max_size.at[1] = (struct length_value){LENGTH_VALUE_AUTO};
    if (part != BOX_PART_TABLE_CELL)
        for (size_t i = 0; i < 3; i++)
            sizes[i]->at[0] = (struct length_value){LENGTH_VALUE_AUTO};
    out->part = (struct box_part_option){true, part};
    out->align_self = STYLE_ALIGN_SELF_AUTO;
    out->grid_item.align_self = grid_alignment_default();
    out->grid_item.justify_self = grid_alignment_default();
}

// table.rs:196-211
struct table_tracks *table_tracks_new(size_t axis, size_t count, const struct style_box_style *style,
                                      const struct question_kind *kind) {
    if (axis == 0) {
        bool nested = style->part.some && style->part.value == BOX_PART_NESTED_TABLE;
        bool intrinsic_unfit = kind->kind == QUESTION_KIND_INTRINSIC && !kind->intrinsic.fits_nested_table;
        bool shares = !nested || !intrinsic_unfit;
        return BOX(((struct table_tracks){.kind = TABLE_TRACKS_COLUMNS,
                                          .columns = table_columns_new(count, shares)}));
    }
    // The caption is outside an authored height, and inside the size a parent
    // gives the table (CSS Tables 3 §2.1).
    bool inside = false;
    if (kind->kind != QUESTION_KIND_INTRINSIC) {
        const struct constraint_space *space =
            kind->kind == QUESTION_KIND_LAYOUT ? &kind->layout : &kind->measure;
        inside = space->fixed.at[1].some;
    }
    return BOX(((struct table_tracks){.kind = TABLE_TRACKS_ROWS, .rows = table_rows_new(count, inside)}));
}

// table.rs:214-219
bool table_tracks_step(struct table_tracks *self, const struct track_fit *fit,
                       struct tracks_track_list *tracks) {
    if (self->kind == TABLE_TRACKS_COLUMNS)
        return table_columns_step(&self->columns, fit->gap, fit->basis, fit->min_content, tracks);
    return table_rows_step(&self->rows, fit->gap, fit->basis.some ? fit->basis.value : fit->min, tracks);
}

// table.rs:225-235
// A top caption covers the table's inline edges and the spacing before the next row.
struct layout_unit grid_frame_caption_extra(const struct grid_frame *self, struct placement_item item,
                                            size_t axis) {
    if (axis == 0)
        return self->geometry.value.edges.at[0];
    const struct axis_sizing *rows = &self->axes.at[1].value;
    if (grid_frame_range(self, item, 1).end < axis_sizing_count(rows))
        return axis_sizing_gap(rows);
    return LAYOUT_UNIT_ZERO;
}

// table.rs:239-273
// Returns whether the item's height still counts towards a table's rows.
bool grid_frame_read_table_item(struct grid_frame *self, const struct step_context *ctx, size_t axis,
                                struct placement_item item, struct contribution contribution, bool *out,
                                enum unit_diagnostic *error) {
    struct size_range range = grid_frame_range(self, item, axis);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item.node);
    const struct style_box_style *container = ctx->tree->style(ctx->tree->self, ctx->node);
    bool sized = !length_value_is_auto(container->size.at[1]) && self->geometry.value.basis.at[1].some;
    struct table_tracks *table = self->axes.at[axis].value.table;
    if (!table) {
        *out = true;
        return true;
    }
    if (table->kind == TABLE_TRACKS_ROWS) {
        struct table_rows *rows = &table->rows;
        if (sized && style->part.some && style->part.value == BOX_PART_TABLE_CELL)
            node_key_layout_unit_map_put(&rows->contents, item.node, contribution.min_content);
        return table_rows_read(rows, range, style, calc, out, error);
    }
    struct table_columns *columns = &table->columns;
    if (!style->part.some || style->part.value == BOX_PART_TABLE_CELL) {
        struct min_max_sizes content = {contribution.min_content, contribution.max_content};
        struct layout_unit_x2 edges;
        if (!resolve_box_edges(style, (struct layout_unit_option){}, calc, &edges, error))
            return false;
        struct cell_widths widths;
        if (!cell_widths_new(style, content, edges.at[0], calc, &widths, error))
            return false;
        table_columns_cell(columns, range, widths);
    } else {
        table_columns_caption(columns, contribution.min_content);
    }
    *out = false;
    return true;
}

// table.rs:277-282
// Whether the table's own height makes a cell higher than its contents.
bool grid_frame_table_grows_cell(const struct grid_frame *self, struct node_key cell,
                                 struct layout_unit height) {
    const struct table_tracks *table = self->axes.at[1].value.table;
    if (!table || table->kind != TABLE_TRACKS_ROWS)
        return false;
    const struct layout_unit *contents = node_key_layout_unit_map_get(table->rows.contents, cell);
    return contents && layout_unit_compare(*contents, height) < 0;
}
