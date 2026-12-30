// layout/api/src/style.rs
#include "layout.h"

static bool length_value_calc_reads_basis(struct calc_id id, const struct calc_table *calc);

static const struct length_value LENGTH_AUTO = {.kind = LENGTH_VALUE_AUTO};
static const struct length_value LENGTH_ZERO_PX = {.kind = LENGTH_VALUE_PX, .px = 0.0f};

// The shift of a preferred keyword in `flex_item_keywords`: `[0, 2][axis]`.
static uint8_t flex_item_preferred_shift(size_t axis) {
    if (axis >= 2)
        panic(format("index out of bounds: the len is 2 but the index is {}", axis));
    return axis ? 2 : 0;
}

// style.rs:60-62
bool style_flex_direction_is_column(enum style_flex_direction self) {
    return self == STYLE_FLEX_DIRECTION_COLUMN || self == STYLE_FLEX_DIRECTION_COLUMN_REVERSE;
}

// style.rs:64-66
bool style_flex_direction_is_reverse(enum style_flex_direction self) {
    return self == STYLE_FLEX_DIRECTION_ROW_REVERSE || self == STYLE_FLEX_DIRECTION_COLUMN_REVERSE;
}

// style.rs:70-72
bool style_flex_wrap_is_balanced(enum style_flex_wrap self) {
    return self == STYLE_FLEX_WRAP_BALANCE || self == STYLE_FLEX_WRAP_BALANCE_REVERSE;
}

// style.rs:74-76
bool style_flex_wrap_is_reverse(enum style_flex_wrap self) {
    return self == STYLE_FLEX_WRAP_WRAP_REVERSE || self == STYLE_FLEX_WRAP_BALANCE_REVERSE;
}

// style.rs:82-89
enum solver style_display_child_solver(enum style_display self) {
    if (self == STYLE_DISPLAY_FLEX || self == STYLE_DISPLAY_INLINE_FLEX)
        return SOLVER_FLEX;
    if (style_display_is_grid_like(self))
        return SOLVER_GRID;
    if (self == STYLE_DISPLAY_TABLE)
        return SOLVER_TABLE;
    return SOLVER_BLOCK;
}

// style.rs:93-95
bool style_display_is_grid_lanes(enum style_display self) {
    return self == STYLE_DISPLAY_GRID_LANES || self == STYLE_DISPLAY_INLINE_GRID_LANES;
}

// style.rs:98-103
bool style_display_is_grid_like(enum style_display self) {
    return self == STYLE_DISPLAY_GRID || self == STYLE_DISPLAY_INLINE_GRID || self == STYLE_DISPLAY_GRID_LANES
           || self == STYLE_DISPLAY_INLINE_GRID_LANES;
}

// style.rs:105-107
bool style_display_is_flex_or_grid(enum style_display self) {
    enum solver solver = style_display_child_solver(self);
    return solver == SOLVER_FLEX || solver == SOLVER_GRID;
}

// style.rs:124-126
bool length_value_is_auto(struct length_value self) {
    return self.kind == LENGTH_VALUE_AUTO;
}

// style.rs:127-133
bool length_value_has_nan(struct length_value self, const struct calc_table *calc) {
    switch (self.kind) {
    case LENGTH_VALUE_PX:
        return isnan(self.px);
    case LENGTH_VALUE_PERCENT:
        return isnan(self.percent);
    case LENGTH_VALUE_CALC:
        return calc_expression_has_nan(calc_table_get(calc, self.calc));
    default:
        return false;
    }
}

// style.rs:134-136
bool length_value_is_percentage(struct length_value self) {
    return self.kind == LENGTH_VALUE_PERCENT || self.kind == LENGTH_VALUE_AUTHORED_PERCENT;
}

