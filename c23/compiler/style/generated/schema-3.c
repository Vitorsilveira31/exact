// exact-kernel-style/out/schema.rs
#include "../style.h"

// Reads the row's text with `read`, which gives an option; `v` is what it gave.
#define READ(how, read, KIND, member)                                                                        \
    struct slice text;                                                                                       \
    TRY(style_value_##how(value, id, &text, error));                                                         \
    auto v = read(text);                                                                                     \
    if (!v.some) {                                                                                           \
        *error = (struct style_value_error){KIND, .member = {id}};                                           \
        return false;                                                                                        \
    }
// The same for a parser that says why it refused, which the row does not repeat.
#define READ_RESULT(type, read, KIND, member)                                                                \
    struct slice text;                                                                                       \
    TRY(style_value_text(value, id, &text, error));                                                          \
    type v;                                                                                                  \
    if (!read(text, &v, &(struct parse_error){})) {                                                          \
        *error = (struct style_value_error){KIND, .member = {id}};                                           \
        return false;                                                                                        \
    }

// The rows, made this style's own before they are written.
static struct ordinary_rows *rows_of(struct style_props *self) {
    return style_props_deref_mut(self);
}
static struct rare_rows *rare_of(struct style_props *self) {
    return rare_deref_mut(&rows_of(self)->rare);
}
static struct cold_rows *cold_of(struct style_props *self) {
    return cold_deref_mut(&rows_of(self)->cold);
}

// schema.rs:2044-2432
// Set one row from an untyped value and mark it. The one place a producer
// that names rows by id turns a value into a row; refused typed, nothing changed.
bool style_props_set_dynamic(struct style_props *self, enum generated_style_id id,
                             const struct style_value *value, struct style_value_error *error) {
    struct style_value_option measured = theme_measured(id, value);
    if (measured.some)
        value = &measured.value;
    struct style_value_option_option metric = metrics_of(id, value);
    if (metric.some && !metric.value.some)
        return true;
    if (metric.some)
        value = &metric.value.value;
    struct relative_unit_f32_pair_option_style_value_option_pair prepared;
    TRY(relative_prepare(id, value, &prepared, error));
    if (prepared.second.some)
        value = &prepared.second.value;
    switch (id) {
    case GENERATED_STYLE_ID_GRID_AUTO_FLOW:
    case GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS:
    case GENERATED_STYLE_ID_GRID_TEMPLATE_ROWS:
    case GENERATED_STYLE_ID_GRID_COLUMN:
    case GENERATED_STYLE_ID_GRID_ROW:
    case GENERATED_STYLE_ID_JUSTIFY_ITEMS:
        TRY(style_set_grid_dynamic(self, id, value, error));
        break;
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_HEIGHT:
    case GENERATED_STYLE_ID_MIN_WIDTH:
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_MAX_WIDTH:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_RIGHT:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
    case GENERATED_STYLE_ID_MARGIN_LEFT:
    case GENERATED_STYLE_ID_FLEX_BASIS:
    case GENERATED_STYLE_ID_TOP:
    case GENERATED_STYLE_ID_RIGHT:
    case GENERATED_STYLE_ID_BOTTOM:
    case GENERATED_STYLE_ID_LEFT:
    case GENERATED_STYLE_ID_RX:
    case GENERATED_STYLE_ID_RY:
    case GENERATED_STYLE_ID_COLUMN_WIDTH:
    case GENERATED_STYLE_ID_INSET_BLOCK_START:
    case GENERATED_STYLE_ID_INSET_BLOCK_END:
    case GENERATED_STYLE_ID_INSET_INLINE_START:
    case GENERATED_STYLE_ID_INSET_INLINE_END:
    case GENERATED_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT:
    case GENERATED_STYLE_ID_MARGIN_INLINE_START:
    case GENERATED_STYLE_ID_MARGIN_INLINE_END: {
        struct dimension v;
        TRY(style_value_dimension(value, id, true, &v, error));
        switch (id) {
        case GENERATED_STYLE_ID_WIDTH:
            rows_of(self)->width = v;
            break;
        case GENERATED_STYLE_ID_HEIGHT:
            rows_of(self)->height = v;
            break;
        case GENERATED_STYLE_ID_MIN_WIDTH:
            rows_of(self)->min_width = v;
            break;
        case GENERATED_STYLE_ID_MIN_HEIGHT:
            rows_of(self)->min_height = v;
            break;
        case GENERATED_STYLE_ID_MAX_WIDTH:
            rows_of(self)->max_width = v;
            break;
        case GENERATED_STYLE_ID_MAX_HEIGHT:
            rows_of(self)->max_height = v;
            break;
        case GENERATED_STYLE_ID_MARGIN_TOP:
            rows_of(self)->margin_top = v;
            break;
        case GENERATED_STYLE_ID_MARGIN_RIGHT:
            rows_of(self)->margin_right = v;
            break;
        case GENERATED_STYLE_ID_MARGIN_BOTTOM:
            rows_of(self)->margin_bottom = v;
            break;
        case GENERATED_STYLE_ID_MARGIN_LEFT:
            rows_of(self)->margin_left = v;
            break;
        case GENERATED_STYLE_ID_FLEX_BASIS:
            rows_of(self)->flex_basis = v;
            break;
        case GENERATED_STYLE_ID_TOP:
            rows_of(self)->top = v;
            break;
        case GENERATED_STYLE_ID_RIGHT:
            rows_of(self)->right = v;
            break;
        case GENERATED_STYLE_ID_BOTTOM:
            rows_of(self)->bottom = v;
            break;
        case GENERATED_STYLE_ID_LEFT:
            rows_of(self)->left = v;
            break;
        case GENERATED_STYLE_ID_RX:
            cold_of(self)->rx = v;
            break;
        case GENERATED_STYLE_ID_RY:
            cold_of(self)->ry = v;
            break;
        case GENERATED_STYLE_ID_COLUMN_WIDTH:
            rare_of(self)->column_width = v;
            break;
        case GENERATED_STYLE_ID_INSET_BLOCK_START:
            rare_of(self)->inset_block_start = v;
            break;
        case GENERATED_STYLE_ID_INSET_BLOCK_END:
            rare_of(self)->inset_block_end = v;
            break;
        case GENERATED_STYLE_ID_INSET_INLINE_START:
            rare_of(self)->inset_inline_start = v;
            break;
        case GENERATED_STYLE_ID_INSET_INLINE_END:
            rare_of(self)->inset_inline_end = v;
            break;
        case GENERATED_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT:
            rare_of(self)->contain_intrinsic_height = v;
            break;
        case GENERATED_STYLE_ID_MARGIN_INLINE_START:
            rare_of(self)->margin_inline_start = v;
            break;
        case GENERATED_STYLE_ID_MARGIN_INLINE_END:
            rare_of(self)->margin_inline_end = v;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
    case GENERATED_STYLE_ID_CX:
    case GENERATED_STYLE_ID_CY:
    case GENERATED_STYLE_ID_R:
    case GENERATED_STYLE_ID_X:
    case GENERATED_STYLE_ID_Y:
    case GENERATED_STYLE_ID_SCROLL_PADDING_TOP:
    case GENERATED_STYLE_ID_SCROLL_PADDING_RIGHT:
    case GENERATED_STYLE_ID_SCROLL_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_SCROLL_PADDING_LEFT:
    case GENERATED_STYLE_ID_SCROLL_MARGIN_TOP:
    case GENERATED_STYLE_ID_SCROLL_MARGIN_RIGHT:
    case GENERATED_STYLE_ID_SCROLL_MARGIN_BOTTOM:
    case GENERATED_STYLE_ID_SCROLL_MARGIN_LEFT:
    case GENERATED_STYLE_ID_BASELINE_SHIFT:
    case GENERATED_STYLE_ID_HIT_SLOP_TOP:
    case GENERATED_STYLE_ID_HIT_SLOP_RIGHT:
    case GENERATED_STYLE_ID_HIT_SLOP_BOTTOM:
    case GENERATED_STYLE_ID_HIT_SLOP_LEFT:
    case GENERATED_STYLE_ID_LOCAL_INSET_TOP:
    case GENERATED_STYLE_ID_LOCAL_INSET_RIGHT:
    case GENERATED_STYLE_ID_LOCAL_INSET_BOTTOM:
    case GENERATED_STYLE_ID_LOCAL_INSET_LEFT:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END: {
        struct dimension v;
        TRY(style_value_dimension(value, id, false, &v, error));
        switch (id) {
        case GENERATED_STYLE_ID_PADDING_TOP:
            rows_of(self)->padding_top = v;
            break;
        case GENERATED_STYLE_ID_PADDING_RIGHT:
            rows_of(self)->padding_right = v;
            break;
        case GENERATED_STYLE_ID_PADDING_BOTTOM:
            rows_of(self)->padding_bottom = v;
            break;
        case GENERATED_STYLE_ID_PADDING_LEFT:
            rows_of(self)->padding_left = v;
            break;
        case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
            rows_of(self)->border_radius_top_left = v;
            break;
        case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
            rows_of(self)->border_radius_top_right = v;
            break;
        case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
            rows_of(self)->border_radius_bottom_right = v;
            break;
        case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
            rows_of(self)->border_radius_bottom_left = v;
            break;
        case GENERATED_STYLE_ID_CX:
            cold_of(self)->cx = v;
            break;
        case GENERATED_STYLE_ID_CY:
            cold_of(self)->cy = v;
            break;
        case GENERATED_STYLE_ID_R:
            cold_of(self)->r = v;
            break;
        case GENERATED_STYLE_ID_X:
            cold_of(self)->x = v;
            break;
        case GENERATED_STYLE_ID_Y:
            cold_of(self)->y = v;
            break;
        case GENERATED_STYLE_ID_SCROLL_PADDING_TOP:
            rare_of(self)->scroll_padding_top = v;
            break;
        case GENERATED_STYLE_ID_SCROLL_PADDING_RIGHT:
            rare_of(self)->scroll_padding_right = v;
            break;
        case GENERATED_STYLE_ID_SCROLL_PADDING_BOTTOM:
            rare_of(self)->scroll_padding_bottom = v;
            break;
        case GENERATED_STYLE_ID_SCROLL_PADDING_LEFT:
            rare_of(self)->scroll_padding_left = v;
            break;
        case GENERATED_STYLE_ID_SCROLL_MARGIN_TOP:
            rare_of(self)->scroll_margin_top = v;
            break;
        case GENERATED_STYLE_ID_SCROLL_MARGIN_RIGHT:
            rare_of(self)->scroll_margin_right = v;
            break;
        case GENERATED_STYLE_ID_SCROLL_MARGIN_BOTTOM:
            rare_of(self)->scroll_margin_bottom = v;
            break;
        case GENERATED_STYLE_ID_SCROLL_MARGIN_LEFT:
            rare_of(self)->scroll_margin_left = v;
            break;
        case GENERATED_STYLE_ID_BASELINE_SHIFT:
            rare_of(self)->baseline_shift = v;
            break;
        case GENERATED_STYLE_ID_HIT_SLOP_TOP:
            rare_of(self)->hit_slop_top = v;
            break;
        case GENERATED_STYLE_ID_HIT_SLOP_RIGHT:
            rare_of(self)->hit_slop_right = v;
            break;
        case GENERATED_STYLE_ID_HIT_SLOP_BOTTOM:
            rare_of(self)->hit_slop_bottom = v;
            break;
        case GENERATED_STYLE_ID_HIT_SLOP_LEFT:
            rare_of(self)->hit_slop_left = v;
            break;
        case GENERATED_STYLE_ID_LOCAL_INSET_TOP:
            rows_of(self)->local_inset_top = v;
            break;
        case GENERATED_STYLE_ID_LOCAL_INSET_RIGHT:
            rows_of(self)->local_inset_right = v;
            break;
        case GENERATED_STYLE_ID_LOCAL_INSET_BOTTOM:
            rows_of(self)->local_inset_bottom = v;
            break;
        case GENERATED_STYLE_ID_LOCAL_INSET_LEFT:
            rows_of(self)->local_inset_left = v;
            break;
        case GENERATED_STYLE_ID_PADDING_INLINE_START:
            rare_of(self)->padding_inline_start = v;
            break;
        case GENERATED_STYLE_ID_PADDING_INLINE_END:
            rare_of(self)->padding_inline_end = v;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_FLEX_DIRECTION: {
        READ(text, flex_direction_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->flex_direction = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FLEX_WRAP: {
        READ(text, flex_wrap_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->flex_wrap = v.value;
        break;
    }
    case GENERATED_STYLE_ID_JUSTIFY_CONTENT: {
        READ(text, justify_content_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->justify_content = v.value;
        break;
    }
    case GENERATED_STYLE_ID_ALIGN_ITEMS: {
        READ(text, align_items_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->align_items = v.value;
        break;
    }
    case GENERATED_STYLE_ID_ALIGN_SELF: {
        READ(text, align_self_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->align_self = v.value;
        break;
    }
    case GENERATED_STYLE_ID_ALIGN_CONTENT: {
        READ(text, align_content_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->align_content = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FLEX_GROW:
    case GENERATED_STYLE_ID_FLEX_SHRINK:
    case GENERATED_STYLE_ID_ROW_GAP:
    case GENERATED_STYLE_ID_COLUMN_GAP:
    case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
    case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
    case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
    case GENERATED_STYLE_ID_OPACITY:
    case GENERATED_STYLE_ID_ROTATE:
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_LETTER_SPACING:
    case GENERATED_STYLE_ID_SHAPE_MARGIN:
    case GENERATED_STYLE_ID_STROKE_WIDTH:
    case GENERATED_STYLE_ID_STROKE_MITERLIMIT:
    case GENERATED_STYLE_ID_STROKE_DASHOFFSET:
    case GENERATED_STYLE_ID_FILL_OPACITY:
    case GENERATED_STYLE_ID_STROKE_OPACITY:
    case GENERATED_STYLE_ID_STOP_OPACITY:
    case GENERATED_STYLE_ID_FLOOD_OPACITY:
    case GENERATED_STYLE_ID_PRESS_SCALE:
    case GENERATED_STYLE_ID_TEXT_STROKE_WIDTH:
    case GENERATED_STYLE_ID_TRANSLATE_Z:
    case GENERATED_STYLE_ID_PERSPECTIVE:
    case GENERATED_STYLE_ID_SYMBOL_VALUE:
    case GENERATED_STYLE_ID_TEXT_INDENT:
    case GENERATED_STYLE_ID_COLUMN_RULE_WIDTH:
    case GENERATED_STYLE_ID_FIT:
    case GENERATED_STYLE_ID_PRESS_OPACITY:
    case GENERATED_STYLE_ID_PRESS_OPACITY_TO:
    case GENERATED_STYLE_ID_FONT_STRETCH:
    case GENERATED_STYLE_ID_ZOOM:
    case GENERATED_STYLE_ID_BORDER_SPACING:
    case GENERATED_STYLE_ID_OUTLINE_WIDTH:
    case GENERATED_STYLE_ID_OUTLINE_OFFSET: {
        float v;
        TRY(style_value_f32(value, id, &v, error));
        switch (id) {
        case GENERATED_STYLE_ID_FLEX_GROW:
            rows_of(self)->flex_grow = v;
            break;
        case GENERATED_STYLE_ID_FLEX_SHRINK:
            rows_of(self)->flex_shrink = v;
            break;
        case GENERATED_STYLE_ID_ROW_GAP:
            rows_of(self)->row_gap = v;
            break;
        case GENERATED_STYLE_ID_COLUMN_GAP:
            rows_of(self)->column_gap = v;
            break;
        case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
            rows_of(self)->border_width_top = v;
            break;
        case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
            rows_of(self)->border_width_right = v;
            break;
        case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
            rows_of(self)->border_width_bottom = v;
            break;
        case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
            rows_of(self)->border_width_left = v;
            break;
        case GENERATED_STYLE_ID_OPACITY:
            rows_of(self)->opacity = v;
            break;
        case GENERATED_STYLE_ID_ROTATE:
            cold_of(self)->rotate = v;
            break;
        case GENERATED_STYLE_ID_FONT_SIZE:
            rows_of(self)->font_size = v;
            break;
        case GENERATED_STYLE_ID_LETTER_SPACING:
            rows_of(self)->letter_spacing = v;
            break;
        case GENERATED_STYLE_ID_SHAPE_MARGIN:
            rows_of(self)->shape_margin = v;
            break;
        case GENERATED_STYLE_ID_STROKE_WIDTH:
            rows_of(self)->stroke_width = v;
            break;
        case GENERATED_STYLE_ID_STROKE_MITERLIMIT:
            rows_of(self)->stroke_miterlimit = v;
            break;
        case GENERATED_STYLE_ID_STROKE_DASHOFFSET:
            rows_of(self)->stroke_dashoffset = v;
            break;
        case GENERATED_STYLE_ID_FILL_OPACITY:
            rows_of(self)->fill_opacity = v;
            break;
        case GENERATED_STYLE_ID_STROKE_OPACITY:
            rows_of(self)->stroke_opacity = v;
            break;
        case GENERATED_STYLE_ID_STOP_OPACITY:
            rare_of(self)->stop_opacity = v;
            break;
        case GENERATED_STYLE_ID_FLOOD_OPACITY:
            rare_of(self)->flood_opacity = v;
            break;
        case GENERATED_STYLE_ID_PRESS_SCALE:
            cold_of(self)->press_scale = v;
            break;
        case GENERATED_STYLE_ID_TEXT_STROKE_WIDTH:
            rows_of(self)->text_stroke_width = v;
            break;
        case GENERATED_STYLE_ID_TRANSLATE_Z:
            cold_of(self)->translate_z = v;
            break;
        case GENERATED_STYLE_ID_PERSPECTIVE:
            cold_of(self)->perspective = v;
            break;
        case GENERATED_STYLE_ID_SYMBOL_VALUE:
            cold_of(self)->symbol_value = v;
            break;
        case GENERATED_STYLE_ID_TEXT_INDENT:
            rows_of(self)->text_indent = v;
            break;
        case GENERATED_STYLE_ID_COLUMN_RULE_WIDTH:
            cold_of(self)->column_rule_width = v;
            break;
        case GENERATED_STYLE_ID_FIT:
            cold_of(self)->fit = v;
            break;
        case GENERATED_STYLE_ID_PRESS_OPACITY:
            cold_of(self)->press_opacity = v;
            break;
        case GENERATED_STYLE_ID_PRESS_OPACITY_TO:
            cold_of(self)->press_opacity_to = v;
            break;
        case GENERATED_STYLE_ID_FONT_STRETCH:
            rows_of(self)->font_stretch = v;
            break;
        case GENERATED_STYLE_ID_ZOOM:
            rare_of(self)->zoom = v;
            break;
        case GENERATED_STYLE_ID_BORDER_SPACING:
            rare_of(self)->border_spacing = v;
            break;
        case GENERATED_STYLE_ID_OUTLINE_WIDTH:
            rare_of(self)->outline_width = v;
            break;
        case GENERATED_STYLE_ID_OUTLINE_OFFSET:
            rare_of(self)->outline_offset = v;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_POSITION_TYPE: {
        READ(text, position_type_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->position_type = v.value;
        break;
    }
    case GENERATED_STYLE_ID_ASPECT_RATIO: {
        READ(css_text, aspect_ratio_parse, STYLE_VALUE_ERROR_BAD_ASPECT_RATIO, bad_aspect_ratio);
        rare_of(self)->aspect_ratio = v.value;
        break;
    }
    case GENERATED_STYLE_ID_DISPLAY: {
        READ(text, display_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->display = v.value;
        break;
    }
    case GENERATED_STYLE_ID_BOX_SIZING: {
        READ(text, box_sizing_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->box_sizing = v.value;
        break;
    }
    case GENERATED_STYLE_ID_OVERFLOW_X:
    case GENERATED_STYLE_ID_OVERFLOW_Y: {
        READ(text, generated_overflow_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        switch (id) {
        case GENERATED_STYLE_ID_OVERFLOW_X:
            rows_of(self)->overflow_x = v.value;
            break;
        case GENERATED_STYLE_ID_OVERFLOW_Y:
            rows_of(self)->overflow_y = v.value;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_Z_INDEX: {
        struct i32_option v;
        TRY(style_value_auto_i32(value, id, &v, error));
        cold_of(self)->z_index = v;
        break;
    }
    case GENERATED_STYLE_ID_DIRECTION: {
        READ(text, generated_direction_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->direction = v.value;
        break;
    }
    case GENERATED_STYLE_ID_BACKGROUND_COLOR:
    case GENERATED_STYLE_ID_BORDER_COLOR_TOP:
    case GENERATED_STYLE_ID_BORDER_COLOR_RIGHT:
    case GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_COLOR_LEFT:
    case GENERATED_STYLE_ID_TINT_COLOR:
    case GENERATED_STYLE_ID_TEXT_STROKE_COLOR:
    case GENERATED_STYLE_ID_COLUMN_RULE_COLOR:
    case GENERATED_STYLE_ID_OUTLINE_COLOR: {
        struct color_value_option v;
        TRY(style_value_keyword_color(value, id, TEXT("currentcolor"), &v, error));
        switch (id) {
        case GENERATED_STYLE_ID_BACKGROUND_COLOR:
            rows_of(self)->background_color = v;
            break;
        case GENERATED_STYLE_ID_BORDER_COLOR_TOP:
            cold_of(self)->border_color_top = v;
            break;
        case GENERATED_STYLE_ID_BORDER_COLOR_RIGHT:
            cold_of(self)->border_color_right = v;
            break;
        case GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM:
            cold_of(self)->border_color_bottom = v;
            break;
        case GENERATED_STYLE_ID_BORDER_COLOR_LEFT:
            cold_of(self)->border_color_left = v;
            break;
        case GENERATED_STYLE_ID_TINT_COLOR:
            cold_of(self)->tint_color = v;
            break;
        case GENERATED_STYLE_ID_TEXT_STROKE_COLOR:
            rows_of(self)->text_stroke_color = v;
            break;
        case GENERATED_STYLE_ID_COLUMN_RULE_COLOR:
            cold_of(self)->column_rule_color = v;
            break;
        case GENERATED_STYLE_ID_OUTLINE_COLOR:
            rare_of(self)->outline_color = v;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_BOX_SHADOW: {
        READ(css_text, box_shadows_parse, STYLE_VALUE_ERROR_BAD_BOX_SHADOW, bad_box_shadow);
        cold_of(self)->box_shadow = v.value;
        break;
    }
    case GENERATED_STYLE_ID_CARET_COLOR:
    case GENERATED_STYLE_ID_ACCENT_COLOR: {
        struct color_value_option v;
        TRY(style_value_keyword_color(value, id, TEXT("auto"), &v, error));
        switch (id) {
        case GENERATED_STYLE_ID_CARET_COLOR:
            rows_of(self)->caret_color = v;
            break;
        case GENERATED_STYLE_ID_ACCENT_COLOR:
            rows_of(self)->accent_color = v;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_BACKDROP_FILTER: {
        struct slice text, reason;
        struct backdrop_filter v;
        TRY(style_value_css_text(value, id, &text, error));
        if (!backdrop_filter_check(text, &v, &reason)) {
            *error = (struct style_value_error){STYLE_VALUE_ERROR_BAD_BACKDROP_FILTER,
                                                .bad_backdrop_filter = {id, reason}};
            return false;
        }
        cold_of(self)->backdrop_filter = v;
        break;
    }
    case GENERATED_STYLE_ID_TRANSLATE:
    case GENERATED_STYLE_ID_SCALE:
    case GENERATED_STYLE_ID_TRANSLATE_PERCENT:
    case GENERATED_STYLE_ID_TRANSLATE_VELOCITY: {
        struct vec2 v;
        TRY(style_value_vec2(value, id, &v, error));
        switch (id) {
        case GENERATED_STYLE_ID_TRANSLATE:
            cold_of(self)->translate = v;
            break;
        case GENERATED_STYLE_ID_SCALE:
            cold_of(self)->scale = v;
            break;
        case GENERATED_STYLE_ID_TRANSLATE_PERCENT:
            cold_of(self)->translate_percent = v;
            break;
        case GENERATED_STYLE_ID_TRANSLATE_VELOCITY:
            cold_of(self)->translate_velocity = v;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_OBJECT_FIT: {
        READ(text, object_fit_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->object_fit = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FONT_WEIGHT:
    case GENERATED_STYLE_ID_FONT_FAMILY:
    case GENERATED_STYLE_ID_COLUMN_COUNT:
    case GENERATED_STYLE_ID_WIDOWS:
    case GENERATED_STYLE_ID_ORPHANS: {
        int64_t v;
        TRY(style_value_int(value, id, 0, UINT16_MAX, &v, error));
        switch (id) {
        case GENERATED_STYLE_ID_FONT_WEIGHT:
            rows_of(self)->font_weight = (uint16_t)v;
            break;
        case GENERATED_STYLE_ID_FONT_FAMILY:
            rows_of(self)->font_family = (uint16_t)v;
            break;
        case GENERATED_STYLE_ID_COLUMN_COUNT:
            rows_of(self)->column_count = (uint16_t)v;
            break;
        case GENERATED_STYLE_ID_WIDOWS:
            rows_of(self)->widows = (uint16_t)v;
            break;
        case GENERATED_STYLE_ID_ORPHANS:
            rows_of(self)->orphans = (uint16_t)v;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_FONT_STYLE: {
        READ(text, font_style_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->font_style = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TEXT_ALIGN: {
        READ(text, text_align_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->text_align = v.value;
        break;
    }
    case GENERATED_STYLE_ID_LINE_HEIGHT: {
        struct line_height v;
        TRY(style_value_line_height(value, id, &v, error));
        rows_of(self)->line_height = v;
        break;
    }
    case GENERATED_STYLE_ID_TEXT_DECORATION_LINE: {
        READ(text, text_decoration_line_from_css, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->text_decoration_line = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC: {
        READ(text, font_variant_numeric_bits, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->font_variant_numeric = v.value;
        break;
    }
    case GENERATED_STYLE_ID_LINE_CLAMP:
    case GENERATED_STYLE_ID_MODE: {
        int64_t v;
        TRY(style_value_int(value, id, 0, UINT32_MAX, &v, error));
        switch (id) {
        case GENERATED_STYLE_ID_LINE_CLAMP:
            rows_of(self)->line_clamp = (uint32_t)v;
            break;
        case GENERATED_STYLE_ID_MODE:
            rows_of(self)->mode = (uint32_t)v;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_TEXT_OVERFLOW: {
        READ(text, text_overflow_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->text_overflow = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TEXT_COLOR:
    case GENERATED_STYLE_ID_PLACEHOLDER_COLOR:
    case GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR:
    case GENERATED_STYLE_ID_PRESS_COLOR:
    case GENERATED_STYLE_ID_GLASS_TINT: {
        struct color_value v;
        TRY(style_value_color_value(value, id, &v, error));
        switch (id) {
        case GENERATED_STYLE_ID_TEXT_COLOR:
            rows_of(self)->text_color = v;
            break;
        case GENERATED_STYLE_ID_PLACEHOLDER_COLOR:
            rare_of(self)->placeholder_color = v;
            break;
        case GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR:
            cold_of(self)->press_background_color = v;
            break;
        case GENERATED_STYLE_ID_PRESS_COLOR:
            cold_of(self)->press_color = v;
            break;
        case GENERATED_STYLE_ID_GLASS_TINT:
            rare_of(self)->glass_tint = v;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_TRANSITION:
    case GENERATED_STYLE_ID_LAYOUT_TRANSITION: {
        READ_RESULT(struct transitions, transitions_parse, STYLE_VALUE_ERROR_BAD_TRANSITION, bad_transition);
        switch (id) {
        case GENERATED_STYLE_ID_TRANSITION:
            cold_of(self)->transition = v;
            break;
        case GENERATED_STYLE_ID_LAYOUT_TRANSITION:
            rare_of(self)->layout_transition = v;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_WHITE_SPACE: {
        READ(text, white_space_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->white_space = v.value;
        break;
    }
    case GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_X:
    case GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_Y: {
        READ(text, overscroll_behavior_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        switch (id) {
        case GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_X:
            cold_of(self)->overscroll_behavior_x = v.value;
            break;
        case GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_Y:
            cold_of(self)->overscroll_behavior_y = v.value;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_FIELD_SIZING: {
        READ(text, field_sizing_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->field_sizing = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SCROLL_SNAP_TYPE: {
        READ(text, scroll_snap_type_from_css, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->scroll_snap_type = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SCROLL_SNAP_ALIGN: {
        READ(text, scroll_snap_align_from_css, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->scroll_snap_align = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TOUCH_ACTION: {
        READ(text, generated_touch_action_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE,
             unknown_enum_value);
        cold_of(self)->touch_action = v.value;
        break;
    }
    case GENERATED_STYLE_ID_CLIP_PATH: {
        READ(css_text, clip_path_parse, STYLE_VALUE_ERROR_BAD_CLIP_PATH, bad_clip_path);
        rare_of(self)->clip_path = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SCROLLBAR_WIDTH: {
        READ(text, scrollbar_width_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->scrollbar_width = v.value;
        break;
    }
    case GENERATED_STYLE_ID_OVERFLOW_WRAP: {
        READ(text, overflow_wrap_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->overflow_wrap = v.value;
        break;
    }
    case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
    case GENERATED_STYLE_ID_BORDER_STYLE_RIGHT:
    case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_STYLE_LEFT: {
        READ(text, border_style_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        switch (id) {
        case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
            rows_of(self)->border_style_top = v.value;
            break;
        case GENERATED_STYLE_ID_BORDER_STYLE_RIGHT:
            rows_of(self)->border_style_right = v.value;
            break;
        case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
            rows_of(self)->border_style_bottom = v.value;
            break;
        case GENERATED_STYLE_ID_BORDER_STYLE_LEFT:
            rows_of(self)->border_style_left = v.value;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_WRAP_FLOW: {
        READ(text, wrap_flow_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->wrap_flow = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SHAPE_OUTSIDE: {
        READ(css_text, shape_outside_parse, STYLE_VALUE_ERROR_BAD_SHAPE_OUTSIDE, bad_shape_outside);
        rare_of(self)->shape_outside = v.value;
        break;
    }
    case GENERATED_STYLE_ID_INTERPOLATE_SIZE: {
        READ(text, interpolate_size_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->interpolate_size = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SCROLL_BEHAVIOR: {
        READ(text, scroll_behavior_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->scroll_behavior = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FILL:
    case GENERATED_STYLE_ID_STROKE:
    case GENERATED_STYLE_ID_STOP_COLOR:
    case GENERATED_STYLE_ID_FLOOD_COLOR:
    case GENERATED_STYLE_ID_LIGHTING_COLOR: {
        READ(css_text, paint_parse, STYLE_VALUE_ERROR_BAD_PAINT, bad_paint);
        switch (id) {
        case GENERATED_STYLE_ID_FILL:
            rows_of(self)->fill = v.value;
            break;
        case GENERATED_STYLE_ID_STROKE:
            rows_of(self)->stroke = v.value;
            break;
        case GENERATED_STYLE_ID_STOP_COLOR:
            rare_of(self)->stop_color = v.value;
            break;
        case GENERATED_STYLE_ID_FLOOD_COLOR:
            rare_of(self)->flood_color = v.value;
            break;
        case GENERATED_STYLE_ID_LIGHTING_COLOR:
            rare_of(self)->lighting_color = v.value;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_STROKE_LINECAP: {
        READ(text, stroke_linecap_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->stroke_linecap = v.value;
        break;
    }
    case GENERATED_STYLE_ID_STROKE_LINEJOIN: {
        READ(text, stroke_linejoin_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->stroke_linejoin = v.value;
        break;
    }
    case GENERATED_STYLE_ID_STROKE_DASHARRAY: {
        READ(css_text, dash_array_parse, STYLE_VALUE_ERROR_BAD_DASH_ARRAY, bad_dash_array);
        rows_of(self)->stroke_dasharray = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FILL_RULE: {
        READ(text, fill_rule_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->fill_rule = v.value;
        break;
    }
    case GENERATED_STYLE_ID_ANIMATION: {
        READ_RESULT(struct animations, animations_parse, STYLE_VALUE_ERROR_BAD_ANIMATION, bad_animation);
        self->animation = animation_declaration_from_animations(v);
        break;
    }
    case GENERATED_STYLE_ID_TRANSFORM: {
        READ(css_text, transform_list_parse, STYLE_VALUE_ERROR_BAD_TRANSFORM, bad_transform);
        cold_of(self)->transform = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TRANSFORM_ORIGIN:
    case GENERATED_STYLE_ID_PERSPECTIVE_ORIGIN: {
        READ(css_text, transform_origin_parse, STYLE_VALUE_ERROR_BAD_TRANSFORM_ORIGIN, bad_transform_origin);
        switch (id) {
        case GENERATED_STYLE_ID_TRANSFORM_ORIGIN:
            cold_of(self)->transform_origin = v.value;
            break;
        case GENERATED_STYLE_ID_PERSPECTIVE_ORIGIN:
            rare_of(self)->perspective_origin = v.value;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_TRANSFORM_BOX: {
        READ(text, transform_box_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->transform_box = v.value;
        break;
    }
    case GENERATED_STYLE_ID_VECTOR_EFFECT: {
        READ(text, vector_effect_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->vector_effect = v.value;
        break;
    }
    case GENERATED_STYLE_ID_VISIBILITY: {
        READ(text, visibility_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->visibility = v.value;
        break;
    }
    case GENERATED_STYLE_ID_PAINT_ORDER: {
        READ(css_text, paint_order_parse, STYLE_VALUE_ERROR_BAD_PAINT_ORDER, bad_paint_order);
        rows_of(self)->paint_order = v.value;
        break;
    }
    case GENERATED_STYLE_ID_CLIP_RULE: {
        READ(text, clip_rule_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->clip_rule = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TEXT_ANCHOR: {
        READ(text, text_anchor_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->text_anchor = v.value;
        break;
    }
    case GENERATED_STYLE_ID_DOMINANT_BASELINE: {
        READ(text, dominant_baseline_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->dominant_baseline = v.value;
        break;
    }
    case GENERATED_STYLE_ID_POINTER_EVENTS: {
        READ(text, pointer_events_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->pointer_events = v.value;
        break;
    }
    case GENERATED_STYLE_ID_MARKER_START:
    case GENERATED_STYLE_ID_MARKER_MID:
    case GENERATED_STYLE_ID_MARKER_END:
    case GENERATED_STYLE_ID_SVG_MASK: {
        READ(css_text, marker_ref_parse, STYLE_VALUE_ERROR_BAD_MARKER, bad_marker);
        switch (id) {
        case GENERATED_STYLE_ID_MARKER_START:
            rows_of(self)->marker_start = v.value;
            break;
        case GENERATED_STYLE_ID_MARKER_MID:
            rows_of(self)->marker_mid = v.value;
            break;
        case GENERATED_STYLE_ID_MARKER_END:
            rows_of(self)->marker_end = v.value;
            break;
        case GENERATED_STYLE_ID_SVG_MASK:
            rare_of(self)->svg_mask = v.value;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_MASK_TYPE: {
        READ(text, mask_type_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->mask_type = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FILTER: {
        READ(css_text, filter_list_parse, STYLE_VALUE_ERROR_BAD_FILTER, bad_filter);
        cold_of(self)->filter = v.value;
        break;
    }
    case GENERATED_STYLE_ID_COLOR_INTERPOLATION_FILTERS: {
        READ(text, color_interpolation_filters_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE,
             unknown_enum_value);
        rows_of(self)->color_interpolation_filters = v.value;
        break;
    }
    case GENERATED_STYLE_ID_MIX_BLEND_MODE: {
        READ(text, mix_blend_mode_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->mix_blend_mode = v.value;
        break;
    }
    case GENERATED_STYLE_ID_ISOLATION: {
        READ(text, isolation_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->isolation = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TEXT_TRANSFORM: {
        READ(text, text_transform_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->text_transform = v.value;
        break;
    }
    case GENERATED_STYLE_ID_BACKGROUND_IMAGE: {
        READ(css_text, background_image_parse, STYLE_VALUE_ERROR_BAD_BACKGROUND_IMAGE, bad_background_image);
        cold_of(self)->background_image = v.value;
        break;
    }
    case GENERATED_STYLE_ID_EXIT_ANIMATION: {
        READ_RESULT(struct animations, animations_parse, STYLE_VALUE_ERROR_BAD_ANIMATION, bad_animation);
        struct animation_error ending;
        if (!animations_validate_ending(&v, &ending)) {
            *error = (struct style_value_error){STYLE_VALUE_ERROR_BAD_ANIMATION, .bad_animation = {id}};
            return false;
        }
        rare_of(self)->exit_animation = v;
        break;
    }
    case GENERATED_STYLE_ID_APPEARANCE: {
        READ(text, appearance_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->appearance = v.value;
        break;
    }
    case GENERATED_STYLE_ID_DRAG_TIMELINE: {
        READ(css_text, drag_timeline_parse, STYLE_VALUE_ERROR_BAD_DRAG_TIMELINE, bad_drag_timeline);
        rare_of(self)->drag_timeline = v.value;
        break;
    }
    case GENERATED_STYLE_ID_ANIMATION_TIMELINE: {
        READ(css_text, animation_timeline_parse, STYLE_VALUE_ERROR_BAD_ANIMATION_TIMELINE,
             bad_animation_timeline);
        rare_of(self)->animation_timeline = v.value;
        break;
    }
    case GENERATED_STYLE_ID_ANIMATION_RANGE: {
        READ(css_text, animation_range_parse, STYLE_VALUE_ERROR_BAD_ANIMATION_RANGE, bad_animation_range);
        cold_of(self)->animation_range = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TIMELINE_SCOPE: {
        READ(css_text, timeline_scope_parse, STYLE_VALUE_ERROR_BAD_TIMELINE_SCOPE, bad_timeline_scope);
        rare_of(self)->timeline_scope = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TEXT_SHADOW: {
        READ(css_text, text_shadow_parse, STYLE_VALUE_ERROR_BAD_TEXT_SHADOW, bad_text_shadow);
        rows_of(self)->text_shadow = v.value;
        break;
    }
    case GENERATED_STYLE_ID_MASK_IMAGE: {
        READ(css_text, background_image_parse, STYLE_VALUE_ERROR_BAD_MASK_IMAGE, bad_mask_image);
        rare_of(self)->mask_image = v.value;
        break;
    }
    case GENERATED_STYLE_ID_CORNER_SHAPE: {
        READ(css_text, corner_shape_parse, STYLE_VALUE_ERROR_BAD_CORNER_SHAPE, bad_corner_shape);
        rare_of(self)->corner_shape = v.value;
        break;
    }
    case GENERATED_STYLE_ID_BACKGROUND_CLIP: {
        READ(text, background_clip_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->background_clip = v.value;
        break;
    }
    case GENERATED_STYLE_ID_ROTATE_AXIS: {
        READ(css_text, rotate_axis_parse, STYLE_VALUE_ERROR_BAD_ROTATE_AXIS, bad_rotate_axis);
        cold_of(self)->rotate_axis = v.value;
        break;
    }
    case GENERATED_STYLE_ID_BACKFACE_VISIBILITY: {
        READ(text, backface_visibility_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->backface_visibility = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SYMBOL_RENDERING: {
        READ(text, symbol_rendering_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->symbol_rendering = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SYMBOL_PALETTE: {
        READ(css_text, symbol_palette_parse, STYLE_VALUE_ERROR_BAD_SYMBOL_PALETTE, bad_symbol_palette);
        rows_of(self)->symbol_palette = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SYMBOL_EFFECT: {
        READ(text, symbol_effect_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->symbol_effect = v.value;
        break;
    }
    case GENERATED_STYLE_ID_PRESS_HAPTIC: {
        READ(text, press_haptic_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->press_haptic = v.value;
        break;
    }
    case GENERATED_STYLE_ID_CONTENT_TRANSITION: {
        READ(text, content_transition_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->content_transition = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT: {
        READ(text, scroll_edge_effect_parse_style, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->scroll_edge_effect = v.value;
        break;
    }
    case GENERATED_STYLE_ID_HOVER_EFFECT: {
        READ(text, hover_effect_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->hover_effect = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SMART_INVERT: {
        READ(text, smart_invert_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->smart_invert = v.value;
        break;
    }
    case GENERATED_STYLE_ID_BACKGROUND_ATTACHMENT: {
        READ(text, background_attachment_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->background_attachment = v.value;
        break;
    }
    case GENERATED_STYLE_ID_CURSOR:
    case GENERATED_STYLE_ID_PRESS_CURSOR: {
        READ(text, cursor_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        switch (id) {
        case GENERATED_STYLE_ID_CURSOR:
            rows_of(self)->cursor = v.value;
            break;
        case GENERATED_STYLE_ID_PRESS_CURSOR:
            cold_of(self)->press_cursor = v.value;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_RESIZE: {
        READ(text, resize_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->resize = v.value;
        break;
    }
    case GENERATED_STYLE_ID_USER_SELECT: {
        READ(text, user_select_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->user_select = v.value;
        break;
    }
    case GENERATED_STYLE_ID_ORDER: {
        int64_t v;
        TRY(style_value_int(value, id, INT32_MIN, INT32_MAX, &v, error));
        rows_of(self)->order = (int32_t)v;
        break;
    }
    case GENERATED_STYLE_ID_POSITION_AREA: {
        READ(text, position_area_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->position_area = v.value;
        break;
    }
    case GENERATED_STYLE_ID_HYPHENS: {
        READ(text, hyphens_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->hyphens = v.value;
        break;
    }
    case GENERATED_STYLE_ID_COLUMN_FILL: {
        READ(text, column_fill_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->column_fill = v.value;
        break;
    }
    case GENERATED_STYLE_ID_COLUMN_RULE_STYLE: {
        READ(text, column_rule_style_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->column_rule_style = v.value;
        break;
    }
    case GENERATED_STYLE_ID_BREAK_BEFORE:
    case GENERATED_STYLE_ID_BREAK_AFTER: {
        READ(text, break_between_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        switch (id) {
        case GENERATED_STYLE_ID_BREAK_BEFORE:
            rows_of(self)->break_before = v.value;
            break;
        case GENERATED_STYLE_ID_BREAK_AFTER:
            rows_of(self)->break_after = v.value;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_BREAK_INSIDE: {
        READ(text, break_inside_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->break_inside = v.value;
        break;
    }
    case GENERATED_STYLE_ID_DYNAMIC_RANGE_LIMIT: {
        READ(text, dynamic_range_limit_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->dynamic_range_limit = v.value;
        break;
    }
    case GENERATED_STYLE_ID_COLOR_SCHEME: {
        READ(text, color_scheme_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->color_scheme = v.value;
        break;
    }
    case GENERATED_STYLE_ID_ANIMATION_TRIGGER: {
        READ(text, animation_trigger_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rare_of(self)->animation_trigger = v.value;
        break;
    }
    case GENERATED_STYLE_ID_CONTROL_SIZE: {
        READ(text, control_size_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->control_size = v.value;
        break;
    }
    case GENERATED_STYLE_ID_CONTROL_CORNER_STYLE: {
        READ(text, control_corner_style_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->control_corner_style = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TEXT_BOX_TRIM: {
        READ(text, text_box_trim_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->text_box_trim = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TEXT_BOX_EDGE: {
        READ(text, text_box_edge_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->text_box_edge = v.value;
        break;
    }
    case GENERATED_STYLE_ID_OUTLINE_STYLE: {
        READ(text, outline_style_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->outline_style = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TEXT_WRAP_STYLE: {
        READ(text, text_wrap_style_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->text_wrap_style = v.value;
        break;
    }
    case GENERATED_STYLE_ID_POSITION_TRY_FALLBACKS: {
        READ(css_text, position_try_fallbacks_parse, STYLE_VALUE_ERROR_BAD_POSITION_TRY_FALLBACKS,
             bad_position_try_fallbacks);
        cold_of(self)->position_try_fallbacks = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FONT_VARIATION_SETTINGS: {
        READ(css_text, font_variations_parse, STYLE_VALUE_ERROR_BAD_FONT_VARIATIONS, bad_font_variations);
        rows_of(self)->font_variation_settings = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FONT_OPTICAL_SIZING: {
        READ(text, font_optical_sizing_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->font_optical_sizing = v.value;
        break;
    }
    case GENERATED_STYLE_ID_VERTICAL_ALIGN: {
        READ(text, vertical_align_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rare_of(self)->vertical_align = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FONT_SMOOTHING: {
        READ(text, font_smoothing_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->font_smoothing = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES: {
        READ(text, font_variant_ligatures_bits, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->font_variant_ligatures = v.value;
        break;
    }
    case GENERATED_STYLE_ID_TINT_ADJUSTMENT: {
        READ(text, tint_adjustment_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rare_of(self)->tint_adjustment = v.value;
        break;
    }
    case GENERATED_STYLE_ID_FONT_FEATURE_SETTINGS: {
        READ(css_text, font_features_parse, STYLE_VALUE_ERROR_BAD_FONT_FEATURES, bad_font_features);
        rows_of(self)->font_feature_settings = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SCROLL_TIMELINE_NAME:
    case GENERATED_STYLE_ID_VIEW_TIMELINE_NAME: {
        READ(css_text, timeline_name_parse, STYLE_VALUE_ERROR_BAD_TIMELINE_NAME, bad_timeline_name);
        switch (id) {
        case GENERATED_STYLE_ID_SCROLL_TIMELINE_NAME:
            rare_of(self)->scroll_timeline_name = v.value;
            break;
        case GENERATED_STYLE_ID_VIEW_TIMELINE_NAME:
            rare_of(self)->view_timeline_name = v.value;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_SCROLL_TIMELINE_AXIS:
    case GENERATED_STYLE_ID_VIEW_TIMELINE_AXIS: {
        READ(text, timeline_axis_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        switch (id) {
        case GENERATED_STYLE_ID_SCROLL_TIMELINE_AXIS:
            rare_of(self)->scroll_timeline_axis = v.value;
            break;
        case GENERATED_STYLE_ID_VIEW_TIMELINE_AXIS:
            rare_of(self)->view_timeline_axis = v.value;
            break;
        default:
            break;
        }
        break;
    }
    case GENERATED_STYLE_ID_VIEW_TIMELINE_INSET: {
        READ(css_text, view_timeline_inset_parse, STYLE_VALUE_ERROR_BAD_VIEW_TIMELINE_INSET,
             bad_view_timeline_inset);
        rare_of(self)->view_timeline_inset = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SCROLL_SNAP_STOP: {
        READ(text, scroll_snap_stop_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->scroll_snap_stop = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SAFE_AREA: {
        READ(text, storage_safe_area_bits, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rare_of(self)->safe_area = v.value;
        break;
    }
    case GENERATED_STYLE_ID_IMAGE_RENDERING: {
        READ(text, image_rendering_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rows_of(self)->image_rendering = v.value;
        break;
    }
    case GENERATED_STYLE_ID_CONTENT_VISIBILITY: {
        READ(text, content_visibility_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        rare_of(self)->content_visibility = v.value;
        break;
    }
    case GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT_HIDDEN: {
        READ(text, safe_area_edges_bits, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->scroll_edge_effect_hidden = v.value;
        break;
    }
    case GENERATED_STYLE_ID_WRITING_MODE: {
        READ(text, writing_mode_from_name, STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE, unknown_enum_value);
        cold_of(self)->writing_mode = v.value;
        break;
    }
    }
    relative_put(&self->relative, id, prepared.first);
    style_mask_set(&self->mask, id);
    return true;
}
