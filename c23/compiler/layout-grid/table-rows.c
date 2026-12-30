// layout/grid/src/table_rows.rs
#include "layout-grid.h"

static void table_rows_measure_groups(struct table_rows *self, int64_t gap);
static void table_rows_stretch_groups(struct table_rows *self, int64_t total, int64_t gap);
static void table_rows_fill_group(struct table_rows *self, size_t group, int64_t gap);

static size_t table_rows_range_len(struct size_range range) {
    return range.end > range.start ? range.end - range.start : 0;
}

static int table_rows_compare_size(size_t a, size_t b) {
    return a < b ? -1 : a > b;
}

static int table_rows_group_order(const void *a, const void *b) {
    const struct table_rows_group *x = a, *y = b;
    return table_rows_compare_size(x->rows.start, y->rows.start);
}

static int table_rows_wide_order(const void *a, const void *b) {
    const struct size_range_i64_pair *x = a, *y = b;
    int by_len = table_rows_compare_size(table_rows_range_len(x->first), table_rows_range_len(y->first));
    return by_len ? by_len : table_rows_compare_size(x->first.start, y->first.start);
}

// table_rows.rs:46-53
struct table_rows table_rows_new(size_t count, bool captions_inside) {
    struct table_rows self = {};
    self.captions_inside = captions_inside;
    self.rows = (struct table_rows_row_list){allocate(count * sizeof(struct table_rows_row)), (uint32_t)count,
                                             (uint32_t)count};
    self.heights = (struct i64_list){allocate(count * sizeof(int64_t)), (uint32_t)count, (uint32_t)count};
    return self;
}

// table_rows.rs:57-87
bool table_rows_read(struct table_rows *self, struct size_range range, const struct style_box_style *style,
                     const struct calc_table *calc, bool *out, enum unit_diagnostic *error) {
    // `set_part_sizes` makes a height a minimum.
    struct layout_unit_option height = {};
    TRY(resolve_length(style->min_size.at[1], (struct layout_unit_option){}, calc, &height, error));
    struct i64_option share = table_columns_share(style->min_size.at[1], calc);
    if (style->part.some
        && (style->part.value == BOX_PART_TABLE_HEAD || style->part.value == BOX_PART_TABLE_BODY
            || style->part.value == BOX_PART_TABLE_FOOT)) {
        PUSH(&self->groups,
             {range, style->part.value, share, height.some, height.some ? layout_unit_raw(height.value) : 0});
        *out = false;
        return true;
    }
    struct table_rows_row *row = &self->rows.at[range.start];
    row->caption |= style->part.some && style->part.value == BOX_PART_TABLE_CAPTION;
    if (table_rows_range_len(range) == 1) {
        row->sized |= height.some;
        // Option::max: None is below every share, and an equal share replaces the row's.
        if (share.some && (!row->share.some || share.value >= row->share.value))
            row->share = share;
    } else {
        row->starts_wide = true;
    }
    *out = true;
    return true;
}

// table_rows.rs:89-100
void table_rows_add(struct table_rows *self, struct size_range range, struct layout_unit height) {
    int64_t raw = layout_unit_raw(height);
    if (table_rows_range_len(range) == 1) {
        int64_t *row = &self->heights.at[range.start];
        // A caption shorter than the spacing it covers has less than no height left.
        if (self->rows.at[range.start].caption || *row < raw)
            *row = raw;
    } else {
        PUSH(&self->wide, {range, raw});
    }
}

// table_rows.rs:104-128
bool table_rows_step(struct table_rows *self, struct layout_unit gap, struct layout_unit basis,
                     struct tracks_track_list *tracks) {
    int64_t spacing = layout_unit_raw(gap);
    size_t next = 0;
    if (self->next.some) {
        next = self->next.value;
    } else {
        SORT(&self->wide, table_rows_wide_order);
        table_rows_measure_groups(self, spacing);
    }
    self->next = (struct size_option){true, next + 1};
    if (next < self->wide.count) {
        struct size_range_i64_pair wide = self->wide.at[next];
        table_rows_widen(self, wide.first, wide.second, spacing);
        return false;
    }
    for (size_t index = 0; index < self->groups.count; index++)
        table_rows_fill_group(self, index, spacing);
    table_rows_stretch_groups(self, layout_unit_raw(basis), spacing);
    for (size_t index = 0; index < self->groups.count; index++)
        table_rows_fill_group(self, index, spacing);
    for (uint32_t i = 0; i < tracks->count && i < self->heights.count; i++)
        tracks_track_set_size(&tracks->at[i], tracks_unit(self->heights.at[i]));
    return true;
}