// style.rs:138-148
struct calc_expression_option length_value_sum(struct length_value self, const struct calc_table *calc) {
    struct calc_expression sum = {};
    switch (self.kind) {
    case LENGTH_VALUE_AUTO:
    case LENGTH_VALUE_KEYWORD:
        return (struct calc_expression_option){};
    case LENGTH_VALUE_PX:
        sum.px = (double)self.px;
        break;
    case LENGTH_VALUE_PERCENT:
        sum.fraction = (double)self.percent;
        break;
    case LENGTH_VALUE_AUTHORED_PERCENT:
        sum.percent = self.authored_percent;
        break;
    case LENGTH_VALUE_CALC:
        sum = calc_table_get(calc, self.calc);
        break;
    }
    return (struct calc_expression_option){true, sum};
}

// style.rs:151-153
bool length_value_is_zero_px(struct length_value self) {
    return self.kind == LENGTH_VALUE_PX && (float_bits(self.px) & 0x7fffffffu) == 0;
}

// style.rs:156-161
bool length_value_is_nonneg_finite_px(struct length_value self) {
    if (self.kind != LENGTH_VALUE_PX)
        return false;
    uint32_t bits = float_bits(self.px);
    return (bits & 0x7fffffffu) == 0 || bits < 0x7f800000u;
}

// style.rs:164-166
bool length_value_is_non_basis(struct length_value self) {
    return self.kind == LENGTH_VALUE_AUTO || self.kind == LENGTH_VALUE_PX
           || self.kind == LENGTH_VALUE_KEYWORD;
}

// style.rs:169-171
bool length_value_is_intrinsic_keyword(struct length_value self) {
    return self.kind == LENGTH_VALUE_KEYWORD && size_keyword_is_intrinsic(self.keyword);
}

// style.rs:174-179
struct size_keyword_option length_value_intrinsic_keyword(struct length_value self) {
    if (length_value_is_intrinsic_keyword(self))
        return (struct size_keyword_option){true, self.keyword};
    return (struct size_keyword_option){};
}

// style.rs:182-184
bool length_value_is_stretch(struct length_value self) {
    return self.kind == LENGTH_VALUE_KEYWORD && self.keyword == SIZE_KEYWORD_STRETCH;
}

// style.rs:187-189
bool length_value_is_auto_or_intrinsic(struct length_value self) {
    return length_value_is_auto(self) || length_value_is_intrinsic_keyword(self);
}

// style.rs:192-198
bool length_value_reads_basis(struct length_value self, const struct calc_table *calc) {
    switch (self.kind) {
    case LENGTH_VALUE_PERCENT:
    case LENGTH_VALUE_AUTHORED_PERCENT:
        return true;
    case LENGTH_VALUE_CALC:
        return length_value_calc_reads_basis(self.calc, calc);
    default:
        return false;
    }
}

// style.rs:200-202
static bool length_value_calc_reads_basis(struct calc_id id, const struct calc_table *calc) {
    return calc_expression_reads_basis(calc_table_get(calc, id));
}

// style.rs:205-213
bool length_value_is_percentage_in(struct length_value self, const struct calc_table *calc) {
    if (self.kind != LENGTH_VALUE_CALC)
        return length_value_is_percentage(self);
    struct calc_expression e = calc_table_get(calc, self.calc);
    return e.px == 0. && calc_expression_reads_basis(e);
}

// style.rs:239-244
struct calc_expression calc_expression_pixels(double px) {
    return (struct calc_expression){.px = px};
}

// style.rs:247-251
double calc_expression_at(struct calc_expression self, struct layout_unit basis) {
    double raw = self.px * 64. + self.fraction * (double)layout_unit_raw(basis)
                 + authored_percentage_raw_units(self.percent, basis);
    return raw / 64.;
}

// style.rs:252-256
bool calc_expression_reads_basis(struct calc_expression self) {
    return self.fraction != 0. || !authored_percentage_equal(self.percent, (struct authored_percentage){});
}

// style.rs:257-259
bool calc_expression_has_nan(struct calc_expression self) {
    return isnan(self.px) || isnan(self.fraction);
}

// style.rs:276-278
bool calc_table_can_release(const struct calc_table *self, const struct style_box_style *style) {
    return self->owners && self->owners->is_named_by(self->owners->self, style);
}

