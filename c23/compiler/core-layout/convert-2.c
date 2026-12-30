// engine/core-layout/src/convert.rs
#include "core-layout.h"

static const enum style_flex_wrap FLEX_WRAP_1[] = {STYLE_FLEX_WRAP_NOWRAP, STYLE_FLEX_WRAP_WRAP,
                                                   STYLE_FLEX_WRAP_WRAP_REVERSE};
static const struct style_flex_wrap_list FLEX_WRAP = {(void *)FLEX_WRAP_1, 3, 0};
static const struct size_keyword_intrinsic_size_keyword_pair INTRINSIC_1[] = {
    {SIZE_KEYWORD_MIN_CONTENT, INTRINSIC_SIZE_KEYWORD_MIN_CONTENT},
    {SIZE_KEYWORD_MAX_CONTENT, INTRINSIC_SIZE_KEYWORD_MAX_CONTENT},
    {SIZE_KEYWORD_FIT_CONTENT, INTRINSIC_SIZE_KEYWORD_FIT_CONTENT},
};
static const struct size_keyword_intrinsic_size_keyword_pair_list INTRINSIC = {(void *)INTRINSIC_1, 3, 0};
static const enum style_align_self SELF_ALIGNMENT_1[] = {
    STYLE_ALIGN_SELF_AUTO,     STYLE_ALIGN_SELF_NORMAL,  STYLE_ALIGN_SELF_START,
    STYLE_ALIGN_SELF_END,      STYLE_ALIGN_SELF_CENTER,  STYLE_ALIGN_SELF_FLEX_START,
    STYLE_ALIGN_SELF_FLEX_END, STYLE_ALIGN_SELF_STRETCH, STYLE_ALIGN_SELF_BASELINE,
};
static const struct style_align_self_list SELF_ALIGNMENT = {(void *)SELF_ALIGNMENT_1, 9, 0};

// A table index must name an entry, or the style is malformed.
static bool convert_in_table(uint32_t count, uint16_t index, struct core_fault *error) {
    if (index < count)
        return true;
    *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
    return false;
}

static bool convert_zero_length(struct value_style_value value) {
    return value.kind == VALUE_STYLE_VALUE_LENGTH && value.length == 0;
}

// Margins of a box at the start of the inline axis: the host's grouped length reads one edge of the group.
static int32_t convert_mounted_0(void *context, struct i32_x3 m) {
    (void)context;
    return m.at[0];
}

static int32_t convert_mounted_1(void *context, struct i32_x3 m) {
    (void)context;
    return m.at[1];
}

static int32_t convert_mounted_2(void *context, struct i32_x3 m) {
    (void)context;
    return m.at[2];
}

// One side of the border: the uniform border plus the side's own width, in layout units.
static bool convert_border_side(int32_t uniform, float side, struct layout_unit *out,
                                struct core_fault *error) {
    int32_t units = 0;
    if (!points_point_units(side, &units, error))
        return false;
    int64_t sum = (int64_t)uniform + units;
    if (sum < INT32_MIN || sum > INT32_MAX) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    *out = layout_unit_from_raw((int32_t)sum);
    return true;
}

// convert.rs:168-185
static bool convert_border(const struct computed_style *style, struct layout_sides *out,
                           struct core_fault *error) {
    struct i32_option uniform_length = {};
    if (!value_style_value_length(style->border, 0, &uniform_length, error))
        return false;
    int32_t uniform_border = uniform_length.some ? uniform_length.value : 0;
    if (uniform_border < 0)
        uniform_border = 0;
    struct f32_x4 sides = computed_style_layout_border(style);
    if (uniform_border == 0 && sides.at[0] == 0 && sides.at[1] == 0 && sides.at[2] == 0 && sides.at[3] == 0) {
        *out = (struct layout_sides){};
        return true;
    }
    return convert_border_side(uniform_border, sides.at[0], &out->top, error)
           && convert_border_side(uniform_border, sides.at[1], &out->right, error)
           && convert_border_side(uniform_border, sides.at[2], &out->bottom, error)
           && convert_border_side(uniform_border, sides.at[3], &out->left, error);
}

