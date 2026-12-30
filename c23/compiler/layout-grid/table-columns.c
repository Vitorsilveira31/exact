// layout/grid/src/table_columns.rs
#include "layout-grid.h"

enum : int64_t { TABLE_COLUMNS_UNBOUNDED = 64000000 };

static int64_t min_i64(int64_t a, int64_t b) {
    return b < a ? b : a;
}

static int64_t max_i64(int64_t a, int64_t b) {
    return b < a ? a : b;
}

static size_t range_len(struct size_range range) {
    return range.end > range.start ? range.end - range.start : 0;
}

// Wide cells by span, the narrowest first, then by start.
static int wide_order(const void *a, const void *b) {
    const struct size_range_cell_widths_pair *x = a, *y = b;
    size_t x_len = range_len(x->first), y_len = range_len(y->first);
    if (x_len != y_len)
        return x_len < y_len ? -1 : 1;
    if (x->first.start != y->first.start)
        return x->first.start < y->first.start ? -1 : 1;
    return 0;
}

static bool column_free(const struct table_columns_column *column) {
    return column->starts && !column->share.some;
}

static bool fit_is(struct table_columns_column_list columns, enum table_columns_class kind, size_t i) {
    return columns.at[i].starts && table_columns_column_class(&columns.at[i]) == kind;
}

static bool fit_has(struct table_columns_column_list columns, enum table_columns_class kind) {
    for (size_t i = 0; i < columns.count; i++)
        if (fit_is(columns, kind, i))
            return true;
    return false;
}

struct fit_class {
    struct table_columns_column_list columns;
    int64_t width;
    enum table_columns_class kind;
};

static struct i64_option fit_room(void *context, size_t i) {
    const struct fit_class *fit = context;
    if (!fit_is(fit->columns, fit->kind, i))
        return (struct i64_option){};
    const struct table_columns_column *column = &fit->columns.at[i];
    int64_t most = column->share.some
                       ? table_columns_part(fit->width, column->share.value, TABLE_COLUMNS_WHOLE)
                       : column->max;
    return (struct i64_option){true, max_i64(most - column->min, 0)};
}

static struct i64_option fit_weight(void *context, size_t i) {
    const struct fit_class *fit = context;
    if (!fit_is(fit->columns, fit->kind, i))
        return (struct i64_option){};
    const struct table_columns_column *column = &fit->columns.at[i];
    return (struct i64_option){true, column->share.some ? column->share.value : column->max};
}

// table_columns.rs:28-47
bool cell_widths_new(const struct style_box_style *style, struct min_max_sizes content,
                     struct layout_unit edges, const struct calc_table *calc, struct cell_widths *out,
                     enum unit_diagnostic *error) {
    struct layout_unit_option resolved;
    if (!resolve_length(style->size.at[0], (struct layout_unit_option){}, calc, &resolved, error))
        return false;
    struct layout_unit_option size = {};
    if (resolved.some)
        size = (struct layout_unit_option){
            true, style_box_style_specified_border_size(style, resolved.value, 0, edges)};
    if (!resolve_minimum(style->min_size.at[0], (struct layout_unit_option){}, calc, &resolved, error))
        return false;
    struct layout_unit least = edges;
    if (resolved.some)
        least = style_box_style_specified_border_size(style, resolved.value, 0, edges);
    if (!resolve_length(style->max_size.at[0], (struct layout_unit_option){}, calc, &resolved, error))
        return false;
    struct layout_unit cap = LAYOUT_UNIT_MAX;
    if (resolved.some)
        cap = style_box_style_specified_border_size(style, resolved.value, 0, edges);
    struct layout_unit min =
        MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, content.min_content, cap), least);
    struct layout_unit base = size.some ? size.value : content.max_content;
    struct layout_unit max = MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, base, cap), min);
    struct i64_option most_share = table_columns_share(style->max_size.at[0], calc);
    int64_t most = most_share.some ? most_share.value : TABLE_COLUMNS_WHOLE;
    struct i64_option share = table_columns_share(style->size.at[0], calc);
    if (share.some)
        share.value = min_i64(share.value, most);
    *out = (struct cell_widths){
        .min = layout_unit_raw(min),
        .max = layout_unit_raw(max),
        .share = share,
        .sized = size.some,
    };
    return true;
}

// table_columns.rs:51-55
struct i64_option table_columns_share(struct length_value size, const struct calc_table *calc) {
    if (!length_value_is_percentage(size))
        return (struct i64_option){};
    struct calc_expression_option sum = length_value_sum(size, calc);
    if (!sum.some)
        return (struct i64_option){};
    double fraction = authored_percentage_fraction(sum.value.percent) + sum.value.fraction;
    double clamped = fraction < 0 ? 0 : fraction > 1 ? 1 : fraction;
    double scaled = clamped * TABLE_COLUMNS_WHOLE + 0.5;
    return (struct i64_option){true, isnan(scaled) ? 0 : (int64_t)scaled};
}