// style.rs:282-289
struct calc_id calc_table_insert(struct calc_table *self, struct calc_expression expression) {
    if (isinf(expression.fraction))
        expression.px = NAN;
    struct calc_id id = calc_table_next_id(self);
    PUSH(&self->expressions, expression);
    return id;
}

// style.rs:290-292
struct calc_id calc_table_next_id(const struct calc_table *self) {
    return (struct calc_id){(uint32_t)self->expressions.count};
}

// style.rs:293-295
struct calc_expression calc_table_get(const struct calc_table *self, struct calc_id id) {
    if (id.value >= self->expressions.count)
        panic(format("index out of bounds: the len is {} but the index is {}",
                     (size_t)self->expressions.count, (size_t)id.value));
    return self->expressions.at[id.value];
}

// style.rs:365-367
struct grid_alignment grid_alignment_default(void) {
    return (struct grid_alignment){.kind = GRID_ALIGNMENT_STANDARD, .standard = STYLE_ALIGN_SELF_AUTO};
}

// style.rs:427-434
struct intrinsic_size_keyword_option flex_item_keywords_get(struct flex_item_keywords self, uint8_t shift) {
    switch ((self.value >> shift) & 3) {
    case 1:
        return (struct intrinsic_size_keyword_option){true, INTRINSIC_SIZE_KEYWORD_MIN_CONTENT};
    case 2:
        return (struct intrinsic_size_keyword_option){true, INTRINSIC_SIZE_KEYWORD_MAX_CONTENT};
    case 3:
        return (struct intrinsic_size_keyword_option){true, INTRINSIC_SIZE_KEYWORD_FIT_CONTENT};
    default:
        return (struct intrinsic_size_keyword_option){};
    }
}

// style.rs:435-437
void flex_item_keywords_set(struct flex_item_keywords *self, uint8_t shift,
                            struct intrinsic_size_keyword_option value) {
    uint8_t bits = value.some ? value.value : 0;
    self->value = (uint8_t)((self->value & ~(3u << shift)) | (bits << shift));
}

// style.rs:438-440
struct intrinsic_size_keyword_option flex_item_keywords_preferred(struct flex_item_keywords self,
                                                                  size_t axis) {
    return flex_item_keywords_get(self, flex_item_preferred_shift(axis));
}

// style.rs:441-443
void flex_item_keywords_set_preferred(struct flex_item_keywords *self, size_t axis,
                                      struct intrinsic_size_keyword_option value) {
    flex_item_keywords_set(self, flex_item_preferred_shift(axis), value);
}

// style.rs:444-446
struct intrinsic_size_keyword_option flex_item_keywords_basis(struct flex_item_keywords self) {
    return flex_item_keywords_get(self, 4);
}

// style.rs:447-449
void flex_item_keywords_set_basis(struct flex_item_keywords *self,
                                  struct intrinsic_size_keyword_option value) {
    flex_item_keywords_set(self, 4, value);
}