// convert.rs:219-235
static struct leaf_sizing convert_leaf_sizing(enum layout_kind kind, const struct computed_style *style,
                                              enum style_position position, bool ar_auto,
                                              bool ratio_missing) {
    if (kind == LAYOUT_KIND_TEXT || kind == LAYOUT_KIND_ABSENT_TEXT || kind == LAYOUT_KIND_PROGRESS_BAR)
        return (struct leaf_sizing){.kind = LEAF_SIZING_BLOCK_TEXT};
    if ((kind == LAYOUT_KIND_FIELD || kind == LAYOUT_KIND_TEXT_AREA)
        && computed_style_content_sized_field(style))
        return (struct leaf_sizing){.kind = LEAF_SIZING_BLOCK_TEXT};
    bool replaced = kind == LAYOUT_KIND_IMAGE || kind == LAYOUT_KIND_SVG || kind == LAYOUT_KIND_WEB_VIEW
                    || kind == LAYOUT_KIND_VIDEO
                    || (kind == LAYOUT_KIND_NATIVE_VIEW && position != STYLE_POSITION_ABSOLUTE);
    if (replaced)
        return (struct leaf_sizing){.kind = LEAF_SIZING_REPLACED,
                                    .replaced = {.ratio_from_host = ar_auto || ratio_missing}};
    return (struct leaf_sizing){.kind = LEAF_SIZING_INTRINSIC};
}

// convert.rs:341-354: a grid line is 1 for a line number, 2 for a span, and otherwise auto.
static struct style_grid_line convert_grid_line(uint32_t code) {
    switch (code >> 30) {
    case 1:
        return (struct style_grid_line){.kind = STYLE_GRID_LINE_LINE, .line = (int16_t)(code & 0xffff)};
    case 2:
        return (struct style_grid_line){.kind = STYLE_GRID_LINE_SPAN, .span = (uint16_t)(code & 0xffff)};
    default:
        return (struct style_grid_line){.kind = STYLE_GRID_LINE_AUTO};
    }
}