// table_columns.rs:75-81
enum table_columns_class table_columns_column_class(const struct table_columns_column *self) {
    if (self->share.some)
        return TABLE_COLUMNS_CLASS_PERCENTAGE;
    if (self->sized)
        return TABLE_COLUMNS_CLASS_SIZED;
    return TABLE_COLUMNS_CLASS_AUTOMATIC;
}

// table_columns.rs:98-104
struct table_columns table_columns_new(size_t count, bool shares) {
    struct table_columns table = {.shares = shares};
    for (size_t i = 0; i < count; i++)
        PUSH(&table.columns, {});
    return table;
}

// table_columns.rs:106-112
void table_columns_caption(struct table_columns *self, struct layout_unit min) {
    // A caption alone spans one implicit track. No cell starts it.
    if (self->columns.count == 1)
        self->columns.at[0].starts = true;
    self->floor = MAX_OF(layout_unit_compare, self->floor, min);
}

// table_columns.rs:114-131
void table_columns_cell(struct table_columns *self, struct size_range range, struct cell_widths cell) {
    if (range.start >= self->columns.count)
        panic(format("index out of bounds: the len is {} but the index is {}", self->columns.count,
                     range.start));
    struct table_columns_column *column = &self->columns.at[range.start];
    column->starts = true;
    if (range_len(range) > 1) {
        PUSH(&self->wide, {range, cell});
        return;
    }
    column->min = max_i64(column->min, cell.min);
    // A sized cell speaks for its column over the cells that are not.
    if (cell.sized && !column->sized)
        column->max = cell.max;
    else if (cell.sized == column->sized)
        column->max = max_i64(column->max, cell.max);
    column->sized |= cell.sized;
    column->max = max_i64(column->max, column->min);
    column->share = MAX_OF(i64_option_compare, column->share, cell.share);
}

// table_columns.rs:135-174
bool table_columns_step(struct table_columns *self, struct layout_unit gap, struct layout_unit_option basis,
                        bool min_content, struct tracks_track_list *tracks) {
    const int64_t gap64 = layout_unit_raw(gap);
    if (!self->next.some) {
        SORT(&self->wide, wide_order);
        self->next = (struct size_option){true, 0};
    }
    size_t next = self->next.value;
    self->next = (struct size_option){true, next + 1};
    if (next < self->wide.count) {
        const struct size_range_cell_widths_pair *wide = &self->wide.at[next];
        if (wide->first.end > self->columns.count)
            panic(format("range end index {} out of range for slice of length {}", wide->first.end,
                         self->columns.count));
        struct table_columns_column_list spanned = SUBLIST(self->columns, wide->first.start, wide->first.end);
        table_columns_spread(&spanned, &wide->second, gap64);
        return false;
    }
    int64_t left = TABLE_COLUMNS_WHOLE;
    EACH (column, self->columns) {
        if (column->share.some) {
            column->share.value = min_i64(column->share.value, left);
            left -= column->share.value;
        }
    }
    int64_t gaps = table_columns_gaps(self->columns, gap64);
    int64_t least = 0;
    EACH (column, self->columns)
        least += column->min;
    int64_t width;
    if (basis.some) {
        width = layout_unit_raw(basis.value) - gaps;
    } else if (min_content) {
        width = 0;
    } else if (self->shares) {
        width = table_columns_preferred(self->columns);
    } else {
        width = 0;
        EACH (column, self->columns)
            width += column->max;
    }
    width = max_i64(max_i64(width, least), layout_unit_raw(self->floor) - gaps);
    struct i64_list widths = table_columns_fit(self->columns, width, true);
    for (uint32_t i = 0; i < tracks->count && i < self->columns.count && i < widths.count; i++) {
        struct layout_unit size = layout_sum_saturate_to_unit(layout_sum_from_raw(widths.at[i]));
        tracks_track_set_size(&tracks->at[i], size);
        tracks->at[i].collapsed = !self->columns.at[i].starts;
    }
    return true;
}

// table_columns.rs:177-180
int64_t table_columns_gaps(struct table_columns_column_list columns, int64_t gap) {
    int64_t count = 0;
    EACH (column, columns)
        count += column->starts;
    return gap * (count > 0 ? count - 1 : 0);
}