// table_rows.rs:132-156
// Rows outside any group share one with their neighbours. A group is as high as its rows or its
// own height, without what cells over several rows need.
static void table_rows_measure_groups(struct table_rows *self, int64_t gap) {
    SORT(&self->groups, table_rows_group_order);
    size_t row = 0;
    struct table_rows_group_list loose = {};
    uint32_t count = self->groups.count;
    for (uint32_t g = 0; g <= count; g++) {
        // The last step is the empty range after the final row.
        struct size_range rows =
            g < count ? self->groups.at[g].rows : (struct size_range){self->rows.count, self->rows.count};
        size_t first = 0, loose_count = 0;
        for (size_t r = row; r < rows.start; r++) {
            if (self->rows.at[r].caption)
                continue;
            if (!loose_count)
                first = r;
            loose_count++;
        }
        if (loose_count)
            PUSH(&loose, {{first, first + loose_count}, BOX_PART_TABLE_BODY, {}, false, 0});
        row = rows.end;
    }
    EXTEND(&self->groups, loose);
    SORT(&self->groups, table_rows_group_order);
    for (uint32_t g = 0; g < self->groups.count; g++) {
        struct table_rows_group *group = &self->groups.at[g];
        int64_t content = table_rows_height(SUBLIST(self->heights, group->rows.start, group->rows.end), gap);
        group->height = group->height > content ? group->height : content;
    }
}

// The sets that `table_rows_widen` shares among, as one context.
struct table_rows_widen_sets {
    struct table_rows_row_list rows;
    struct i64_list old;
    size_t last;
};

static bool table_rows_widen_starts_wide(void *context, size_t i) {
    const struct table_rows_widen_sets *sets = context;
    return i > 0 && sets->rows.at[i].starts_wide;
}

static bool table_rows_widen_grown(void *context, size_t i) {
    const struct table_rows_widen_sets *sets = context;
    return sets->old.at[i] > 0 && (sets->rows.at[i].share.some || !sets->rows.at[i].sized);
}

static bool table_rows_widen_positive(void *context, size_t i) {
    const struct table_rows_widen_sets *sets = context;
    return sets->old.at[i] > 0;
}

static bool table_rows_widen_last(void *context, size_t i) {
    const struct table_rows_widen_sets *sets = context;
    return i == sets->last;
}

// table_rows.rs:160-177
void table_rows_widen(struct table_rows *self, struct size_range range, int64_t needed, int64_t gap) {
    struct table_rows_row_list rows = SUBLIST(self->rows, range.start, range.end);
    struct i64_list heights = SUBLIST(self->heights, range.start, range.end);
    int64_t left = needed - table_rows_height(heights, gap);
    struct i64_list old = COPY(heights);
    struct table_rows_widen_sets context = {rows, old, (size_t)rows.count - 1};
    struct index_test sets[] = {
        {.call = table_rows_widen_starts_wide, .context = &context},
        {.call = table_rows_widen_grown, .context = &context},
        {.call = table_rows_widen_positive, .context = &context},
        {.call = table_rows_widen_last, .context = &context},
    };
    table_rows_choose(&heights, left, old, (struct index_test_list){sets, 4, 4});
}

// The room and weight of each group in `table_rows_stretch_groups`, as one context.
struct table_rows_stretch_context {
    struct table_rows_group_list groups;
    int64_t total;
    bool bodies;
};

// A second head or foot is a body.
static bool table_rows_is_body(const struct table_rows_group_list *groups, size_t i) {
    switch (groups->at[i].part) {
    case BOX_PART_TABLE_HEAD:
        return i > 0;
    case BOX_PART_TABLE_FOOT:
        return i + 1 < groups->count;
    default:
        return true;
    }
}

static struct i64_option table_rows_stretch_wanted(void *context, size_t i) {
    const struct table_rows_stretch_context *c = context;
    const struct table_rows_group *group = &c->groups.at[i];
    if (!group->share.some)
        return (struct i64_option){};
    int64_t most = table_columns_part(c->total, group->share.value, TABLE_COLUMNS_WHOLE);
    int64_t room = most - group->height;
    return (struct i64_option){true, room > 0 ? room : 0};
}

static bool table_rows_stretch_shared(void *context, size_t i) {
    const struct table_rows_stretch_context *c = context;
    return table_rows_is_body(&c->groups, i) == c->bodies && !c->groups.at[i].share.some;
}

static bool table_rows_stretch_shared_unsized(void *context, size_t i) {
    const struct table_rows_stretch_context *c = context;
    return table_rows_stretch_shared(context, i) && !c->groups.at[i].sized;
}

static bool table_rows_stretch_body_level(void *context, size_t i) {
    const struct table_rows_stretch_context *c = context;
    return table_rows_is_body(&c->groups, i) == c->bodies;
}