// convert.rs:330-339: the tracks of a template id, which the host resolves with the root font size.
static bool convert_resolve_tracks(struct core_layout_driver *self, const struct computed_style *style,
                                   uint32_t id, struct grid_track_size_list_grid_auto_repeat_option_pair *out,
                                   struct core_fault *error) {
    if (!self->tracks) {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    struct grid_track_size_list_grid_auto_repeat_option_pair_option tracks =
        self->tracks(self->tracks_context, id, computed_style_grid_rem(style));
    if (!tracks.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    *out = tracks.value;
    return true;
}

// convert.rs:369-378: a progress bar is 10em by 1em, border-box, unless the style writes its size.
static void convert_progress_bar(const struct computed_style *style, struct style_box_style *out) {
    float em = fmaxf(text_presentation_size(style->text, style->font_size), 0.f);
    if (!computed_style_written(style, STYLE_PROP_ID_WIDTH) && out->size.at[0].kind == LENGTH_VALUE_AUTO)
        out->size.at[0] = (struct length_value){.kind = LENGTH_VALUE_PX, .px = 10.f * em};
    if (!computed_style_written(style, STYLE_PROP_ID_HEIGHT) && out->size.at[1].kind == LENGTH_VALUE_AUTO)
        out->size.at[1] = (struct length_value){.kind = LENGTH_VALUE_PX, .px = em};
    if (!computed_style_written(style, STYLE_PROP_ID_BOX_SIZING))
        out->box_sizing = STYLE_BOX_SIZING_BORDER_BOX;
}

// convert.rs:371-388: a canvas is 300 by 150 and holds boxes, so it is a box of that size and ratio.
static void convert_canvas(bool ar_auto, struct style_box_style *out) {
    if (out->size.at[0].kind == LENGTH_VALUE_AUTO && out->size.at[1].kind == LENGTH_VALUE_AUTO) {
        out->size.at[0] = (struct length_value){.kind = LENGTH_VALUE_PX, .px = 300.f};
        out->box_sizing = STYLE_BOX_SIZING_CONTENT_BOX;
    }
    if (ar_auto || !out->aspect_ratio.some)
        out->aspect_ratio = (struct ratio_aspect_ratio_option){
            true, ratio_aspect_ratio_with_auto(ratio_aspect_ratio_new(2.f, 1.f), true)};
    if (out->size.at[0].kind == LENGTH_VALUE_PX && out->size.at[1].kind == LENGTH_VALUE_AUTO
        && out->min_size.at[0].kind == LENGTH_VALUE_AUTO
        && (out->max_size.at[0].kind == LENGTH_VALUE_PX || out->max_size.at[0].kind == LENGTH_VALUE_AUTO)) {
        float width = out->size.at[0].px;
        float max = out->max_size.at[0].kind == LENGTH_VALUE_PX ? out->max_size.at[0].px : width;
        out->min_size.at[0] =
            (struct length_value){.kind = LENGTH_VALUE_PX, .px = fminf(fminf(width, max), 300.f)};
    }
}

// convert.rs:433-438
bool convert_pick_overflow(struct overflow_list table, uint16_t index, enum overflow *out,
                           struct core_fault *error) {
    if (!convert_in_table(table.count, index, error))
        return false;
    *out = table.at[index];
    return true;
}

// convert.rs:433-438
bool convert_pick_size_keyword_intrinsic_size_keyword_pair(
    struct size_keyword_intrinsic_size_keyword_pair_list table, uint16_t index,
    struct size_keyword_intrinsic_size_keyword_pair *out, struct core_fault *error) {
    if (!convert_in_table(table.count, index, error))
        return false;
    *out = table.at[index];
    return true;
}

// convert.rs:433-438
bool convert_pick_style_align_self(struct style_align_self_list table, uint16_t index,
                                   enum style_align_self *out, struct core_fault *error) {
    if (!convert_in_table(table.count, index, error))
        return false;
    *out = table.at[index];
    return true;
}

// convert.rs:433-438
bool convert_pick_style_flex_wrap(struct style_flex_wrap_list table, uint16_t index,
                                  enum style_flex_wrap *out, struct core_fault *error) {
    if (!convert_in_table(table.count, index, error))
        return false;
    *out = table.at[index];
    return true;
}

// convert.rs:433-438
bool convert_pick_style_justify_content_style_align_content_pair(
    struct style_justify_content_style_align_content_pair_list table, uint16_t index,
    struct style_justify_content_style_align_content_pair *out, struct core_fault *error) {
    if (!convert_in_table(table.count, index, error))
        return false;
    *out = table.at[index];
    return true;
}

// convert.rs:433-438
bool convert_pick_style_position(struct style_position_list table, uint16_t index, enum style_position *out,
                                 struct core_fault *error) {
    if (!convert_in_table(table.count, index, error))
        return false;
    *out = table.at[index];
    return true;
}

// convert.rs:448-450
bool convert_contains_fixed(enum layout_kind kind, const struct computed_style *style) {
    return layout_kind_is_top_layer(kind)
           || computed_style_extension(style, STYLE_PROP_ID_FIXED_CONTAINER).some;
}

// convert.rs:163-430
bool core_layout_driver_box_style(struct core_layout_driver *self, enum layout_kind kind,
                                  const struct computed_style *style, struct style_box_style *out,
                                  struct core_fault *error) {
    struct style_box_style box = {};
    // The Rust default of a margin and a gap is `0px`; zeroed memory would make them `auto`.
    struct length_value zero = {.kind = LENGTH_VALUE_PX, .px = 0.f};
    box.margin = (struct length_value_x4){{zero, zero, zero, zero}};
    box.gap = (struct length_value_x2){{zero, zero}};
    struct layout_sides border = {};
    if (!convert_border(style, &border, error))
        return false;
    if (kind == LAYOUT_KIND_SCROLL && value_flex_direction_reversed(style->flex_direction)) {
        *error = (struct core_fault){.kind = CORE_FAULT_LAYOUT_REFUSED,
                                     .layout_refused = LAYOUT_REFUSAL_KEY_REVERSE_SCROLL};
        return false;
    }
    // A page hides the lines after a `line-clamp`, so the text can shrink below its longest
    // word (CSS Overflow 4 §5.1).
    struct u16_x2 ov = style->overflow;
    if (computed_style_typography(style).clamp > 0 && ov.at[0] == 0 && ov.at[1] == 0) {
        ov.at[0] = 1;
        ov.at[1] = 1;
    }
    if (kind == LAYOUT_KIND_SCROLL && !computed_style_written(style, STYLE_PROP_ID_OVERFLOW_Y))
        ov.at[1] = 3;
    enum style_display display = STYLE_DISPLAY_BLOCK;
    switch (style->display) {
    case VALUE_DISPLAY_BLOCK:
        display = STYLE_DISPLAY_BLOCK;
        break;
    case VALUE_DISPLAY_FLEX:
        display = STYLE_DISPLAY_FLEX;
        break;
    case VALUE_DISPLAY_NONE:
        display = STYLE_DISPLAY_NONE;
        break;
    case VALUE_DISPLAY_GRID:
        display = STYLE_DISPLAY_GRID;
        break;
    }
    enum style_position position = STYLE_POSITION_STATIC;
    if (!convert_pick_style_position(CONVERT_POSITION, style->position, &position, error))
        return false;
    box.writing.mode = TYPES_WRITING_MODE_HORIZONTAL_TB;
    box.writing.direction =
        style->direction == VALUE_DIRECTION_RTL ? TYPES_DIRECTION_RTL : TYPES_DIRECTION_LTR;
    struct bool_f32_x2_option_pair ratio = computed_style_aspect_ratio(style);
    bool ar_auto = ratio.first;
    if (ratio.second.some && style_ir_valid_aspect_ratio(ratio.second.value))
        box.aspect_ratio = (struct ratio_aspect_ratio_option){
            true, ratio_aspect_ratio_with_auto(
                      ratio_aspect_ratio_new(ratio.second.value.at[0], ratio.second.value.at[1]), ar_auto)};
    box.leaf_sizing = convert_leaf_sizing(kind, style, position, ar_auto, !box.aspect_ratio.some);
    // The leaf answers with the natural ratio, or else with this one.
    if (box.leaf_sizing.kind == LEAF_SIZING_REPLACED && box.leaf_sizing.replaced.ratio_from_host)
        box.aspect_ratio = (struct ratio_aspect_ratio_option){};
    struct flex_item_keywords flex_item_keywords = {};
    struct length_value flex_basis = {};
    if (style->flex_basis.kind == VALUE_STYLE_VALUE_KEYWORD) {
        struct size_keyword_intrinsic_size_keyword_pair pair = {};
        if (!convert_pick_size_keyword_intrinsic_size_keyword_pair(INTRINSIC, style->flex_basis.keyword,
                                                                   &pair, error))
            return false;
        flex_item_keywords_set_basis(&flex_item_keywords,
                                     (struct intrinsic_size_keyword_option){true, pair.second});
        flex_basis.kind = LENGTH_VALUE_AUTO;
    } else if (!core_layout_driver_box_length(self, style->flex_basis, false,
                                              (struct length_value){.kind = LENGTH_VALUE_AUTO}, &flex_basis,
                                              error)) {
        return false;
    }
    struct i32_option_x4 limits = {};
    box.display = display;
    box.position = position;
    box.contains_fixed = convert_contains_fixed(kind, style);
    struct value_style_value_x4 insets = style->insets;
    if (!core_layout_driver_auto_lengths_4(self, insets, true, &box.inset, error))
        return false;
    struct value_style_value_x2 size = {{style->width, style->height}};
    if (!core_layout_driver_auto_lengths_2(self, size, false, &box.size, error))
        return false;
    if (!core_layout_driver_auto_lengths_2(self, style->limits.at[0], false, &box.min_size, error))
        return false;
    if (!core_layout_driver_auto_lengths_2(self, style->limits.at[1], false, &box.max_size, error))
        return false;
    box.box_sizing = style->border_box ? STYLE_BOX_SIZING_BORDER_BOX : STYLE_BOX_SIZING_CONTENT_BOX;
    if (!core_layout_driver_padding_lengths(self, style->padding, &limits, &box.padding, error))
        return false;
    box.border = border;
    if (!convert_pick_overflow(CONVERT_OVERFLOW, ov.at[0], &box.overflow.at[0], error))
        return false;
    if (!convert_pick_overflow(CONVERT_OVERFLOW, ov.at[1], &box.overflow.at[1], error))
        return false;
    switch (style->flex_direction) {
    case VALUE_FLEX_DIRECTION_ROW:
        box.flex_direction = STYLE_FLEX_DIRECTION_ROW;
        break;
    case VALUE_FLEX_DIRECTION_COLUMN:
        box.flex_direction = STYLE_FLEX_DIRECTION_COLUMN;
        break;
    case VALUE_FLEX_DIRECTION_ROW_REVERSE:
        box.flex_direction = STYLE_FLEX_DIRECTION_ROW_REVERSE;
        break;
    case VALUE_FLEX_DIRECTION_COLUMN_REVERSE:
        box.flex_direction = STYLE_FLEX_DIRECTION_COLUMN_REVERSE;
        break;
    }
    if (!convert_pick_style_flex_wrap(FLEX_WRAP, style->wrap, &box.flex_wrap, error))
        return false;
    box.flex_grow = computed_style_grow(style);
    box.flex_shrink = computed_style_shrink(style);
    box.flex_basis = flex_basis;
    box.flex_item_keywords = flex_item_keywords;
    switch (style->align) {
    case VALUE_ALIGN_START:
        box.align_items = STYLE_ALIGN_ITEMS_START;
        break;
    case VALUE_ALIGN_CENTER:
        box.align_items = STYLE_ALIGN_ITEMS_CENTER;
        break;
    case VALUE_ALIGN_END:
        box.align_items = STYLE_ALIGN_ITEMS_END;
        break;
    // The initial value is `normal`, which a grid does not stretch
    // images or boxes with a ratio for (CSS Grid 2 §6.2).
    case VALUE_ALIGN_STRETCH:
        box.align_items = display == STYLE_DISPLAY_GRID && !computed_style_written(style, STYLE_PROP_ID_ALIGN)
                              ? STYLE_ALIGN_ITEMS_NORMAL
                              : STYLE_ALIGN_ITEMS_STRETCH;
        break;
    case VALUE_ALIGN_FLEX_START:
        box.align_items = STYLE_ALIGN_ITEMS_FLEX_START;
        break;
    case VALUE_ALIGN_FLEX_END:
        box.align_items = STYLE_ALIGN_ITEMS_FLEX_END;
        break;
    case VALUE_ALIGN_BASELINE:
        box.align_items = STYLE_ALIGN_ITEMS_BASELINE;
        break;
    }
    if (!convert_pick_style_align_self(SELF_ALIGNMENT, style->align_self, &box.align_self, error))
        return false;
    box.order = computed_style_order(style);
    struct style_justify_content_style_align_content_pair justify = {};
    if (!convert_pick_style_justify_content_style_align_content_pair(CONVERT_CONTENT, style->justify,
                                                                     &justify, error))
        return false;
    box.justify_content = justify.first;
    struct style_justify_content_style_align_content_pair align_content = {};
    if (!convert_pick_style_justify_content_style_align_content_pair(CONVERT_CONTENT, style->align_content,
                                                                     &align_content, error))
        return false;
    box.align_content = align_content.second;
    if (kind == LAYOUT_KIND_TEXT || kind == LAYOUT_KIND_ABSENT_TEXT) {
        struct value_style_value_option writing_mode =
            computed_style_extension(style, STYLE_PROP_ID_WRITING_MODE);
        if (writing_mode.some && writing_mode.value.kind == VALUE_STYLE_VALUE_KEYWORD
            && writing_mode.value.keyword == 1)
            style_box_style_set_vertical_text(&box);
    }
    if (!(convert_zero_length(style->margin.at[0]) && convert_zero_length(style->margin.at[1])
          && convert_zero_length(style->margin.at[2]) && convert_zero_length(style->margin.at[3]))) {
        if (!core_layout_driver_grouped_length(self, style->margin.at[0], convert_mounted_2, NULL,
                                               &box.margin.at[0], error))
            return false;
        if (!core_layout_driver_grouped_length(self, style->margin.at[1], convert_mounted_1, NULL,
                                               &box.margin.at[1], error))
            return false;
        if (!core_layout_driver_box_length(self, style->margin.at[2], true,
                                           (struct length_value){.kind = LENGTH_VALUE_PX, .px = 0.f},
                                           &box.margin.at[2], error))
            return false;
        if (!core_layout_driver_grouped_length(self, style->margin.at[3], convert_mounted_0, NULL,
                                               &box.margin.at[3], error))
            return false;
    }
    if (!(convert_zero_length(style->gap.at[0]) && convert_zero_length(style->gap.at[1]))) {
        struct value_style_value_x2 gap = style->gap;
#if EXACT_APPLE && !EXACT_NO_SYSTEM_SPACING
        gap = spacing_gaps(gap);
#endif
        if (!core_layout_driver_box_length(self, gap.at[1], false,
                                           (struct length_value){.kind = LENGTH_VALUE_PX, .px = 0.f},
                                           &box.gap.at[0], error))
            return false;
        if (!core_layout_driver_box_length(self, gap.at[0], false,
                                           (struct length_value){.kind = LENGTH_VALUE_PX, .px = 0.f},
                                           &box.gap.at[1], error))
            return false;
    }
    // A declared template with no linked resolver is refused, never laid out as none.
    struct u16_option justify_items = computed_style_justify_items(style);
    if (justify_items.some) {
        enum style_align_self code = STYLE_ALIGN_SELF_AUTO;
        if (!convert_pick_style_align_self(SELF_ALIGNMENT, justify_items.value, &code, error))
            return false;
        box.grid_container.justify_items =
            (struct grid_alignment){.kind = GRID_ALIGNMENT_STANDARD, .standard = code};
    }
    struct u32_option columns = computed_style_grid_columns(style);
    if (columns.some) {
        struct grid_track_size_list_grid_auto_repeat_option_pair tracks = {};
        if (!convert_resolve_tracks(self, style, columns.value, &tracks, error))
            return false;
        box.grid.columns = tracks.first;
        box.grid_container.auto_repeat.at[0] = tracks.second;
    }
    struct u32_option rows = computed_style_grid_rows(style);
    if (rows.some) {
        struct grid_track_size_list_grid_auto_repeat_option_pair tracks = {};
        if (!convert_resolve_tracks(self, style, rows.value, &tracks, error))
            return false;
        box.grid.rows = tracks.first;
        box.grid_container.auto_repeat.at[1] = tracks.second;
    }
    // The block solver reads a positioned box's own alignment from the item's.
    box.grid_item.align_self =
        (struct grid_alignment){.kind = GRID_ALIGNMENT_STANDARD, .standard = box.align_self};
    struct u32_x2_option column = computed_style_grid_column(style);
    if (column.some) {
        box.grid_item.placement.at[0].at[0] = convert_grid_line(column.value.at[0]);
        box.grid_item.placement.at[0].at[1] = convert_grid_line(column.value.at[1]);
    }
    struct u32_x2_option row = computed_style_grid_row(style);
    if (row.some) {
        box.grid_item.placement.at[1].at[0] = convert_grid_line(row.value.at[0]);
        box.grid_item.placement.at[1].at[1] = convert_grid_line(row.value.at[1]);
    }
    if (kind == LAYOUT_KIND_BUTTON_BOX && self->buttons) {
        struct slice configure_error = {};
        if (!button_configure_button_content(&box, &configure_error)) {
            *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
            return false;
        }
    }
    if (kind == LAYOUT_KIND_PROGRESS_BAR)
        convert_progress_bar(style, &box);
    if (kind == LAYOUT_KIND_CANVAS)
        convert_canvas(ar_auto, &box);
    // Admission passes content sizing only for an `input` that wraps its value.
    bool editor = kind == LAYOUT_KIND_TEXT_AREA
                  || (kind == LAYOUT_KIND_FIELD && computed_style_content_sized_field(style));
    // No automatic minimum: an editor with lines scrolls and an `svg` clips.
    bool clips =
        editor || (kind == LAYOUT_KIND_SVG && !computed_style_written(style, STYLE_PROP_ID_OVERFLOW_X));
    for (uint32_t axis = 0; axis < 2; axis++) {
        struct length_value *min = &box.min_size.at[axis];
        if (min->kind == LENGTH_VALUE_AUTO && (clips || (axis == 0 && kind == LAYOUT_KIND_PROGRESS_BAR)))
            *min = (struct length_value){.kind = LENGTH_VALUE_PX, .px = 0.f};
    }
    if (layout_kind_is_form_control(kind)) {
        bool native = style->appearance != 1;
        switch (kind) {
        case LAYOUT_KIND_CHECKBOX:
        case LAYOUT_KIND_SWITCH:
            box.box_sizing = STYLE_BOX_SIZING_BORDER_BOX;
            if (native)
                for (uint32_t side = 0; side < 4; side++)
                    box.padding.at[side] = (struct length_value){.kind = LENGTH_VALUE_PX, .px = 0.f};
            break;
        case LAYOUT_KIND_SELECT:
        case LAYOUT_KIND_TIME:
        case LAYOUT_KIND_DATE:
        case LAYOUT_KIND_DATE_TIME_LOCAL:
        case LAYOUT_KIND_COLOR:
            if (native && !computed_style_written(style, STYLE_PROP_ID_BOX_SIZING))
                box.box_sizing = STYLE_BOX_SIZING_BORDER_BOX;
            break;
        default:
            break;
        }
    }
    if (kind == LAYOUT_KIND_TABLE_CELL)
        table_apply_cell_padding(style, self->terminal_tables, &box);
    if (self->math && (style_box_style_is_scroll_container(&box) || editor) && self->math_slot.some)
        core_layout_driver_record_padding(self, self->math_slot.value.first, limits);
    *out = box;
    return true;
}

// convert.rs:480-495
static const struct style_justify_content_style_align_content_pair CONTENT_1[] = {
    {STYLE_JUSTIFY_CONTENT_NORMAL, STYLE_ALIGN_CONTENT_NORMAL},
    {STYLE_JUSTIFY_CONTENT_START, STYLE_ALIGN_CONTENT_START},
    {STYLE_JUSTIFY_CONTENT_END, STYLE_ALIGN_CONTENT_END},
    {STYLE_JUSTIFY_CONTENT_CENTER, STYLE_ALIGN_CONTENT_CENTER},
    {STYLE_JUSTIFY_CONTENT_FLEX_START, STYLE_ALIGN_CONTENT_FLEX_START},
    {STYLE_JUSTIFY_CONTENT_FLEX_END, STYLE_ALIGN_CONTENT_FLEX_END},
    {STYLE_JUSTIFY_CONTENT_SPACE_BETWEEN, STYLE_ALIGN_CONTENT_SPACE_BETWEEN},
    {STYLE_JUSTIFY_CONTENT_SPACE_AROUND, STYLE_ALIGN_CONTENT_SPACE_AROUND},
    {STYLE_JUSTIFY_CONTENT_SPACE_EVENLY, STYLE_ALIGN_CONTENT_SPACE_EVENLY},
    {STYLE_JUSTIFY_CONTENT_STRETCH, STYLE_ALIGN_CONTENT_STRETCH},
};
const struct style_justify_content_style_align_content_pair_list CONVERT_CONTENT = {(void *)CONTENT_1, 10, 0};