// table_columns.rs:183-215
void table_columns_spread(struct table_columns_column_list *columns, const struct cell_widths *cell,
                          int64_t gap) {
    int64_t gaps = table_columns_gaps(*columns, gap);
    if (cell->share.some) {
        int64_t left = cell->share.value;
        EACH (column, *columns) {
            if (column->share.some)
                left -= column->share.value;
        }
        int64_t total = 0, count = 0;
        EACH (column, *columns) {
            if (column_free(column)) {
                total += column->max;
                count++;
            }
        }
        EACH (column, *columns) {
            if (left > 0 && column_free(column))
                column->share = (struct i64_option){
                    true, total > 0 ? table_columns_part(left, column->max, total) : left / count};
        }
    }
    struct i64_list least = table_columns_fit(*columns, cell->min - gaps, true);
    for (uint32_t i = 0; i < columns->count && i < least.count; i++)
        columns->at[i].min = max_i64(columns->at[i].min, least.at[i]);
    // Only a cell with a width can prefer more of columns that all have one.
    bool fixed = true;
    EACH (column, *columns) {
        if (column->starts && table_columns_column_class(column) != TABLE_COLUMNS_CLASS_SIZED)
            fixed = false;
    }
    if (cell->sized || !fixed) {
        struct i64_list most = table_columns_fit(*columns, cell->max - gaps, cell->sized);
        for (uint32_t i = 0; i < columns->count && i < most.count; i++)
            columns->at[i].max = max_i64(columns->at[i].max, most.at[i]);
    }
    EACH (column, *columns)
        column->max = max_i64(column->max, column->min);
}

// table_columns.rs:217-219
int64_t table_columns_part(int64_t amount, int64_t weight, int64_t total) {
    return (int64_t)((__int128)amount * weight / total);
}

// table_columns.rs:223-241
int64_t table_columns_preferred(struct table_columns_column_list columns) {
    int64_t shares = 0;
    EACH (column, columns) {
        if (column->share.some)
            shares += column->share.value;
    }
    int64_t widest = 0, rest = 0;
    EACH (column, columns) {
        if (column->share.some && column->share.value > 0)
            widest =
                max_i64(widest, table_columns_part(column->max, TABLE_COLUMNS_WHOLE, column->share.value));
        else
            rest += column->max;
    }
    if (shares > 0 && rest > 0)
        rest = shares < TABLE_COLUMNS_WHOLE
                   ? table_columns_part(rest, TABLE_COLUMNS_WHOLE, TABLE_COLUMNS_WHOLE - shares)
                   : TABLE_COLUMNS_UNBOUNDED;
    int64_t max = 0;
    EACH (column, columns)
        max += column->max;
    return max_i64(max_i64(widest, rest), max);
}

// table_columns.rs:247-275
struct i64_list table_columns_fit(struct table_columns_column_list columns, int64_t width, bool widen_sized) {
    struct i64_list widths = {};
    int64_t sum = 0;
    EACH (column, columns) {
        PUSH(&widths, column->min);
        sum += column->min;
    }
    int64_t left = width - sum;
    static const enum table_columns_class order[] = {
        TABLE_COLUMNS_CLASS_PERCENTAGE,
        TABLE_COLUMNS_CLASS_SIZED,
        TABLE_COLUMNS_CLASS_AUTOMATIC,
    };
    for (size_t k = 0; k < sizeof order / sizeof order[0]; k++) {
        if (left <= 0)
            return widths;
        struct fit_class fit = {columns, width, order[k]};
        left = table_columns_fill(&widths, left, fit_room, &fit);
    }
    if (left > 0) {
        enum table_columns_class kind;
        if (fit_has(columns, TABLE_COLUMNS_CLASS_AUTOMATIC))
            kind = TABLE_COLUMNS_CLASS_AUTOMATIC;
        else if (fit_has(columns, TABLE_COLUMNS_CLASS_SIZED)
                 && (widen_sized || !fit_has(columns, TABLE_COLUMNS_CLASS_PERCENTAGE)))
            kind = TABLE_COLUMNS_CLASS_SIZED;
        else
            kind = TABLE_COLUMNS_CLASS_PERCENTAGE;
        struct fit_class fit = {columns, width, kind};
        table_columns_grow(&widths, left, fit_weight, &fit);
    }
    return widths;
}

// table_columns.rs:279-283
int64_t table_columns_fill(struct i64_list *sizes, int64_t amount,
                           struct i64_option (*room)(void *context, size_t), void *context) {
    int64_t total = 0;
    for (size_t i = 0; i < sizes->count; i++) {
        struct i64_option share = room(context, i);
        if (share.some)
            total += share.value;
    }
    table_columns_grow(sizes, min_i64(amount, total), room, context);
    return amount - total;
}

// table_columns.rs:287-306
void table_columns_grow(struct i64_list *sizes, int64_t amount,
                        struct i64_option (*weight)(void *context, size_t), void *context) {
    size_t count = 0;
    int64_t total = 0;
    for (size_t i = 0; i < sizes->count; i++) {
        struct i64_option w = weight(context, i);
        if (w.some) {
            count++;
            total += w.value;
        }
    }
    int64_t left = amount;
    size_t seen = 0;
    for (size_t index = 0; index < sizes->count; index++) {
        struct i64_option w = weight(context, index);
        if (!w.some)
            continue;
        seen++;
        int64_t increase = seen == count ? left
                           : total != 0  ? table_columns_part(amount, w.value, total)
                                         : amount / (int64_t)count;
        sizes->at[index] += increase;
        left -= increase;
    }
}