// table_rows.rs:181-222
// Share what `total` leaves among the groups: percentage groups up to their share, then bodies
// before the head and foot, and those without a height before the rest.
static void table_rows_stretch_groups(struct table_rows *self, int64_t total, int64_t gap) {
    if (self->captions_inside) {
        for (uint32_t i = 0; i < self->rows.count && i < self->heights.count; i++)
            if (self->rows.at[i].caption)
                total -= self->heights.at[i] + gap;
    }
    struct table_rows_group_list groups = self->groups;
    struct i64_list heights = {};
    for (uint32_t i = 0; i < groups.count; i++)
        PUSH(&heights, groups.at[i].height);
    int64_t left = total - table_rows_height(heights, gap);
    if (left <= 0)
        return;
    total -= gap * (int64_t)(groups.count ? groups.count - 1 : 0);
    struct table_rows_stretch_context context = {groups, total, false};
    left = table_columns_fill(&heights, left, table_rows_stretch_wanted, &context);
    for (uint32_t i = 0; i < groups.count && !context.bodies; i++)
        context.bodies = table_rows_is_body(&groups, i);
    struct i64_list weights = {};
    for (uint32_t i = 0; i < groups.count; i++)
        PUSH(&weights, groups.at[i].share.some ? groups.at[i].share.value : heights.at[i]);
    struct index_test sets[] = {
        {.call = table_rows_stretch_shared_unsized, .context = &context},
        {.call = table_rows_stretch_shared, .context = &context},
        {.call = table_rows_stretch_body_level, .context = &context},
    };
    table_rows_choose(&heights, left, weights, (struct index_test_list){sets, 3, 3});
    for (uint32_t i = 0; i < groups.count && i < heights.count; i++)
        self->groups.at[i].height = heights.at[i];
}

// The room of each row in `table_rows_fill_group`, as one context.
struct table_rows_room_context {
    struct table_rows_row_list rows;
    struct i64_list wanted;
};

static struct i64_option table_rows_room(void *context, size_t i) {
    const struct table_rows_room_context *c = context;
    if (!c->rows.at[i].share.some)
        return (struct i64_option){};
    return (struct i64_option){true, c->wanted.at[i]};
}

// The sets that `table_rows_fill_group` shares among, as one context.
struct table_rows_fill_sets {
    struct table_rows_row_list rows;
    struct i64_list old;
};

static bool table_rows_automatic(void *context, size_t i) {
    const struct table_rows_fill_sets *sets = context;
    return !sets->rows.at[i].share.some && !sets->rows.at[i].sized;
}

static bool table_rows_automatic_grown(void *context, size_t i) {
    const struct table_rows_fill_sets *sets = context;
    return table_rows_automatic(context, i) && sets->old.at[i] > 0;
}

static bool table_rows_grown(void *context, size_t i) {
    const struct table_rows_fill_sets *sets = context;
    return sets->old.at[i] > 0;
}

static bool table_rows_any(void *context, size_t i) {
    (void)context;
    (void)i;
    return true;
}

// table_rows.rs:226-259
// Fill a group with its rows: percentage rows up to their share, then those without a height, or
// else all.
static void table_rows_fill_group(struct table_rows *self, size_t group, int64_t gap) {
    struct size_range range = self->groups.at[group].rows;
    int64_t total = self->groups.at[group].height;
    struct i64_list heights = SUBLIST(self->heights, range.start, range.end);
    struct table_rows_row_list rows = SUBLIST(self->rows, range.start, range.end);
    int64_t left = total - table_rows_height(heights, gap);
    if (left <= 0)
        return;
    int64_t free_share = TABLE_COLUMNS_WHOLE;
    struct i64_list wanted = {};
    for (uint32_t i = 0; i < rows.count; i++) {
        int64_t share = rows.at[i].share.some ? rows.at[i].share.value : 0;
        share = share < free_share ? share : free_share;
        free_share -= share;
        int64_t room = table_columns_part(total, share, TABLE_COLUMNS_WHOLE) - heights.at[i];
        PUSH(&wanted, room > 0 ? room : 0);
    }
    struct table_rows_room_context room_context = {rows, wanted};
    left = table_columns_fill(&heights, left, table_rows_room, &room_context);
    struct i64_list old = COPY(heights);
    struct table_rows_fill_sets context = {rows, old};
    struct index_test sets[] = {
        {.call = table_rows_automatic_grown, .context = &context},
        {.call = table_rows_automatic, .context = &context},
        {.call = table_rows_grown, .context = &context},
        {.call = table_rows_any, .context = &context},
    };
    table_rows_choose(&heights, left, old, (struct index_test_list){sets, 4, 4});
}

// table_rows.rs:262-264
int64_t table_rows_height(struct i64_list parts, int64_t gap) {
    int64_t sum = 0;
    for (uint32_t i = 0; i < parts.count; i++)
        sum += parts.at[i];
    return sum + gap * (int64_t)(parts.count ? parts.count - 1 : 0);
}

// The weight of each size in `table_rows_choose`, where its set has it.
struct table_rows_choose_context {
    struct index_test set;
    struct i64_list weights;
};

static struct i64_option table_rows_choose_weight(void *context, size_t i) {
    const struct table_rows_choose_context *weighted = context;
    if (!weighted->set.call(weighted->set.context, i))
        return (struct i64_option){};
    return (struct i64_option){true, weighted->weights.at[i]};
}

// table_rows.rs:267-273
void table_rows_choose(struct i64_list *sizes, int64_t amount, struct i64_list weights,
                       struct index_test_list sets) {
    if (amount <= 0)
        return;
    for (uint32_t s = 0; s < sets.count; s++) {
        struct index_test *set = &sets.at[s];
        bool any = false;
        for (uint32_t i = 0; i < sizes->count && !any; i++)
            any = set->call(set->context, i);
        if (any) {
            struct table_rows_choose_context weighted = {*set, weights};
            table_columns_grow(sizes, amount, table_rows_choose_weight, &weighted);
            return;
        }
    }
}