// style.rs:556-601
struct style_box_style style_box_style_default(void) {
    return (struct style_box_style){
        .display = STYLE_DISPLAY_INLINE,
        .writing = {},
        .text_orientation = TEXT_ORIENTATION_MIXED,
        .box_sizing = STYLE_BOX_SIZING_CONTENT_BOX,
        .leaf_sizing = {},
        .position = STYLE_POSITION_STATIC,
        .contains_fixed = false,
        .hypothetical_inline = false,
        .part = {},
        .size = {.at = {LENGTH_AUTO, LENGTH_AUTO}},
        .min_size = {.at = {LENGTH_AUTO, LENGTH_AUTO}},
        .max_size = {.at = {LENGTH_AUTO, LENGTH_AUTO}},
        .margin = {.at = {LENGTH_ZERO_PX, LENGTH_ZERO_PX, LENGTH_ZERO_PX, LENGTH_ZERO_PX}},
        .trimmed_margins = {},
        .padding = {.at = {LENGTH_ZERO_PX, LENGTH_ZERO_PX, LENGTH_ZERO_PX, LENGTH_ZERO_PX}},
        .border = {},
        .inset = {.at = {LENGTH_AUTO, LENGTH_AUTO, LENGTH_AUTO, LENGTH_AUTO}},
        .float_ = FLOAT_SIDE_NONE,
        .clear = CLEAR_SIDE_NONE,
        .overflow = {.at = {OVERFLOW_VISIBLE, OVERFLOW_VISIBLE}},
        .scrollbar_gutter = {},
        .flex_direction = STYLE_FLEX_DIRECTION_ROW,
        .flex_wrap = STYLE_FLEX_WRAP_NOWRAP,
        .flex_grow = 0.0f,
        .flex_shrink = 1.0f,
        .flex_basis = LENGTH_AUTO,
        .flex_outset = nullptr,
        .flex_item_keywords = {},
        .justify_content = STYLE_JUSTIFY_CONTENT_NORMAL,
        .align_items = STYLE_ALIGN_ITEMS_NORMAL,
        .align_self = STYLE_ALIGN_SELF_AUTO,
        .align_content = STYLE_ALIGN_CONTENT_NORMAL,
        .gap = {.at = {LENGTH_ZERO_PX, LENGTH_ZERO_PX}},
        .block = nullptr,
        .order = 0,
        .aspect_ratio = {},
        .grid = {},
        .grid_container = grid_container_style_default(),
        .grid_item = grid_item_style_default(),
        .absolute_clearance = {},
        .inset_credit = 0,
        .resolved_deps = {},
    };
}

// style.rs:628-637
const struct column_style COLUMN_STYLE_INITIAL = {
    .count = {},
    .width = {},
    .gap = {.kind = LENGTH_VALUE_AUTO},
    .fill = STYLE_COLUMN_FILL_BALANCE,
    .spans_all = false,
    .avoid_inside = false,
    .breaks = {.at = {COLUMN_BREAK_AUTO, COLUMN_BREAK_AUTO}},
    .clone_decorations = false,
};

// style.rs:649-655
void style_box_style_set_vertical_text(struct style_box_style *self) {
    self->writing.mode = TYPES_WRITING_MODE_VERTICAL_RL;
    SWAP(&self->size.at[0], &self->size.at[1]);
    SWAP(&self->min_size.at[0], &self->min_size.at[1]);
    SWAP(&self->max_size.at[0], &self->max_size.at[1]);
    SWAP(&self->overflow.at[0], &self->overflow.at[1]);
}

// style.rs:660-662
struct size_containment_option style_box_style_size_containment(const struct style_box_style *self) {
    if (!self->block)
        return (struct size_containment_option){};
    return self->block->size_containment;
}

// style.rs:670-674
const struct column_style *style_box_style_column_style(const struct style_box_style *self) {
    return self->block ? &self->block->columns : &COLUMN_STYLE_INITIAL;
}

// style.rs:679-688
bool style_box_style_establishes_columns(const struct style_box_style *self) {
    return self->block && (self->block->columns.count.some || self->block->columns.width.some)
           && (self->display == STYLE_DISPLAY_BLOCK || self->display == STYLE_DISPLAY_FLOW_ROOT
               || self->display == STYLE_DISPLAY_INLINE_BLOCK)
           && !leaf_sizing_is_replaced(self->leaf_sizing);
}

// style.rs:693-697
bool style_box_style_has_cell_height(const struct style_box_style *self, const struct calc_table *calc) {
    return self->part.some && self->part.value == BOX_PART_TABLE_CELL
           && !length_value_is_auto(self->min_size.at[1])
           && !length_value_reads_basis(self->min_size.at[1], calc);
}

// style.rs:698-704
enum style_box_sizing style_box_style_ratio_box_sizing(const struct style_box_style *self) {
    if (self->aspect_ratio.some && self->aspect_ratio.value.content_box)
        return STYLE_BOX_SIZING_CONTENT_BOX;
    return self->box_sizing;
}
