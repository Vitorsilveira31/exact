// Copies, equality and order of the types of style.h.
#include "style.h"

struct calc_comparison calc_comparison_clone(const struct calc_comparison *x) {
    struct calc_comparison copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int calc_comparison_compare(const struct calc_comparison *a, const struct calc_comparison *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : style_intern_value_u8_list_style_style_calc_entry_compare(a->value, b->value));
}
struct dimension dimension_clone(const struct dimension *x) {
    struct dimension copy = *x;
    switch (copy.kind) {
    case DIMENSION_COMPARE:
        copy.compare = calc_comparison_clone(&copy.compare);
        break;
    default:
        break;
    }
    return copy;
}
bool dimension_equal(const struct dimension *a, const struct dimension *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DIMENSION_INTRINSIC:
        return a->intrinsic == b->intrinsic;
    case DIMENSION_POINTS:
        return a->points == b->points;
    case DIMENSION_PERCENT:
        return a->percent == b->percent;
    case DIMENSION_CALC:
        return a->calc.percent == b->calc.percent && a->calc.pixels == b->calc.pixels;
    case DIMENSION_ENV:
        return a->env.edge == b->env.edge && a->env.fallback == b->env.fallback;
    case DIMENSION_REGION:
        return a->region.first == b->region.first && a->region.second == b->region.second && a->region.third == b->region.third;
    case DIMENSION_SEGMENT:
        return a->segment.first == b->segment.first && a->segment.second == b->segment.second && a->segment.third == b->segment.third && a->segment.fourth == b->segment.fourth;
    case DIMENSION_VIEWPORT:
        return a->viewport.unit == b->viewport.unit && a->viewport.value == b->viewport.value;
    case DIMENSION_COMPARE:
        return calc_comparison_equal(&a->compare, &b->compare);
    default:
        return true;
    }
}
int dimension_compare(const struct dimension *a, const struct dimension *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DIMENSION_INTRINSIC: {
        return (a->intrinsic > b->intrinsic) - (a->intrinsic < b->intrinsic);
    }
    case DIMENSION_POINTS: {
        return (a->points > b->points) - (a->points < b->points);
    }
    case DIMENSION_PERCENT: {
        return (a->percent > b->percent) - (a->percent < b->percent);
    }
    case DIMENSION_CALC: {
        int order = (a->calc.percent > b->calc.percent) - (a->calc.percent < b->calc.percent);
        return order ? order : (a->calc.pixels > b->calc.pixels) - (a->calc.pixels < b->calc.pixels);
    }
    case DIMENSION_ENV: {
        int order = (a->env.edge > b->env.edge) - (a->env.edge < b->env.edge);
        return order ? order : (a->env.fallback > b->env.fallback) - (a->env.fallback < b->env.fallback);
    }
    case DIMENSION_REGION: {
        int order = (a->region.first > b->region.first) - (a->region.first < b->region.first);
        if (!order) order = (a->region.second > b->region.second) - (a->region.second < b->region.second);
        return order ? order : (a->region.third > b->region.third) - (a->region.third < b->region.third);
    }
    case DIMENSION_SEGMENT: {
        int order = (a->segment.first > b->segment.first) - (a->segment.first < b->segment.first);
        if (!order) order = (a->segment.second > b->segment.second) - (a->segment.second < b->segment.second);
        if (!order) order = (a->segment.third > b->segment.third) - (a->segment.third < b->segment.third);
        return order ? order : (a->segment.fourth > b->segment.fourth) - (a->segment.fourth < b->segment.fourth);
    }
    case DIMENSION_VIEWPORT: {
        int order = (a->viewport.unit > b->viewport.unit) - (a->viewport.unit < b->viewport.unit);
        return order ? order : (a->viewport.value > b->viewport.value) - (a->viewport.value < b->viewport.value);
    }
    case DIMENSION_COMPARE: {
        return calc_comparison_compare(&a->compare, &b->compare);
    }
    default:
        return 0;
    }
}
struct style_color style_color_clone(struct style_color x) {
    return x;
}
bool style_color_equal(struct style_color a, struct style_color b) {
    return a.value == b.value;
}
int style_color_compare(struct style_color a, struct style_color b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct color_value color_value_clone(struct color_value x) {
    return x;
}
bool color_value_equal(struct color_value a, struct color_value b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case COLOR_VALUE_FIXED:
        return style_color_equal(a.fixed, b.fixed);
    case COLOR_VALUE_LIGHT_DARK:
        return style_color_equal(a.light_dark.light, b.light_dark.light) && style_color_equal(a.light_dark.dark, b.light_dark.dark);
    case COLOR_VALUE_ROLE:
        return a.role == b.role;
    case COLOR_VALUE_PLATFORM:
        return a.platform == b.platform;
    case COLOR_VALUE_WIDE:
        return a.wide == b.wide;
    case COLOR_VALUE_MOVING:
        return i16_x3_equal(&a.moving.offsets, &b.moving.offsets) && a.moving.count == b.moving.count;
    case COLOR_VALUE_PROFILED:
        return a.profiled == b.profiled;
    default:
        return true;
    }
}
int color_value_compare(struct color_value a, struct color_value b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case COLOR_VALUE_FIXED: {
        return style_color_compare(a.fixed, b.fixed);
    }
    case COLOR_VALUE_LIGHT_DARK: {
        int order = style_color_compare(a.light_dark.light, b.light_dark.light);
        return order ? order : style_color_compare(a.light_dark.dark, b.light_dark.dark);
    }
    case COLOR_VALUE_ROLE: {
        return (a.role > b.role) - (a.role < b.role);
    }
    case COLOR_VALUE_PLATFORM: {
        return (a.platform > b.platform) - (a.platform < b.platform);
    }
    case COLOR_VALUE_WIDE: {
        return (a.wide > b.wide) - (a.wide < b.wide);
    }
    case COLOR_VALUE_MOVING: {
        int order = i16_x3_compare(&a.moving.offsets, &b.moving.offsets);
        return order ? order : (a.moving.count > b.moving.count) - (a.moving.count < b.moving.count);
    }
    case COLOR_VALUE_PROFILED: {
        return (a.profiled > b.profiled) - (a.profiled < b.profiled);
    }
    default:
        return 0;
    }
}
struct color_value_option color_value_option_clone(struct color_value_option x) {
    return x;
}
bool color_value_option_equal(struct color_value_option a, struct color_value_option b) {
    return a.some == b.some && (!a.some || color_value_equal(a.value, b.value));
}
int color_value_option_compare(struct color_value_option a, struct color_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return color_value_compare(a.value, b.value);
}
struct line_height line_height_clone(struct line_height x) {
    return x;
}
bool line_height_equal(struct line_height a, struct line_height b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case LINE_HEIGHT_NUMBER:
        return a.number == b.number;
    case LINE_HEIGHT_LENGTH:
        return a.length == b.length;
    default:
        return true;
    }
}
int line_height_compare(struct line_height a, struct line_height b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case LINE_HEIGHT_NUMBER: {
        return (a.number > b.number) - (a.number < b.number);
    }
    case LINE_HEIGHT_LENGTH: {
        return (a.length > b.length) - (a.length < b.length);
    }
    default:
        return 0;
    }
}
struct paint_fallback paint_fallback_clone(struct paint_fallback x) {
    return x;
}
bool paint_fallback_equal(struct paint_fallback a, struct paint_fallback b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PAINT_FALLBACK_COLOR:
        return color_value_equal(a.color, b.color);
    default:
        return true;
    }
}
int paint_fallback_compare(struct paint_fallback a, struct paint_fallback b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PAINT_FALLBACK_COLOR: {
        return color_value_compare(a.color, b.color);
    }
    default:
        return 0;
    }
}
struct paint paint_clone(const struct paint *x) {
    return *x;
}
bool paint_equal(const struct paint *a, const struct paint *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PAINT_COLOR:
        return color_value_equal(a->color, b->color);
    case PAINT_URL:
        return slice_equal(a->url.url, b->url.url) && paint_fallback_equal(a->url.fallback, b->url.fallback);
    default:
        return true;
    }
}
int paint_compare(const struct paint *a, const struct paint *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PAINT_COLOR: {
        return color_value_compare(a->color, b->color);
    }
    case PAINT_URL: {
        int order = slice_compare(a->url.url, b->url.url);
        return order ? order : paint_fallback_compare(a->url.fallback, b->url.fallback);
    }
    default:
        return 0;
    }
}
struct dash_array dash_array_clone(const struct dash_array *x) {
    struct dash_array copy = *x;
    copy.value = f32_list_clone(copy.value);
    return copy;
}
bool dash_array_equal(const struct dash_array *a, const struct dash_array *b) {
    return f32_list_equal(a->value, b->value);
}
int dash_array_compare(const struct dash_array *a, const struct dash_array *b) {
    return f32_list_compare(a->value, b->value);
}
struct paint_order paint_order_clone(struct paint_order x) {
    return x;
}
bool paint_order_equal(struct paint_order a, struct paint_order b) {
    return u8_x3_equal(&a.value, &b.value);
}
int paint_order_compare(struct paint_order a, struct paint_order b) {
    return u8_x3_compare(&a.value, &b.value);
}
struct marker_ref marker_ref_clone(const struct marker_ref *x) {
    return *x;
}
bool marker_ref_equal(const struct marker_ref *a, const struct marker_ref *b) {
    return slice_option_equal(a->value, b->value);
}
int marker_ref_compare(const struct marker_ref *a, const struct marker_ref *b) {
    return slice_option_compare(a->value, b->value);
}
struct vec2 vec2_clone(struct vec2 x) {
    return x;
}
bool vec2_equal(struct vec2 a, struct vec2 b) {
    return a.x == b.x && a.y == b.y;
}
int vec2_compare(struct vec2 a, struct vec2 b) {
    int order = (a.x > b.x) - (a.x < b.x);
    return order ? order : (a.y > b.y) - (a.y < b.y);
}
struct glyph_shadow glyph_shadow_clone(const struct glyph_shadow *x) {
    return *x;
}
bool glyph_shadow_equal(const struct glyph_shadow *a, const struct glyph_shadow *b) {
    return color_value_option_equal(a->color, b->color) && vec2_equal(a->offset, b->offset) && a->blur == b->blur;
}
int glyph_shadow_compare(const struct glyph_shadow *a, const struct glyph_shadow *b) {
    int order = color_value_option_compare(a->color, b->color);
    if (!order) order = vec2_compare(a->offset, b->offset);
    return order ? order : (a->blur > b->blur) - (a->blur < b->blur);
}
struct glyph_shadow_option glyph_shadow_option_clone(struct glyph_shadow_option x) {
    return x;
}
bool glyph_shadow_option_equal(struct glyph_shadow_option a, struct glyph_shadow_option b) {
    return a.some == b.some && (!a.some || glyph_shadow_equal(&a.value, &b.value));
}
int glyph_shadow_option_compare(struct glyph_shadow_option a, struct glyph_shadow_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return glyph_shadow_compare(&a.value, &b.value);
}
struct text_shadow text_shadow_clone(const struct text_shadow *x) {
    return *x;
}
bool text_shadow_equal(const struct text_shadow *a, const struct text_shadow *b) {
    return glyph_shadow_option_equal(a->value, b->value);
}
int text_shadow_compare(const struct text_shadow *a, const struct text_shadow *b) {
    return glyph_shadow_option_compare(a->value, b->value);
}
struct color_value_list color_value_list_clone(struct color_value_list x) {
    struct color_value_list copy = COPY(x);
    return copy;
}
bool color_value_list_equal(struct color_value_list a, struct color_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(color_value_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int color_value_list_compare(struct color_value_list a, struct color_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = color_value_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct symbol_palette symbol_palette_clone(const struct symbol_palette *x) {
    struct symbol_palette copy = *x;
    copy.value = color_value_list_clone(copy.value);
    return copy;
}
bool symbol_palette_equal(const struct symbol_palette *a, const struct symbol_palette *b) {
    return color_value_list_equal(a->value, b->value);
}
int symbol_palette_compare(const struct symbol_palette *a, const struct symbol_palette *b) {
    return color_value_list_compare(a->value, b->value);
}
struct rare rare_clone(const struct rare *x) {
    struct rare copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int rare_compare(const struct rare *a, const struct rare *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : rare_rows_compare(a->value, b->value));
}
struct cold cold_clone(const struct cold *x) {
    struct cold copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int cold_compare(const struct cold *a, const struct cold *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : cold_rows_compare(a->value, b->value));
}
struct ordinary_rows ordinary_rows_clone(const struct ordinary_rows *x) {
    struct ordinary_rows copy = *x;
    copy.width = dimension_clone(&copy.width);
    copy.height = dimension_clone(&copy.height);
    copy.min_width = dimension_clone(&copy.min_width);
    copy.min_height = dimension_clone(&copy.min_height);
    copy.max_width = dimension_clone(&copy.max_width);
    copy.max_height = dimension_clone(&copy.max_height);
    copy.padding_top = dimension_clone(&copy.padding_top);
    copy.padding_right = dimension_clone(&copy.padding_right);
    copy.padding_bottom = dimension_clone(&copy.padding_bottom);
    copy.padding_left = dimension_clone(&copy.padding_left);
    copy.margin_top = dimension_clone(&copy.margin_top);
    copy.margin_right = dimension_clone(&copy.margin_right);
    copy.margin_bottom = dimension_clone(&copy.margin_bottom);
    copy.margin_left = dimension_clone(&copy.margin_left);
    copy.flex_basis = dimension_clone(&copy.flex_basis);
    copy.top = dimension_clone(&copy.top);
    copy.right = dimension_clone(&copy.right);
    copy.bottom = dimension_clone(&copy.bottom);
    copy.left = dimension_clone(&copy.left);
    copy.border_radius_top_left = dimension_clone(&copy.border_radius_top_left);
    copy.border_radius_top_right = dimension_clone(&copy.border_radius_top_right);
    copy.border_radius_bottom_right = dimension_clone(&copy.border_radius_bottom_right);
    copy.border_radius_bottom_left = dimension_clone(&copy.border_radius_bottom_left);
    copy.stroke_dasharray = dash_array_clone(&copy.stroke_dasharray);
    copy.symbol_palette = symbol_palette_clone(&copy.symbol_palette);
    copy.local_inset_top = dimension_clone(&copy.local_inset_top);
    copy.local_inset_right = dimension_clone(&copy.local_inset_right);
    copy.local_inset_bottom = dimension_clone(&copy.local_inset_bottom);
    copy.local_inset_left = dimension_clone(&copy.local_inset_left);
    copy.rare = rare_clone(&copy.rare);
    copy.cold = cold_clone(&copy.cold);
    return copy;
}
bool ordinary_rows_equal(const struct ordinary_rows *a, const struct ordinary_rows *b) {
    return dimension_equal(&a->width, &b->width) && dimension_equal(&a->height, &b->height) && dimension_equal(&a->min_width, &b->min_width) && dimension_equal(&a->min_height, &b->min_height) && dimension_equal(&a->max_width, &b->max_width) && dimension_equal(&a->max_height, &b->max_height) && dimension_equal(&a->padding_top, &b->padding_top) && dimension_equal(&a->padding_right, &b->padding_right) && dimension_equal(&a->padding_bottom, &b->padding_bottom) && dimension_equal(&a->padding_left, &b->padding_left) && dimension_equal(&a->margin_top, &b->margin_top) && dimension_equal(&a->margin_right, &b->margin_right) && dimension_equal(&a->margin_bottom, &b->margin_bottom) && dimension_equal(&a->margin_left, &b->margin_left) && a->flex_direction == b->flex_direction && a->flex_wrap == b->flex_wrap && a->justify_content == b->justify_content && a->align_items == b->align_items && a->align_self == b->align_self && a->align_content == b->align_content && a->flex_grow == b->flex_grow && a->flex_shrink == b->flex_shrink && dimension_equal(&a->flex_basis, &b->flex_basis) && a->position_type == b->position_type && dimension_equal(&a->top, &b->top) && dimension_equal(&a->right, &b->right) && dimension_equal(&a->bottom, &b->bottom) && dimension_equal(&a->left, &b->left) && a->row_gap == b->row_gap && a->column_gap == b->column_gap && a->display == b->display && a->box_sizing == b->box_sizing && a->overflow_x == b->overflow_x && a->overflow_y == b->overflow_y && a->grid_auto_flow == b->grid_auto_flow && a->justify_items == b->justify_items && a->direction == b->direction && a->border_width_top == b->border_width_top && a->border_width_right == b->border_width_right && a->border_width_bottom == b->border_width_bottom && a->border_width_left == b->border_width_left && color_value_option_equal(a->background_color, b->background_color) && a->opacity == b->opacity && dimension_equal(&a->border_radius_top_left, &b->border_radius_top_left) && dimension_equal(&a->border_radius_top_right, &b->border_radius_top_right) && dimension_equal(&a->border_radius_bottom_right, &b->border_radius_bottom_right) && dimension_equal(&a->border_radius_bottom_left, &b->border_radius_bottom_left) && color_value_option_equal(a->caret_color, b->caret_color) && a->font_size == b->font_size && a->font_weight == b->font_weight && a->font_style == b->font_style && a->font_family == b->font_family && a->text_align == b->text_align && line_height_equal(a->line_height, b->line_height) && a->letter_spacing == b->letter_spacing && a->text_decoration_line == b->text_decoration_line && a->font_variant_numeric == b->font_variant_numeric && a->line_clamp == b->line_clamp && color_value_equal(a->text_color, b->text_color) && a->white_space == b->white_space && a->field_sizing == b->field_sizing && a->overflow_wrap == b->overflow_wrap && a->border_style_top == b->border_style_top && a->border_style_right == b->border_style_right && a->border_style_bottom == b->border_style_bottom && a->border_style_left == b->border_style_left && a->wrap_flow == b->wrap_flow && a->shape_margin == b->shape_margin && a->interpolate_size == b->interpolate_size && paint_equal(&a->fill, &b->fill) && paint_equal(&a->stroke, &b->stroke) && a->stroke_width == b->stroke_width && a->stroke_linecap == b->stroke_linecap && a->stroke_linejoin == b->stroke_linejoin && a->stroke_miterlimit == b->stroke_miterlimit && dash_array_equal(&a->stroke_dasharray, &b->stroke_dasharray) && a->stroke_dashoffset == b->stroke_dashoffset && a->fill_opacity == b->fill_opacity && a->stroke_opacity == b->stroke_opacity && a->fill_rule == b->fill_rule && a->visibility == b->visibility && paint_order_equal(a->paint_order, b->paint_order) && a->clip_rule == b->clip_rule && a->text_anchor == b->text_anchor && a->dominant_baseline == b->dominant_baseline && a->pointer_events == b->pointer_events && marker_ref_equal(&a->marker_start, &b->marker_start) && marker_ref_equal(&a->marker_mid, &b->marker_mid) && marker_ref_equal(&a->marker_end, &b->marker_end) && a->color_interpolation_filters == b->color_interpolation_filters && a->text_transform == b->text_transform && color_value_option_equal(a->accent_color, b->accent_color) && a->appearance == b->appearance && text_shadow_equal(&a->text_shadow, &b->text_shadow) && a->text_stroke_width == b->text_stroke_width && color_value_option_equal(a->text_stroke_color, b->text_stroke_color) && a->symbol_rendering == b->symbol_rendering && symbol_palette_equal(&a->symbol_palette, &b->symbol_palette) && a->cursor == b->cursor && a->order == b->order && a->text_indent == b->text_indent && a->hyphens == b->hyphens && a->column_count == b->column_count && a->column_fill == b->column_fill && a->widows == b->widows && a->orphans == b->orphans && a->break_before == b->break_before && a->break_after == b->break_after && a->break_inside == b->break_inside && a->dynamic_range_limit == b->dynamic_range_limit && a->color_scheme == b->color_scheme && a->control_size == b->control_size && a->text_box_trim == b->text_box_trim && a->text_box_edge == b->text_box_edge && a->outline_style == b->outline_style && a->text_wrap_style == b->text_wrap_style && a->mode == b->mode && a->font_stretch == b->font_stretch && font_variations_equal(&a->font_variation_settings, &b->font_variation_settings) && a->font_optical_sizing == b->font_optical_sizing && a->font_smoothing == b->font_smoothing && a->font_variant_ligatures == b->font_variant_ligatures && font_features_equal(&a->font_feature_settings, &b->font_feature_settings) && dimension_equal(&a->local_inset_top, &b->local_inset_top) && dimension_equal(&a->local_inset_right, &b->local_inset_right) && dimension_equal(&a->local_inset_bottom, &b->local_inset_bottom) && dimension_equal(&a->local_inset_left, &b->local_inset_left) && a->image_rendering == b->image_rendering && rare_equal(&a->rare, &b->rare) && cold_equal(&a->cold, &b->cold);
}
int ordinary_rows_compare(const struct ordinary_rows *a, const struct ordinary_rows *b) {
    int order = dimension_compare(&a->width, &b->width);
    if (!order) order = dimension_compare(&a->height, &b->height);
    if (!order) order = dimension_compare(&a->min_width, &b->min_width);
    if (!order) order = dimension_compare(&a->min_height, &b->min_height);
    if (!order) order = dimension_compare(&a->max_width, &b->max_width);
    if (!order) order = dimension_compare(&a->max_height, &b->max_height);
    if (!order) order = dimension_compare(&a->padding_top, &b->padding_top);
    if (!order) order = dimension_compare(&a->padding_right, &b->padding_right);
    if (!order) order = dimension_compare(&a->padding_bottom, &b->padding_bottom);
    if (!order) order = dimension_compare(&a->padding_left, &b->padding_left);
    if (!order) order = dimension_compare(&a->margin_top, &b->margin_top);
    if (!order) order = dimension_compare(&a->margin_right, &b->margin_right);
    if (!order) order = dimension_compare(&a->margin_bottom, &b->margin_bottom);
    if (!order) order = dimension_compare(&a->margin_left, &b->margin_left);
    if (!order) order = (a->flex_direction > b->flex_direction) - (a->flex_direction < b->flex_direction);
    if (!order) order = (a->flex_wrap > b->flex_wrap) - (a->flex_wrap < b->flex_wrap);
    if (!order) order = (a->justify_content > b->justify_content) - (a->justify_content < b->justify_content);
    if (!order) order = (a->align_items > b->align_items) - (a->align_items < b->align_items);
    if (!order) order = (a->align_self > b->align_self) - (a->align_self < b->align_self);
    if (!order) order = (a->align_content > b->align_content) - (a->align_content < b->align_content);
    if (!order) order = (a->flex_grow > b->flex_grow) - (a->flex_grow < b->flex_grow);
    if (!order) order = (a->flex_shrink > b->flex_shrink) - (a->flex_shrink < b->flex_shrink);
    if (!order) order = dimension_compare(&a->flex_basis, &b->flex_basis);
    if (!order) order = (a->position_type > b->position_type) - (a->position_type < b->position_type);
    if (!order) order = dimension_compare(&a->top, &b->top);
    if (!order) order = dimension_compare(&a->right, &b->right);
    if (!order) order = dimension_compare(&a->bottom, &b->bottom);
    if (!order) order = dimension_compare(&a->left, &b->left);
    if (!order) order = (a->row_gap > b->row_gap) - (a->row_gap < b->row_gap);
    if (!order) order = (a->column_gap > b->column_gap) - (a->column_gap < b->column_gap);
    if (!order) order = (a->display > b->display) - (a->display < b->display);
    if (!order) order = (a->box_sizing > b->box_sizing) - (a->box_sizing < b->box_sizing);
    if (!order) order = (a->overflow_x > b->overflow_x) - (a->overflow_x < b->overflow_x);
    if (!order) order = (a->overflow_y > b->overflow_y) - (a->overflow_y < b->overflow_y);
    if (!order) order = (a->grid_auto_flow > b->grid_auto_flow) - (a->grid_auto_flow < b->grid_auto_flow);
    if (!order) order = (a->justify_items > b->justify_items) - (a->justify_items < b->justify_items);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->border_width_top > b->border_width_top) - (a->border_width_top < b->border_width_top);
    if (!order) order = (a->border_width_right > b->border_width_right) - (a->border_width_right < b->border_width_right);
    if (!order) order = (a->border_width_bottom > b->border_width_bottom) - (a->border_width_bottom < b->border_width_bottom);
    if (!order) order = (a->border_width_left > b->border_width_left) - (a->border_width_left < b->border_width_left);
    if (!order) order = color_value_option_compare(a->background_color, b->background_color);
    if (!order) order = (a->opacity > b->opacity) - (a->opacity < b->opacity);
    if (!order) order = dimension_compare(&a->border_radius_top_left, &b->border_radius_top_left);
    if (!order) order = dimension_compare(&a->border_radius_top_right, &b->border_radius_top_right);
    if (!order) order = dimension_compare(&a->border_radius_bottom_right, &b->border_radius_bottom_right);
    if (!order) order = dimension_compare(&a->border_radius_bottom_left, &b->border_radius_bottom_left);
    if (!order) order = color_value_option_compare(a->caret_color, b->caret_color);
    if (!order) order = (a->font_size > b->font_size) - (a->font_size < b->font_size);
    if (!order) order = (a->font_weight > b->font_weight) - (a->font_weight < b->font_weight);
    if (!order) order = (a->font_style > b->font_style) - (a->font_style < b->font_style);
    if (!order) order = (a->font_family > b->font_family) - (a->font_family < b->font_family);
    if (!order) order = (a->text_align > b->text_align) - (a->text_align < b->text_align);
    if (!order) order = line_height_compare(a->line_height, b->line_height);
    if (!order) order = (a->letter_spacing > b->letter_spacing) - (a->letter_spacing < b->letter_spacing);
    if (!order) order = (a->text_decoration_line > b->text_decoration_line) - (a->text_decoration_line < b->text_decoration_line);
    if (!order) order = (a->font_variant_numeric > b->font_variant_numeric) - (a->font_variant_numeric < b->font_variant_numeric);
    if (!order) order = (a->line_clamp > b->line_clamp) - (a->line_clamp < b->line_clamp);
    if (!order) order = color_value_compare(a->text_color, b->text_color);
    if (!order) order = (a->white_space > b->white_space) - (a->white_space < b->white_space);
    if (!order) order = (a->field_sizing > b->field_sizing) - (a->field_sizing < b->field_sizing);
    if (!order) order = (a->overflow_wrap > b->overflow_wrap) - (a->overflow_wrap < b->overflow_wrap);
    if (!order) order = (a->border_style_top > b->border_style_top) - (a->border_style_top < b->border_style_top);
    if (!order) order = (a->border_style_right > b->border_style_right) - (a->border_style_right < b->border_style_right);
    if (!order) order = (a->border_style_bottom > b->border_style_bottom) - (a->border_style_bottom < b->border_style_bottom);
    if (!order) order = (a->border_style_left > b->border_style_left) - (a->border_style_left < b->border_style_left);
    if (!order) order = (a->wrap_flow > b->wrap_flow) - (a->wrap_flow < b->wrap_flow);
    if (!order) order = (a->shape_margin > b->shape_margin) - (a->shape_margin < b->shape_margin);
    if (!order) order = (a->interpolate_size > b->interpolate_size) - (a->interpolate_size < b->interpolate_size);
    if (!order) order = paint_compare(&a->fill, &b->fill);
    if (!order) order = paint_compare(&a->stroke, &b->stroke);
    if (!order) order = (a->stroke_width > b->stroke_width) - (a->stroke_width < b->stroke_width);
    if (!order) order = (a->stroke_linecap > b->stroke_linecap) - (a->stroke_linecap < b->stroke_linecap);
    if (!order) order = (a->stroke_linejoin > b->stroke_linejoin) - (a->stroke_linejoin < b->stroke_linejoin);
    if (!order) order = (a->stroke_miterlimit > b->stroke_miterlimit) - (a->stroke_miterlimit < b->stroke_miterlimit);
    if (!order) order = dash_array_compare(&a->stroke_dasharray, &b->stroke_dasharray);
    if (!order) order = (a->stroke_dashoffset > b->stroke_dashoffset) - (a->stroke_dashoffset < b->stroke_dashoffset);
    if (!order) order = (a->fill_opacity > b->fill_opacity) - (a->fill_opacity < b->fill_opacity);
    if (!order) order = (a->stroke_opacity > b->stroke_opacity) - (a->stroke_opacity < b->stroke_opacity);
    if (!order) order = (a->fill_rule > b->fill_rule) - (a->fill_rule < b->fill_rule);
    if (!order) order = (a->visibility > b->visibility) - (a->visibility < b->visibility);
    if (!order) order = paint_order_compare(a->paint_order, b->paint_order);
    if (!order) order = (a->clip_rule > b->clip_rule) - (a->clip_rule < b->clip_rule);
    if (!order) order = (a->text_anchor > b->text_anchor) - (a->text_anchor < b->text_anchor);
    if (!order) order = (a->dominant_baseline > b->dominant_baseline) - (a->dominant_baseline < b->dominant_baseline);
    if (!order) order = (a->pointer_events > b->pointer_events) - (a->pointer_events < b->pointer_events);
    if (!order) order = marker_ref_compare(&a->marker_start, &b->marker_start);
    if (!order) order = marker_ref_compare(&a->marker_mid, &b->marker_mid);
    if (!order) order = marker_ref_compare(&a->marker_end, &b->marker_end);
    if (!order) order = (a->color_interpolation_filters > b->color_interpolation_filters) - (a->color_interpolation_filters < b->color_interpolation_filters);
    if (!order) order = (a->text_transform > b->text_transform) - (a->text_transform < b->text_transform);
    if (!order) order = color_value_option_compare(a->accent_color, b->accent_color);
    if (!order) order = (a->appearance > b->appearance) - (a->appearance < b->appearance);
    if (!order) order = text_shadow_compare(&a->text_shadow, &b->text_shadow);
    if (!order) order = (a->text_stroke_width > b->text_stroke_width) - (a->text_stroke_width < b->text_stroke_width);
    if (!order) order = color_value_option_compare(a->text_stroke_color, b->text_stroke_color);
    if (!order) order = (a->symbol_rendering > b->symbol_rendering) - (a->symbol_rendering < b->symbol_rendering);
    if (!order) order = symbol_palette_compare(&a->symbol_palette, &b->symbol_palette);
    if (!order) order = (a->cursor > b->cursor) - (a->cursor < b->cursor);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    if (!order) order = (a->text_indent > b->text_indent) - (a->text_indent < b->text_indent);
    if (!order) order = (a->hyphens > b->hyphens) - (a->hyphens < b->hyphens);
    if (!order) order = (a->column_count > b->column_count) - (a->column_count < b->column_count);
    if (!order) order = (a->column_fill > b->column_fill) - (a->column_fill < b->column_fill);
    if (!order) order = (a->widows > b->widows) - (a->widows < b->widows);
    if (!order) order = (a->orphans > b->orphans) - (a->orphans < b->orphans);
    if (!order) order = (a->break_before > b->break_before) - (a->break_before < b->break_before);
    if (!order) order = (a->break_after > b->break_after) - (a->break_after < b->break_after);
    if (!order) order = (a->break_inside > b->break_inside) - (a->break_inside < b->break_inside);
    if (!order) order = (a->dynamic_range_limit > b->dynamic_range_limit) - (a->dynamic_range_limit < b->dynamic_range_limit);
    if (!order) order = (a->color_scheme > b->color_scheme) - (a->color_scheme < b->color_scheme);
    if (!order) order = (a->control_size > b->control_size) - (a->control_size < b->control_size);
    if (!order) order = (a->text_box_trim > b->text_box_trim) - (a->text_box_trim < b->text_box_trim);
    if (!order) order = (a->text_box_edge > b->text_box_edge) - (a->text_box_edge < b->text_box_edge);
    if (!order) order = (a->outline_style > b->outline_style) - (a->outline_style < b->outline_style);
    if (!order) order = (a->text_wrap_style > b->text_wrap_style) - (a->text_wrap_style < b->text_wrap_style);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = (a->font_stretch > b->font_stretch) - (a->font_stretch < b->font_stretch);
    if (!order) order = font_variations_compare(&a->font_variation_settings, &b->font_variation_settings);
    if (!order) order = (a->font_optical_sizing > b->font_optical_sizing) - (a->font_optical_sizing < b->font_optical_sizing);
    if (!order) order = (a->font_smoothing > b->font_smoothing) - (a->font_smoothing < b->font_smoothing);
    if (!order) order = (a->font_variant_ligatures > b->font_variant_ligatures) - (a->font_variant_ligatures < b->font_variant_ligatures);
    if (!order) order = font_features_compare(&a->font_feature_settings, &b->font_feature_settings);
    if (!order) order = dimension_compare(&a->local_inset_top, &b->local_inset_top);
    if (!order) order = dimension_compare(&a->local_inset_right, &b->local_inset_right);
    if (!order) order = dimension_compare(&a->local_inset_bottom, &b->local_inset_bottom);
    if (!order) order = dimension_compare(&a->local_inset_left, &b->local_inset_left);
    if (!order) order = (a->image_rendering > b->image_rendering) - (a->image_rendering < b->image_rendering);
    if (!order) order = rare_compare(&a->rare, &b->rare);
    return order ? order : cold_compare(&a->cold, &b->cold);
}
struct aspect_ratio aspect_ratio_clone(struct aspect_ratio x) {
    return x;
}
bool aspect_ratio_equal(struct aspect_ratio a, struct aspect_ratio b) {
    return a.auto_ == b.auto_ && f32_x2_option_equal(a.ratio, b.ratio);
}
int aspect_ratio_compare(struct aspect_ratio a, struct aspect_ratio b) {
    int order = (a.auto_ > b.auto_) - (a.auto_ < b.auto_);
    return order ? order : f32_x2_option_compare(a.ratio, b.ratio);
}
struct grid_track_component_list grid_track_component_list_clone(struct grid_track_component_list x) {
    struct grid_track_component_list copy = COPY(x);
    EACH (item, copy) *item = grid_track_component_clone(item);
    return copy;
}
bool grid_track_component_list_equal(struct grid_track_component_list a, struct grid_track_component_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(grid_track_component_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int grid_track_component_list_compare(struct grid_track_component_list a, struct grid_track_component_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = grid_track_component_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct grid_tracks grid_tracks_clone(const struct grid_tracks *x) {
    struct grid_tracks copy = *x;
#if !EXACT_WASM
    copy.components = grid_track_component_list_clone(copy.components);
    copy.line_names = slice_list_list_clone(copy.line_names);
#endif
    return copy;
}
bool grid_tracks_equal(const struct grid_tracks *a, const struct grid_tracks *b) {
    return true
#if !EXACT_WASM
        && grid_track_component_list_equal(a->components, b->components)
        && slice_list_list_equal(a->line_names, b->line_names)
#endif
        && slice_equal(a->css, b->css)
#if EXACT_WASM
        && a->finite == b->finite
        && a->valid == b->valid
#endif
        ;
}
int grid_tracks_compare(const struct grid_tracks *a, const struct grid_tracks *b) {
    int order = 0;
#if !EXACT_WASM
    if (!order) order = grid_track_component_list_compare(a->components, b->components);
    if (!order) order = slice_list_list_compare(a->line_names, b->line_names);
#endif
    if (!order) order = slice_compare(a->css, b->css);
#if EXACT_WASM
    if (!order) order = (a->finite > b->finite) - (a->finite < b->finite);
    if (!order) order = (a->valid > b->valid) - (a->valid < b->valid);
#endif
    return order;
}
struct grid_line grid_line_clone(const struct grid_line *x) {
    return *x;
}
bool grid_line_equal(const struct grid_line *a, const struct grid_line *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRID_LINE_LINE:
        return a->line == b->line;
    case GRID_LINE_NAMED_LINE:
        return slice_equal(a->named_line.name, b->named_line.name) && a->named_line.line == b->named_line.line;
    case GRID_LINE_SPAN:
        return a->span == b->span;
    case GRID_LINE_NAMED_SPAN:
        return slice_equal(a->named_span.name, b->named_span.name) && a->named_span.count == b->named_span.count;
    default:
        return true;
    }
}
int grid_line_compare(const struct grid_line *a, const struct grid_line *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRID_LINE_LINE: {
        return (a->line > b->line) - (a->line < b->line);
    }
    case GRID_LINE_NAMED_LINE: {
        int order = slice_compare(a->named_line.name, b->named_line.name);
        return order ? order : (a->named_line.line > b->named_line.line) - (a->named_line.line < b->named_line.line);
    }
    case GRID_LINE_SPAN: {
        return (a->span > b->span) - (a->span < b->span);
    }
    case GRID_LINE_NAMED_SPAN: {
        int order = slice_compare(a->named_span.name, b->named_span.name);
        return order ? order : (a->named_span.count > b->named_span.count) - (a->named_span.count < b->named_span.count);
    }
    default:
        return 0;
    }
}
struct grid_placement grid_placement_clone(const struct grid_placement *x) {
    return *x;
}
bool grid_placement_equal(const struct grid_placement *a, const struct grid_placement *b) {
    (void)a;
    (void)b;
    return true
#if !EXACT_WASM
        && grid_line_equal(&a->start, &b->start)
        && grid_line_equal(&a->end, &b->end)
#else
        && slice_equal(a->css, b->css)
        && a->valid == b->valid
#endif
        ;
}
int grid_placement_compare(const struct grid_placement *a, const struct grid_placement *b) {
    (void)a;
    (void)b;
    int order = 0;
#if !EXACT_WASM
    if (!order) order = grid_line_compare(&a->start, &b->start);
    if (!order) order = grid_line_compare(&a->end, &b->end);
#else
    if (!order) order = slice_compare(a->css, b->css);
    if (!order) order = (a->valid > b->valid) - (a->valid < b->valid);
#endif
    return order;
}
struct clip clip_clone(const struct clip *x) {
    struct clip copy = *x;
    switch (copy.kind) {
    case CLIP_PATH:
        copy.path.commands = scalar_f32_list_pair_list_clone(copy.path.commands);
        break;
    case CLIP_SHAPE:
        copy.shape = copy.shape ? BOX(css_shape_clone(copy.shape)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool clip_equal(const struct clip *a, const struct clip *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CLIP_URL:
        return slice_equal(a->url, b->url);
    case CLIP_PATH:
        return a->path.rule == b->path.rule && scalar_f32_list_pair_list_equal(a->path.commands, b->path.commands);
    case CLIP_SHAPE:
        return (a->shape == b->shape || (a->shape && b->shape && css_shape_equal(a->shape, b->shape)));
    default:
        return true;
    }
}
int clip_compare(const struct clip *a, const struct clip *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CLIP_URL: {
        return slice_compare(a->url, b->url);
    }
    case CLIP_PATH: {
        int order = (a->path.rule > b->path.rule) - (a->path.rule < b->path.rule);
        return order ? order : scalar_f32_list_pair_list_compare(a->path.commands, b->path.commands);
    }
    case CLIP_SHAPE: {
        return (!a->shape || !b->shape ? !!a->shape - !!b->shape : css_shape_compare(a->shape, b->shape));
    }
    default:
        return 0;
    }
}
struct clip_path clip_path_clone(const struct clip_path *x) {
    struct clip_path copy = *x;
    copy.value = clip_clone(&copy.value);
    return copy;
}
bool clip_path_equal(const struct clip_path *a, const struct clip_path *b) {
    return clip_equal(&a->value, &b->value);
}
int clip_path_compare(const struct clip_path *a, const struct clip_path *b) {
    return clip_compare(&a->value, &b->value);
}
struct shape_length shape_length_clone(struct shape_length x) {
    return x;
}
bool shape_length_equal(struct shape_length a, struct shape_length b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SHAPE_LENGTH_PX:
        return a.px == b.px;
    case SHAPE_LENGTH_PERCENT:
        return a.percent == b.percent;
    default:
        return true;
    }
}
int shape_length_compare(struct shape_length a, struct shape_length b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SHAPE_LENGTH_PX: {
        return (a.px > b.px) - (a.px < b.px);
    }
    case SHAPE_LENGTH_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    default:
        return 0;
    }
}
struct shape_radius shape_radius_clone(struct shape_radius x) {
    return x;
}
bool shape_radius_equal(struct shape_radius a, struct shape_radius b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SHAPE_RADIUS_LENGTH:
        return shape_length_equal(a.length, b.length);
    default:
        return true;
    }
}
int shape_radius_compare(struct shape_radius a, struct shape_radius b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SHAPE_RADIUS_LENGTH: {
        return shape_length_compare(a.length, b.length);
    }
    default:
        return 0;
    }
}
struct shape_length_x2 shape_length_x2_clone(const struct shape_length_x2 *x) {
    return *x;
}
bool shape_length_x2_equal(const struct shape_length_x2 *a, const struct shape_length_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shape_length_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int shape_length_x2_compare(const struct shape_length_x2 *a, const struct shape_length_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shape_length_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shape_radius_x2 shape_radius_x2_clone(const struct shape_radius_x2 *x) {
    return *x;
}
bool shape_radius_x2_equal(const struct shape_radius_x2 *a, const struct shape_radius_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shape_radius_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int shape_radius_x2_compare(const struct shape_radius_x2 *a, const struct shape_radius_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shape_radius_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shape_length_x4 shape_length_x4_clone(const struct shape_length_x4 *x) {
    return *x;
}
bool shape_length_x4_equal(const struct shape_length_x4 *a, const struct shape_length_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(shape_length_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int shape_length_x4_compare(const struct shape_length_x4 *a, const struct shape_length_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = shape_length_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shape_length_shape_length_pair_list shape_length_shape_length_pair_list_clone(struct shape_length_shape_length_pair_list x) {
    struct shape_length_shape_length_pair_list copy = COPY(x);
    return copy;
}
bool shape_length_shape_length_pair_list_equal(struct shape_length_shape_length_pair_list a, struct shape_length_shape_length_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shape_length_shape_length_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int shape_length_shape_length_pair_list_compare(struct shape_length_shape_length_pair_list a, struct shape_length_shape_length_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shape_length_shape_length_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct basic_shape basic_shape_clone(const struct basic_shape *x) {
    struct basic_shape copy = *x;
    switch (copy.kind) {
    case BASIC_SHAPE_POLYGON:
        copy.polygon.points = shape_length_shape_length_pair_list_clone(copy.polygon.points);
        break;
    default:
        break;
    }
    return copy;
}
bool basic_shape_equal(const struct basic_shape *a, const struct basic_shape *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BASIC_SHAPE_CIRCLE:
        return shape_radius_equal(a->circle.radius, b->circle.radius) && shape_length_x2_equal(&a->circle.position, &b->circle.position);
    case BASIC_SHAPE_ELLIPSE:
        return shape_radius_x2_equal(&a->ellipse.radii, &b->ellipse.radii) && shape_length_x2_equal(&a->ellipse.position, &b->ellipse.position);
    case BASIC_SHAPE_INSET:
        return shape_length_x4_equal(&a->inset.edges, &b->inset.edges) && shape_length_equal(a->inset.radius, b->inset.radius);
    case BASIC_SHAPE_POLYGON:
        return shape_length_shape_length_pair_list_equal(a->polygon.points, b->polygon.points) && a->polygon.evenodd == b->polygon.evenodd;
    default:
        return true;
    }
}
int basic_shape_compare(const struct basic_shape *a, const struct basic_shape *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BASIC_SHAPE_CIRCLE: {
        int order = shape_radius_compare(a->circle.radius, b->circle.radius);
        return order ? order : shape_length_x2_compare(&a->circle.position, &b->circle.position);
    }
    case BASIC_SHAPE_ELLIPSE: {
        int order = shape_radius_x2_compare(&a->ellipse.radii, &b->ellipse.radii);
        return order ? order : shape_length_x2_compare(&a->ellipse.position, &b->ellipse.position);
    }
    case BASIC_SHAPE_INSET: {
        int order = shape_length_x4_compare(&a->inset.edges, &b->inset.edges);
        return order ? order : shape_length_compare(a->inset.radius, b->inset.radius);
    }
    case BASIC_SHAPE_POLYGON: {
        int order = shape_length_shape_length_pair_list_compare(a->polygon.points, b->polygon.points);
        return order ? order : (a->polygon.evenodd > b->polygon.evenodd) - (a->polygon.evenodd < b->polygon.evenodd);
    }
    default:
        return 0;
    }
}
struct shape_outside shape_outside_clone(const struct shape_outside *x) {
    struct shape_outside copy = *x;
    copy.value = basic_shape_clone(&copy.value);
    return copy;
}
bool shape_outside_equal(const struct shape_outside *a, const struct shape_outside *b) {
    return basic_shape_equal(&a->value, &b->value);
}
int shape_outside_compare(const struct shape_outside *a, const struct shape_outside *b) {
    return basic_shape_compare(&a->value, &b->value);
}
struct drag_timeline drag_timeline_clone(const struct drag_timeline *x) {
    return *x;
}
bool drag_timeline_equal(const struct drag_timeline *a, const struct drag_timeline *b) {
    return slice_option_equal(a->name, b->name) && a->axis == b->axis;
}
int drag_timeline_compare(const struct drag_timeline *a, const struct drag_timeline *b) {
    int order = slice_option_compare(a->name, b->name);
    return order ? order : (a->axis > b->axis) - (a->axis < b->axis);
}
struct drag_timeline drag_timeline_default(void) {
    return (struct drag_timeline){.axis = STYLE_TIMELINE_AXIS_Y};
}
struct animation_timeline animation_timeline_clone(const struct animation_timeline *x) {
    return *x;
}
bool animation_timeline_equal(const struct animation_timeline *a, const struct animation_timeline *b) {
    return slice_option_equal(a->value, b->value);
}
int animation_timeline_compare(const struct animation_timeline *a, const struct animation_timeline *b) {
    return slice_option_compare(a->value, b->value);
}
struct timeline_scope timeline_scope_clone(const struct timeline_scope *x) {
    return *x;
}
bool timeline_scope_equal(const struct timeline_scope *a, const struct timeline_scope *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TIMELINE_SCOPE_NAMES:
        return slice_equal(a->names, b->names);
    default:
        return true;
    }
}
int timeline_scope_compare(const struct timeline_scope *a, const struct timeline_scope *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TIMELINE_SCOPE_NAMES: {
        return slice_compare(a->names, b->names);
    }
    default:
        return 0;
    }
}
struct gradient_list gradient_list_clone(struct gradient_list x) {
    struct gradient_list copy = COPY(x);
    EACH (item, copy) *item = gradient_clone(item);
    return copy;
}
bool gradient_list_equal(struct gradient_list a, struct gradient_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gradient_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int gradient_list_compare(struct gradient_list a, struct gradient_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gradient_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct background_image background_image_clone(const struct background_image *x) {
    struct background_image copy = *x;
    copy.value = gradient_list_clone(copy.value);
    return copy;
}
bool background_image_equal(const struct background_image *a, const struct background_image *b) {
    return gradient_list_equal(a->value, b->value);
}
int background_image_compare(const struct background_image *a, const struct background_image *b) {
    return gradient_list_compare(a->value, b->value);
}
struct corner corner_clone(struct corner x) {
    return x;
}
bool corner_equal(struct corner a, struct corner b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CORNER_SUPERELLIPSE:
        return a.superellipse == b.superellipse;
    default:
        return true;
    }
}
int corner_compare(struct corner a, struct corner b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CORNER_SUPERELLIPSE: {
        return (a.superellipse > b.superellipse) - (a.superellipse < b.superellipse);
    }
    default:
        return 0;
    }
}
struct corner_x4 corner_x4_clone(const struct corner_x4 *x) {
    return *x;
}
bool corner_x4_equal(const struct corner_x4 *a, const struct corner_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(corner_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int corner_x4_compare(const struct corner_x4 *a, const struct corner_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = corner_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct corner_shape corner_shape_clone(const struct corner_shape *x) {
    return *x;
}
bool corner_shape_equal(const struct corner_shape *a, const struct corner_shape *b) {
    return corner_x4_equal(&a->value, &b->value);
}
int corner_shape_compare(const struct corner_shape *a, const struct corner_shape *b) {
    return corner_x4_compare(&a->value, &b->value);
}
struct transform_origin transform_origin_clone(const struct transform_origin *x) {
    struct transform_origin copy = *x;
    copy.x = dimension_clone(&copy.x);
    copy.y = dimension_clone(&copy.y);
    return copy;
}
bool transform_origin_equal(const struct transform_origin *a, const struct transform_origin *b) {
    return dimension_equal(&a->x, &b->x) && dimension_equal(&a->y, &b->y);
}
int transform_origin_compare(const struct transform_origin *a, const struct transform_origin *b) {
    int order = dimension_compare(&a->x, &b->x);
    return order ? order : dimension_compare(&a->y, &b->y);
}
struct timeline_name timeline_name_clone(const struct timeline_name *x) {
    return *x;
}
bool timeline_name_equal(const struct timeline_name *a, const struct timeline_name *b) {
    return slice_option_equal(a->value, b->value);
}
int timeline_name_compare(const struct timeline_name *a, const struct timeline_name *b) {
    return slice_option_compare(a->value, b->value);
}
struct range_offset range_offset_clone(struct range_offset x) {
    return x;
}
bool range_offset_equal(struct range_offset a, struct range_offset b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case RANGE_OFFSET_PX:
        return a.px == b.px;
    case RANGE_OFFSET_PERCENT:
        return a.percent == b.percent;
    default:
        return true;
    }
}
int range_offset_compare(struct range_offset a, struct range_offset b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case RANGE_OFFSET_PX: {
        return (a.px > b.px) - (a.px < b.px);
    }
    case RANGE_OFFSET_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    default:
        return 0;
    }
}
struct range_offset_option range_offset_option_clone(struct range_offset_option x) {
    return x;
}
bool range_offset_option_equal(struct range_offset_option a, struct range_offset_option b) {
    return a.some == b.some && (!a.some || range_offset_equal(a.value, b.value));
}
int range_offset_option_compare(struct range_offset_option a, struct range_offset_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return range_offset_compare(a.value, b.value);
}
struct range_offset_option_x2 range_offset_option_x2_clone(const struct range_offset_option_x2 *x) {
    return *x;
}
bool range_offset_option_x2_equal(const struct range_offset_option_x2 *a, const struct range_offset_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(range_offset_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int range_offset_option_x2_compare(const struct range_offset_option_x2 *a, const struct range_offset_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = range_offset_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct view_timeline_inset view_timeline_inset_clone(const struct view_timeline_inset *x) {
    return *x;
}
bool view_timeline_inset_equal(const struct view_timeline_inset *a, const struct view_timeline_inset *b) {
    return range_offset_option_x2_equal(&a->value, &b->value);
}
int view_timeline_inset_compare(const struct view_timeline_inset *a, const struct view_timeline_inset *b) {
    return range_offset_option_x2_compare(&a->value, &b->value);
}
struct rare_rows rare_rows_clone(const struct rare_rows *x) {
    struct rare_rows copy = *x;
    copy.grid_template_columns = grid_tracks_clone(&copy.grid_template_columns);
    copy.grid_template_rows = grid_tracks_clone(&copy.grid_template_rows);
    copy.clip_path = clip_path_clone(&copy.clip_path);
    copy.shape_outside = shape_outside_clone(&copy.shape_outside);
    copy.exit_animation = animations_clone(&copy.exit_animation);
    copy.layout_transition = transitions_clone(&copy.layout_transition);
    copy.mask_image = background_image_clone(&copy.mask_image);
    copy.perspective_origin = transform_origin_clone(&copy.perspective_origin);
    copy.column_width = dimension_clone(&copy.column_width);
    copy.scroll_padding_top = dimension_clone(&copy.scroll_padding_top);
    copy.scroll_padding_right = dimension_clone(&copy.scroll_padding_right);
    copy.scroll_padding_bottom = dimension_clone(&copy.scroll_padding_bottom);
    copy.scroll_padding_left = dimension_clone(&copy.scroll_padding_left);
    copy.scroll_margin_top = dimension_clone(&copy.scroll_margin_top);
    copy.scroll_margin_right = dimension_clone(&copy.scroll_margin_right);
    copy.scroll_margin_bottom = dimension_clone(&copy.scroll_margin_bottom);
    copy.scroll_margin_left = dimension_clone(&copy.scroll_margin_left);
    copy.baseline_shift = dimension_clone(&copy.baseline_shift);
    copy.hit_slop_top = dimension_clone(&copy.hit_slop_top);
    copy.hit_slop_right = dimension_clone(&copy.hit_slop_right);
    copy.hit_slop_bottom = dimension_clone(&copy.hit_slop_bottom);
    copy.hit_slop_left = dimension_clone(&copy.hit_slop_left);
    copy.inset_block_start = dimension_clone(&copy.inset_block_start);
    copy.inset_block_end = dimension_clone(&copy.inset_block_end);
    copy.inset_inline_start = dimension_clone(&copy.inset_inline_start);
    copy.inset_inline_end = dimension_clone(&copy.inset_inline_end);
    copy.contain_intrinsic_height = dimension_clone(&copy.contain_intrinsic_height);
    copy.padding_inline_start = dimension_clone(&copy.padding_inline_start);
    copy.padding_inline_end = dimension_clone(&copy.padding_inline_end);
    copy.margin_inline_start = dimension_clone(&copy.margin_inline_start);
    copy.margin_inline_end = dimension_clone(&copy.margin_inline_end);
    return copy;
}
bool rare_rows_equal(const struct rare_rows *a, const struct rare_rows *b) {
    return aspect_ratio_equal(a->aspect_ratio, b->aspect_ratio) && grid_tracks_equal(&a->grid_template_columns, &b->grid_template_columns) && grid_tracks_equal(&a->grid_template_rows, &b->grid_template_rows) && grid_placement_equal(&a->grid_column, &b->grid_column) && grid_placement_equal(&a->grid_row, &b->grid_row) && clip_path_equal(&a->clip_path, &b->clip_path) && shape_outside_equal(&a->shape_outside, &b->shape_outside) && paint_equal(&a->stop_color, &b->stop_color) && a->stop_opacity == b->stop_opacity && marker_ref_equal(&a->svg_mask, &b->svg_mask) && paint_equal(&a->flood_color, &b->flood_color) && a->flood_opacity == b->flood_opacity && paint_equal(&a->lighting_color, &b->lighting_color) && animations_equal(&a->exit_animation, &b->exit_animation) && transitions_equal(&a->layout_transition, &b->layout_transition) && drag_timeline_equal(&a->drag_timeline, &b->drag_timeline) && animation_timeline_equal(&a->animation_timeline, &b->animation_timeline) && timeline_scope_equal(&a->timeline_scope, &b->timeline_scope) && background_image_equal(&a->mask_image, &b->mask_image) && corner_shape_equal(&a->corner_shape, &b->corner_shape) && transform_origin_equal(&a->perspective_origin, &b->perspective_origin) && dimension_equal(&a->column_width, &b->column_width) && a->animation_trigger == b->animation_trigger && dimension_equal(&a->scroll_padding_top, &b->scroll_padding_top) && dimension_equal(&a->scroll_padding_right, &b->scroll_padding_right) && dimension_equal(&a->scroll_padding_bottom, &b->scroll_padding_bottom) && dimension_equal(&a->scroll_padding_left, &b->scroll_padding_left) && color_value_equal(a->placeholder_color, b->placeholder_color) && dimension_equal(&a->scroll_margin_top, &b->scroll_margin_top) && dimension_equal(&a->scroll_margin_right, &b->scroll_margin_right) && dimension_equal(&a->scroll_margin_bottom, &b->scroll_margin_bottom) && dimension_equal(&a->scroll_margin_left, &b->scroll_margin_left) && a->zoom == b->zoom && a->vertical_align == b->vertical_align && dimension_equal(&a->baseline_shift, &b->baseline_shift) && a->border_spacing == b->border_spacing && a->outline_width == b->outline_width && color_value_option_equal(a->outline_color, b->outline_color) && a->outline_offset == b->outline_offset && a->tint_adjustment == b->tint_adjustment && dimension_equal(&a->hit_slop_top, &b->hit_slop_top) && dimension_equal(&a->hit_slop_right, &b->hit_slop_right) && dimension_equal(&a->hit_slop_bottom, &b->hit_slop_bottom) && dimension_equal(&a->hit_slop_left, &b->hit_slop_left) && color_value_equal(a->glass_tint, b->glass_tint) && timeline_name_equal(&a->scroll_timeline_name, &b->scroll_timeline_name) && a->scroll_timeline_axis == b->scroll_timeline_axis && timeline_name_equal(&a->view_timeline_name, &b->view_timeline_name) && a->view_timeline_axis == b->view_timeline_axis && view_timeline_inset_equal(&a->view_timeline_inset, &b->view_timeline_inset) && a->safe_area == b->safe_area && dimension_equal(&a->inset_block_start, &b->inset_block_start) && dimension_equal(&a->inset_block_end, &b->inset_block_end) && dimension_equal(&a->inset_inline_start, &b->inset_inline_start) && dimension_equal(&a->inset_inline_end, &b->inset_inline_end) && a->content_visibility == b->content_visibility && dimension_equal(&a->contain_intrinsic_height, &b->contain_intrinsic_height) && dimension_equal(&a->padding_inline_start, &b->padding_inline_start) && dimension_equal(&a->padding_inline_end, &b->padding_inline_end) && dimension_equal(&a->margin_inline_start, &b->margin_inline_start) && dimension_equal(&a->margin_inline_end, &b->margin_inline_end);
}
int rare_rows_compare(const struct rare_rows *a, const struct rare_rows *b) {
    int order = aspect_ratio_compare(a->aspect_ratio, b->aspect_ratio);
    if (!order) order = grid_tracks_compare(&a->grid_template_columns, &b->grid_template_columns);
    if (!order) order = grid_tracks_compare(&a->grid_template_rows, &b->grid_template_rows);
    if (!order) order = grid_placement_compare(&a->grid_column, &b->grid_column);
    if (!order) order = grid_placement_compare(&a->grid_row, &b->grid_row);
    if (!order) order = clip_path_compare(&a->clip_path, &b->clip_path);
    if (!order) order = shape_outside_compare(&a->shape_outside, &b->shape_outside);
    if (!order) order = paint_compare(&a->stop_color, &b->stop_color);
    if (!order) order = (a->stop_opacity > b->stop_opacity) - (a->stop_opacity < b->stop_opacity);
    if (!order) order = marker_ref_compare(&a->svg_mask, &b->svg_mask);
    if (!order) order = paint_compare(&a->flood_color, &b->flood_color);
    if (!order) order = (a->flood_opacity > b->flood_opacity) - (a->flood_opacity < b->flood_opacity);
    if (!order) order = paint_compare(&a->lighting_color, &b->lighting_color);
    if (!order) order = animations_compare(&a->exit_animation, &b->exit_animation);
    if (!order) order = transitions_compare(&a->layout_transition, &b->layout_transition);
    if (!order) order = drag_timeline_compare(&a->drag_timeline, &b->drag_timeline);
    if (!order) order = animation_timeline_compare(&a->animation_timeline, &b->animation_timeline);
    if (!order) order = timeline_scope_compare(&a->timeline_scope, &b->timeline_scope);
    if (!order) order = background_image_compare(&a->mask_image, &b->mask_image);
    if (!order) order = corner_shape_compare(&a->corner_shape, &b->corner_shape);
    if (!order) order = transform_origin_compare(&a->perspective_origin, &b->perspective_origin);
    if (!order) order = dimension_compare(&a->column_width, &b->column_width);
    if (!order) order = (a->animation_trigger > b->animation_trigger) - (a->animation_trigger < b->animation_trigger);
    if (!order) order = dimension_compare(&a->scroll_padding_top, &b->scroll_padding_top);
    if (!order) order = dimension_compare(&a->scroll_padding_right, &b->scroll_padding_right);
    if (!order) order = dimension_compare(&a->scroll_padding_bottom, &b->scroll_padding_bottom);
    if (!order) order = dimension_compare(&a->scroll_padding_left, &b->scroll_padding_left);
    if (!order) order = color_value_compare(a->placeholder_color, b->placeholder_color);
    if (!order) order = dimension_compare(&a->scroll_margin_top, &b->scroll_margin_top);
    if (!order) order = dimension_compare(&a->scroll_margin_right, &b->scroll_margin_right);
    if (!order) order = dimension_compare(&a->scroll_margin_bottom, &b->scroll_margin_bottom);
    if (!order) order = dimension_compare(&a->scroll_margin_left, &b->scroll_margin_left);
    if (!order) order = (a->zoom > b->zoom) - (a->zoom < b->zoom);
    if (!order) order = (a->vertical_align > b->vertical_align) - (a->vertical_align < b->vertical_align);
    if (!order) order = dimension_compare(&a->baseline_shift, &b->baseline_shift);
    if (!order) order = (a->border_spacing > b->border_spacing) - (a->border_spacing < b->border_spacing);
    if (!order) order = (a->outline_width > b->outline_width) - (a->outline_width < b->outline_width);
    if (!order) order = color_value_option_compare(a->outline_color, b->outline_color);
    if (!order) order = (a->outline_offset > b->outline_offset) - (a->outline_offset < b->outline_offset);
    if (!order) order = (a->tint_adjustment > b->tint_adjustment) - (a->tint_adjustment < b->tint_adjustment);
    if (!order) order = dimension_compare(&a->hit_slop_top, &b->hit_slop_top);
    if (!order) order = dimension_compare(&a->hit_slop_right, &b->hit_slop_right);
    if (!order) order = dimension_compare(&a->hit_slop_bottom, &b->hit_slop_bottom);
    if (!order) order = dimension_compare(&a->hit_slop_left, &b->hit_slop_left);
    if (!order) order = color_value_compare(a->glass_tint, b->glass_tint);
    if (!order) order = timeline_name_compare(&a->scroll_timeline_name, &b->scroll_timeline_name);
    if (!order) order = (a->scroll_timeline_axis > b->scroll_timeline_axis) - (a->scroll_timeline_axis < b->scroll_timeline_axis);
    if (!order) order = timeline_name_compare(&a->view_timeline_name, &b->view_timeline_name);
    if (!order) order = (a->view_timeline_axis > b->view_timeline_axis) - (a->view_timeline_axis < b->view_timeline_axis);
    if (!order) order = view_timeline_inset_compare(&a->view_timeline_inset, &b->view_timeline_inset);
    if (!order) order = (a->safe_area > b->safe_area) - (a->safe_area < b->safe_area);
    if (!order) order = dimension_compare(&a->inset_block_start, &b->inset_block_start);
    if (!order) order = dimension_compare(&a->inset_block_end, &b->inset_block_end);
    if (!order) order = dimension_compare(&a->inset_inline_start, &b->inset_inline_start);
    if (!order) order = dimension_compare(&a->inset_inline_end, &b->inset_inline_end);
    if (!order) order = (a->content_visibility > b->content_visibility) - (a->content_visibility < b->content_visibility);
    if (!order) order = dimension_compare(&a->contain_intrinsic_height, &b->contain_intrinsic_height);
    if (!order) order = dimension_compare(&a->padding_inline_start, &b->padding_inline_start);
    if (!order) order = dimension_compare(&a->padding_inline_end, &b->padding_inline_end);
    if (!order) order = dimension_compare(&a->margin_inline_start, &b->margin_inline_start);
    return order ? order : dimension_compare(&a->margin_inline_end, &b->margin_inline_end);
}
struct box_shadow_list box_shadow_list_clone(struct box_shadow_list x) {
    struct box_shadow_list copy = COPY(x);
    return copy;
}
bool box_shadow_list_equal(struct box_shadow_list a, struct box_shadow_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(box_shadow_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int box_shadow_list_compare(struct box_shadow_list a, struct box_shadow_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = box_shadow_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct box_shadows box_shadows_clone(const struct box_shadows *x) {
    struct box_shadows copy = *x;
    copy.value = box_shadow_list_clone(copy.value);
    return copy;
}
bool box_shadows_equal(const struct box_shadows *a, const struct box_shadows *b) {
    return box_shadow_list_equal(a->value, b->value);
}
int box_shadows_compare(const struct box_shadows *a, const struct box_shadows *b) {
    return box_shadow_list_compare(a->value, b->value);
}
struct backdrop_op_list backdrop_op_list_clone(struct backdrop_op_list x) {
    struct backdrop_op_list copy = COPY(x);
    return copy;
}
bool backdrop_op_list_equal(struct backdrop_op_list a, struct backdrop_op_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(backdrop_op_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int backdrop_op_list_compare(struct backdrop_op_list a, struct backdrop_op_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = backdrop_op_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct backdrop_filter backdrop_filter_clone(const struct backdrop_filter *x) {
    struct backdrop_filter copy = *x;
    copy.value = backdrop_op_list_clone(copy.value);
    return copy;
}
bool backdrop_filter_equal(const struct backdrop_filter *a, const struct backdrop_filter *b) {
    return backdrop_op_list_equal(a->value, b->value);
}
int backdrop_filter_compare(const struct backdrop_filter *a, const struct backdrop_filter *b) {
    return backdrop_op_list_compare(a->value, b->value);
}
struct filter_fn_list filter_fn_list_clone(struct filter_fn_list x) {
    struct filter_fn_list copy = COPY(x);
    return copy;
}
bool filter_fn_list_equal(struct filter_fn_list a, struct filter_fn_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(filter_fn_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int filter_fn_list_compare(struct filter_fn_list a, struct filter_fn_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = filter_fn_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct filter_list filter_list_clone(const struct filter_list *x) {
    struct filter_list copy = *x;
    copy.value = filter_fn_list_clone(copy.value);
    return copy;
}
bool filter_list_equal(const struct filter_list *a, const struct filter_list *b) {
    return filter_fn_list_equal(a->value, b->value);
}
int filter_list_compare(const struct filter_list *a, const struct filter_list *b) {
    return filter_fn_list_compare(a->value, b->value);
}
struct range_name_option range_name_option_clone(struct range_name_option x) {
    return x;
}
bool range_name_option_equal(struct range_name_option a, struct range_name_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int range_name_option_compare(struct range_name_option a, struct range_name_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct range_edge range_edge_clone(struct range_edge x) {
    return x;
}
bool range_edge_equal(struct range_edge a, struct range_edge b) {
    return range_name_option_equal(a.name, b.name) && range_offset_equal(a.offset, b.offset);
}
int range_edge_compare(struct range_edge a, struct range_edge b) {
    int order = range_name_option_compare(a.name, b.name);
    return order ? order : range_offset_compare(a.offset, b.offset);
}
struct range_edge_x2 range_edge_x2_clone(const struct range_edge_x2 *x) {
    return *x;
}
bool range_edge_x2_equal(const struct range_edge_x2 *a, const struct range_edge_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(range_edge_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int range_edge_x2_compare(const struct range_edge_x2 *a, const struct range_edge_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = range_edge_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct range_edge_x2_option range_edge_x2_option_clone(struct range_edge_x2_option x) {
    return x;
}
bool range_edge_x2_option_equal(struct range_edge_x2_option a, struct range_edge_x2_option b) {
    return a.some == b.some && (!a.some || range_edge_x2_equal(&a.value, &b.value));
}
int range_edge_x2_option_compare(struct range_edge_x2_option a, struct range_edge_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return range_edge_x2_compare(&a.value, &b.value);
}
struct animation_range animation_range_clone(const struct animation_range *x) {
    return *x;
}
bool animation_range_equal(const struct animation_range *a, const struct animation_range *b) {
    return range_edge_x2_option_equal(a->value, b->value);
}
int animation_range_compare(const struct animation_range *a, const struct animation_range *b) {
    return range_edge_x2_option_compare(a->value, b->value);
}
struct rotate_axis rotate_axis_clone(struct rotate_axis x) {
    return x;
}
bool rotate_axis_equal(struct rotate_axis a, struct rotate_axis b) {
    return f32_x3_equal(&a.value, &b.value);
}
int rotate_axis_compare(struct rotate_axis a, struct rotate_axis b) {
    return f32_x3_compare(&a.value, &b.value);
}
struct position_try_fallbacks position_try_fallbacks_clone(const struct position_try_fallbacks *x) {
    struct position_try_fallbacks copy = *x;
    copy.value = slice_list_list_clone(copy.value);
    return copy;
}
bool position_try_fallbacks_equal(const struct position_try_fallbacks *a, const struct position_try_fallbacks *b) {
    return slice_list_list_equal(a->value, b->value);
}
int position_try_fallbacks_compare(const struct position_try_fallbacks *a, const struct position_try_fallbacks *b) {
    return slice_list_list_compare(a->value, b->value);
}
struct cold_rows cold_rows_clone(const struct cold_rows *x) {
    struct cold_rows copy = *x;
    copy.box_shadow = box_shadows_clone(&copy.box_shadow);
    copy.backdrop_filter = backdrop_filter_clone(&copy.backdrop_filter);
    copy.transition = transitions_clone(&copy.transition);
    copy.cx = dimension_clone(&copy.cx);
    copy.cy = dimension_clone(&copy.cy);
    copy.r = dimension_clone(&copy.r);
    copy.x = dimension_clone(&copy.x);
    copy.y = dimension_clone(&copy.y);
    copy.rx = dimension_clone(&copy.rx);
    copy.ry = dimension_clone(&copy.ry);
    copy.transform = transform_list_clone(&copy.transform);
    copy.transform_origin = transform_origin_clone(&copy.transform_origin);
    copy.filter = filter_list_clone(&copy.filter);
    copy.background_image = background_image_clone(&copy.background_image);
    copy.position_try_fallbacks = position_try_fallbacks_clone(&copy.position_try_fallbacks);
    return copy;
}
bool cold_rows_equal(const struct cold_rows *a, const struct cold_rows *b) {
    return i32_option_equal(a->z_index, b->z_index) && color_value_option_equal(a->border_color_top, b->border_color_top) && color_value_option_equal(a->border_color_right, b->border_color_right) && color_value_option_equal(a->border_color_bottom, b->border_color_bottom) && color_value_option_equal(a->border_color_left, b->border_color_left) && box_shadows_equal(&a->box_shadow, &b->box_shadow) && backdrop_filter_equal(&a->backdrop_filter, &b->backdrop_filter) && vec2_equal(a->translate, b->translate) && vec2_equal(a->scale, b->scale) && a->rotate == b->rotate && a->object_fit == b->object_fit && a->text_overflow == b->text_overflow && transitions_equal(&a->transition, &b->transition) && a->overscroll_behavior_x == b->overscroll_behavior_x && a->overscroll_behavior_y == b->overscroll_behavior_y && a->scroll_snap_type == b->scroll_snap_type && a->scroll_snap_align == b->scroll_snap_align && a->touch_action == b->touch_action && a->scrollbar_width == b->scrollbar_width && color_value_option_equal(a->tint_color, b->tint_color) && a->scroll_behavior == b->scroll_behavior && dimension_equal(&a->cx, &b->cx) && dimension_equal(&a->cy, &b->cy) && dimension_equal(&a->r, &b->r) && dimension_equal(&a->x, &b->x) && dimension_equal(&a->y, &b->y) && dimension_equal(&a->rx, &b->rx) && dimension_equal(&a->ry, &b->ry) && transform_list_equal(&a->transform, &b->transform) && transform_origin_equal(&a->transform_origin, &b->transform_origin) && a->transform_box == b->transform_box && a->vector_effect == b->vector_effect && a->mask_type == b->mask_type && filter_list_equal(&a->filter, &b->filter) && a->mix_blend_mode == b->mix_blend_mode && a->isolation == b->isolation && background_image_equal(&a->background_image, &b->background_image) && a->press_scale == b->press_scale && animation_range_equal(&a->animation_range, &b->animation_range) && a->background_clip == b->background_clip && rotate_axis_equal(a->rotate_axis, b->rotate_axis) && a->translate_z == b->translate_z && a->perspective == b->perspective && a->backface_visibility == b->backface_visibility && a->symbol_value == b->symbol_value && a->symbol_effect == b->symbol_effect && a->press_haptic == b->press_haptic && a->content_transition == b->content_transition && a->scroll_edge_effect == b->scroll_edge_effect && a->hover_effect == b->hover_effect && a->smart_invert == b->smart_invert && a->background_attachment == b->background_attachment && a->resize == b->resize && a->user_select == b->user_select && a->position_area == b->position_area && vec2_equal(a->translate_percent, b->translate_percent) && a->column_rule_width == b->column_rule_width && a->column_rule_style == b->column_rule_style && color_value_option_equal(a->column_rule_color, b->column_rule_color) && a->control_corner_style == b->control_corner_style && a->fit == b->fit && position_try_fallbacks_equal(&a->position_try_fallbacks, &b->position_try_fallbacks) && a->press_opacity == b->press_opacity && color_value_equal(a->press_background_color, b->press_background_color) && color_value_equal(a->press_color, b->press_color) && a->press_opacity_to == b->press_opacity_to && vec2_equal(a->translate_velocity, b->translate_velocity) && a->scroll_snap_stop == b->scroll_snap_stop && a->press_cursor == b->press_cursor && a->scroll_edge_effect_hidden == b->scroll_edge_effect_hidden && a->writing_mode == b->writing_mode;
}
int cold_rows_compare(const struct cold_rows *a, const struct cold_rows *b) {
    int order = i32_option_compare(a->z_index, b->z_index);
    if (!order) order = color_value_option_compare(a->border_color_top, b->border_color_top);
    if (!order) order = color_value_option_compare(a->border_color_right, b->border_color_right);
    if (!order) order = color_value_option_compare(a->border_color_bottom, b->border_color_bottom);
    if (!order) order = color_value_option_compare(a->border_color_left, b->border_color_left);
    if (!order) order = box_shadows_compare(&a->box_shadow, &b->box_shadow);
    if (!order) order = backdrop_filter_compare(&a->backdrop_filter, &b->backdrop_filter);
    if (!order) order = vec2_compare(a->translate, b->translate);
    if (!order) order = vec2_compare(a->scale, b->scale);
    if (!order) order = (a->rotate > b->rotate) - (a->rotate < b->rotate);
    if (!order) order = (a->object_fit > b->object_fit) - (a->object_fit < b->object_fit);
    if (!order) order = (a->text_overflow > b->text_overflow) - (a->text_overflow < b->text_overflow);
    if (!order) order = transitions_compare(&a->transition, &b->transition);
    if (!order) order = (a->overscroll_behavior_x > b->overscroll_behavior_x) - (a->overscroll_behavior_x < b->overscroll_behavior_x);
    if (!order) order = (a->overscroll_behavior_y > b->overscroll_behavior_y) - (a->overscroll_behavior_y < b->overscroll_behavior_y);
    if (!order) order = (a->scroll_snap_type > b->scroll_snap_type) - (a->scroll_snap_type < b->scroll_snap_type);
    if (!order) order = (a->scroll_snap_align > b->scroll_snap_align) - (a->scroll_snap_align < b->scroll_snap_align);
    if (!order) order = (a->touch_action > b->touch_action) - (a->touch_action < b->touch_action);
    if (!order) order = (a->scrollbar_width > b->scrollbar_width) - (a->scrollbar_width < b->scrollbar_width);
    if (!order) order = color_value_option_compare(a->tint_color, b->tint_color);
    if (!order) order = (a->scroll_behavior > b->scroll_behavior) - (a->scroll_behavior < b->scroll_behavior);
    if (!order) order = dimension_compare(&a->cx, &b->cx);
    if (!order) order = dimension_compare(&a->cy, &b->cy);
    if (!order) order = dimension_compare(&a->r, &b->r);
    if (!order) order = dimension_compare(&a->x, &b->x);
    if (!order) order = dimension_compare(&a->y, &b->y);
    if (!order) order = dimension_compare(&a->rx, &b->rx);
    if (!order) order = dimension_compare(&a->ry, &b->ry);
    if (!order) order = transform_list_compare(&a->transform, &b->transform);
    if (!order) order = transform_origin_compare(&a->transform_origin, &b->transform_origin);
    if (!order) order = (a->transform_box > b->transform_box) - (a->transform_box < b->transform_box);
    if (!order) order = (a->vector_effect > b->vector_effect) - (a->vector_effect < b->vector_effect);
    if (!order) order = (a->mask_type > b->mask_type) - (a->mask_type < b->mask_type);
    if (!order) order = filter_list_compare(&a->filter, &b->filter);
    if (!order) order = (a->mix_blend_mode > b->mix_blend_mode) - (a->mix_blend_mode < b->mix_blend_mode);
    if (!order) order = (a->isolation > b->isolation) - (a->isolation < b->isolation);
    if (!order) order = background_image_compare(&a->background_image, &b->background_image);
    if (!order) order = (a->press_scale > b->press_scale) - (a->press_scale < b->press_scale);
    if (!order) order = animation_range_compare(&a->animation_range, &b->animation_range);
    if (!order) order = (a->background_clip > b->background_clip) - (a->background_clip < b->background_clip);
    if (!order) order = rotate_axis_compare(a->rotate_axis, b->rotate_axis);
    if (!order) order = (a->translate_z > b->translate_z) - (a->translate_z < b->translate_z);
    if (!order) order = (a->perspective > b->perspective) - (a->perspective < b->perspective);
    if (!order) order = (a->backface_visibility > b->backface_visibility) - (a->backface_visibility < b->backface_visibility);
    if (!order) order = (a->symbol_value > b->symbol_value) - (a->symbol_value < b->symbol_value);
    if (!order) order = (a->symbol_effect > b->symbol_effect) - (a->symbol_effect < b->symbol_effect);
    if (!order) order = (a->press_haptic > b->press_haptic) - (a->press_haptic < b->press_haptic);
    if (!order) order = (a->content_transition > b->content_transition) - (a->content_transition < b->content_transition);
    if (!order) order = (a->scroll_edge_effect > b->scroll_edge_effect) - (a->scroll_edge_effect < b->scroll_edge_effect);
    if (!order) order = (a->hover_effect > b->hover_effect) - (a->hover_effect < b->hover_effect);
    if (!order) order = (a->smart_invert > b->smart_invert) - (a->smart_invert < b->smart_invert);
    if (!order) order = (a->background_attachment > b->background_attachment) - (a->background_attachment < b->background_attachment);
    if (!order) order = (a->resize > b->resize) - (a->resize < b->resize);
    if (!order) order = (a->user_select > b->user_select) - (a->user_select < b->user_select);
    if (!order) order = (a->position_area > b->position_area) - (a->position_area < b->position_area);
    if (!order) order = vec2_compare(a->translate_percent, b->translate_percent);
    if (!order) order = (a->column_rule_width > b->column_rule_width) - (a->column_rule_width < b->column_rule_width);
    if (!order) order = (a->column_rule_style > b->column_rule_style) - (a->column_rule_style < b->column_rule_style);
    if (!order) order = color_value_option_compare(a->column_rule_color, b->column_rule_color);
    if (!order) order = (a->control_corner_style > b->control_corner_style) - (a->control_corner_style < b->control_corner_style);
    if (!order) order = (a->fit > b->fit) - (a->fit < b->fit);
    if (!order) order = position_try_fallbacks_compare(&a->position_try_fallbacks, &b->position_try_fallbacks);
    if (!order) order = (a->press_opacity > b->press_opacity) - (a->press_opacity < b->press_opacity);
    if (!order) order = color_value_compare(a->press_background_color, b->press_background_color);
    if (!order) order = color_value_compare(a->press_color, b->press_color);
    if (!order) order = (a->press_opacity_to > b->press_opacity_to) - (a->press_opacity_to < b->press_opacity_to);
    if (!order) order = vec2_compare(a->translate_velocity, b->translate_velocity);
    if (!order) order = (a->scroll_snap_stop > b->scroll_snap_stop) - (a->scroll_snap_stop < b->scroll_snap_stop);
    if (!order) order = (a->press_cursor > b->press_cursor) - (a->press_cursor < b->press_cursor);
    if (!order) order = (a->scroll_edge_effect_hidden > b->scroll_edge_effect_hidden) - (a->scroll_edge_effect_hidden < b->scroll_edge_effect_hidden);
    return order ? order : (a->writing_mode > b->writing_mode) - (a->writing_mode < b->writing_mode);
}
struct animation_declaration animation_declaration_clone(const struct animation_declaration *x) {
    struct animation_declaration copy = *x;
    copy.rows = SHARE(copy.rows);
    return copy;
}
int animation_declaration_compare(const struct animation_declaration *a, const struct animation_declaration *b) {
    return (!a->rows || !b->rows ? !!a->rows - !!b->rows : animations_compare(a->rows, b->rows));
}
struct ordinary ordinary_clone(const struct ordinary *x) {
    struct ordinary copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int ordinary_compare(const struct ordinary *a, const struct ordinary *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : ordinary_rows_compare(a->value, b->value));
}
struct generated_style_id_relative_unit_f32_triple_list generated_style_id_relative_unit_f32_triple_list_clone(struct generated_style_id_relative_unit_f32_triple_list x) {
    struct generated_style_id_relative_unit_f32_triple_list copy = COPY(x);
    EACH (item, copy) *item = generated_style_id_relative_unit_f32_triple_clone(item);
    return copy;
}
bool generated_style_id_relative_unit_f32_triple_list_equal(struct generated_style_id_relative_unit_f32_triple_list a, struct generated_style_id_relative_unit_f32_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_style_id_relative_unit_f32_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int generated_style_id_relative_unit_f32_triple_list_compare(struct generated_style_id_relative_unit_f32_triple_list a, struct generated_style_id_relative_unit_f32_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_style_id_relative_unit_f32_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct relative relative_clone(const struct relative *x) {
    struct relative copy = *x;
    copy.value = generated_style_id_relative_unit_f32_triple_list_clone(copy.value);
    return copy;
}
bool relative_equal(const struct relative *a, const struct relative *b) {
    return generated_style_id_relative_unit_f32_triple_list_equal(a->value, b->value);
}
int relative_compare(const struct relative *a, const struct relative *b) {
    return generated_style_id_relative_unit_f32_triple_list_compare(a->value, b->value);
}
struct style_props style_props_clone(const struct style_props *x) {
    struct style_props copy = *x;
    copy.relative = relative_clone(&copy.relative);
    copy.ordinary = ordinary_clone(&copy.ordinary);
    copy.animation = animation_declaration_clone(&copy.animation);
    return copy;
}
bool style_props_equal(const struct style_props *a, const struct style_props *b) {
    return style_mask_equal(&a->mask, &b->mask) && style_mask_equal(&a->written, &b->written) && relative_equal(&a->relative, &b->relative) && ordinary_equal(&a->ordinary, &b->ordinary) && animation_declaration_equal(&a->animation, &b->animation);
}
int style_props_compare(const struct style_props *a, const struct style_props *b) {
    int order = style_mask_compare(&a->mask, &b->mask);
    if (!order) order = style_mask_compare(&a->written, &b->written);
    if (!order) order = relative_compare(&a->relative, &b->relative);
    if (!order) order = ordinary_compare(&a->ordinary, &b->ordinary);
    return order ? order : animation_declaration_compare(&a->animation, &b->animation);
}
struct slice_style_props_map slice_style_props_map_clone(struct slice_style_props_map x) {
    struct slice_style_props_map copy = COPY(x);
    EACH (item, copy) {
        item->value = style_props_clone(&item->value);
    }
    return copy;
}
bool slice_style_props_map_equal(struct slice_style_props_map a, struct slice_style_props_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && style_props_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_style_props_map_compare(struct slice_style_props_map a, struct slice_style_props_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = style_props_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_table style_table_clone(const struct style_table *x) {
    struct style_table copy = *x;
    copy.value = slice_style_props_map_clone(copy.value);
    return copy;
}
bool style_table_equal(const struct style_table *a, const struct style_table *b) {
    return slice_style_props_map_equal(a->value, b->value);
}
int style_table_compare(const struct style_table *a, const struct style_table *b) {
    return slice_style_props_map_compare(a->value, b->value);
}
struct error_decode_error error_decode_error_clone(const struct error_decode_error *x) {
    return *x;
}
bool error_decode_error_equal(const struct error_decode_error *a, const struct error_decode_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ERROR_DECODE_ERROR_TRUNCATED:
        return a->truncated.needed == b->truncated.needed && a->truncated.available == b->truncated.available;
    case ERROR_DECODE_ERROR_BAD_COLOR_VALUE:
        return a->bad_color_value == b->bad_color_value;
    case ERROR_DECODE_ERROR_BAD_AUTO_I32:
        return a->bad_auto_i32 == b->bad_auto_i32;
    case ERROR_DECODE_ERROR_INVALID_ANIMATION:
        return animation_error_equal(a->invalid_animation, b->invalid_animation);
    case ERROR_DECODE_ERROR_UNSUPPORTED_REVISION:
        return a->unsupported_revision == b->unsupported_revision;
    case ERROR_DECODE_ERROR_SCHEMA_DIGEST_MISMATCH:
        return a->schema_digest_mismatch.expected == b->schema_digest_mismatch.expected && a->schema_digest_mismatch.actual == b->schema_digest_mismatch.actual;
    case ERROR_DECODE_ERROR_BAD_HEADER_LENGTH:
        return a->bad_header_length == b->bad_header_length;
    case ERROR_DECODE_ERROR_FRAME_LENGTH_MISMATCH:
        return a->frame_length_mismatch.declared == b->frame_length_mismatch.declared && a->frame_length_mismatch.actual == b->frame_length_mismatch.actual;
    case ERROR_DECODE_ERROR_FRAME_NOT_ALIGNED:
        return a->frame_not_aligned == b->frame_not_aligned;
    case ERROR_DECODE_ERROR_NON_ZERO_PADDING:
        return a->non_zero_padding.offset == b->non_zero_padding.offset;
    case ERROR_DECODE_ERROR_UNKNOWN_OPCODE:
        return a->unknown_opcode == b->unknown_opcode;
    case ERROR_DECODE_ERROR_UNKNOWN_NODE_TYPE:
        return a->unknown_node_type == b->unknown_node_type;
    case ERROR_DECODE_ERROR_UNKNOWN_PROP:
        return a->unknown_prop == b->unknown_prop;
    case ERROR_DECODE_ERROR_UNKNOWN_PROP_KIND:
        return a->unknown_prop_kind == b->unknown_prop_kind;
    case ERROR_DECODE_ERROR_PROP_KIND_MISMATCH:
        return a->prop_kind_mismatch.prop == b->prop_kind_mismatch.prop && a->prop_kind_mismatch.expected == b->prop_kind_mismatch.expected && a->prop_kind_mismatch.actual == b->prop_kind_mismatch.actual;
    case ERROR_DECODE_ERROR_UNKNOWN_ENUM_VALUE:
        return a->unknown_enum_value.style == b->unknown_enum_value.style && a->unknown_enum_value.value == b->unknown_enum_value.value;
    case ERROR_DECODE_ERROR_AUTO_NOT_ADMITTED:
        return a->auto_not_admitted.style == b->auto_not_admitted.style;
    case ERROR_DECODE_ERROR_PERCENT_NOT_ADMITTED:
        return a->percent_not_admitted.style == b->percent_not_admitted.style;
    case ERROR_DECODE_ERROR_UNKNOWN_DIMENSION_KIND:
        return a->unknown_dimension_kind == b->unknown_dimension_kind;
    case ERROR_DECODE_ERROR_UNKNOWN_TRACK_KIND:
        return a->unknown_track_kind == b->unknown_track_kind;
    case ERROR_DECODE_ERROR_TOO_MANY_TRACKS:
        return a->too_many_tracks == b->too_many_tracks;
    case ERROR_DECODE_ERROR_UNKNOWN_PLACEMENT_KIND:
        return a->unknown_placement_kind == b->unknown_placement_kind;
    case ERROR_DECODE_ERROR_TOO_MANY_TRANSITIONS:
        return a->too_many_transitions == b->too_many_transitions;
    case ERROR_DECODE_ERROR_UNKNOWN_TRANSITION_PROPERTY:
        return a->unknown_transition_property == b->unknown_transition_property;
    case ERROR_DECODE_ERROR_UNKNOWN_EASING:
        return a->unknown_easing == b->unknown_easing;
    case ERROR_DECODE_ERROR_UNKNOWN_STEP_POSITION:
        return a->unknown_step_position == b->unknown_step_position;
    case ERROR_DECODE_ERROR_TOO_MANY_EASING_STOPS:
        return a->too_many_easing_stops == b->too_many_easing_stops;
    case ERROR_DECODE_ERROR_INVALID_TRANSITION:
        return transition_error_equal(a->invalid_transition, b->invalid_transition);
    case ERROR_DECODE_ERROR_TOO_MANY_CHILDREN:
        return a->too_many_children == b->too_many_children;
    case ERROR_DECODE_ERROR_TOO_MANY_LOOKS:
        return a->too_many_looks == b->too_many_looks;
    case ERROR_DECODE_ERROR_LOOK_STATE:
        return a->look_state == b->look_state;
    case ERROR_DECODE_ERROR_STRING_TOO_LONG:
        return a->string_too_long == b->string_too_long;
    case ERROR_DECODE_ERROR_TRAILING_PAYLOAD:
        return a->trailing_payload.opcode == b->trailing_payload.opcode && a->trailing_payload.remaining == b->trailing_payload.remaining;
    case ERROR_DECODE_ERROR_PAYLOAD_OVERRUN:
        return a->payload_overrun.opcode == b->payload_overrun.opcode && a->payload_overrun.declared == b->payload_overrun.declared;
    case ERROR_DECODE_ERROR_NON_FINITE:
        return a->non_finite == b->non_finite;
    case ERROR_DECODE_ERROR_SECTION_OVERRUN:
        return a->section_overrun.declared == b->section_overrun.declared;
    case ERROR_DECODE_ERROR_CHECKSUM_MISMATCH:
        return a->checksum_mismatch.section == b->checksum_mismatch.section;
    case ERROR_DECODE_ERROR_MISSING_SECTION:
        return a->missing_section.section == b->missing_section.section;
    case ERROR_DECODE_ERROR_UNEXPECTED_SECTION_COUNT:
        return a->unexpected_section_count == b->unexpected_section_count;
    case ERROR_DECODE_ERROR_UNEXPECTED_SECTION:
        return a->unexpected_section.index == b->unexpected_section.index && a->unexpected_section.expected == b->unexpected_section.expected && a->unexpected_section.actual == b->unexpected_section.actual;
    case ERROR_DECODE_ERROR_INVALID_SECTION_LAYOUT:
        return a->invalid_section_layout.section == b->invalid_section_layout.section;
    case ERROR_DECODE_ERROR_TRAILING_SECTION:
        return a->trailing_section.section == b->trailing_section.section && a->trailing_section.remaining == b->trailing_section.remaining;
    case ERROR_DECODE_ERROR_UNKNOWN_ROW_FLAGS:
        return a->unknown_row_flags.row == b->unknown_row_flags.row && a->unknown_row_flags.flags == b->unknown_row_flags.flags;
    case ERROR_DECODE_ERROR_DUPLICATE_NODE:
        return a->duplicate_node.row == b->duplicate_node.row && a->duplicate_node.id == b->duplicate_node.id;
    case ERROR_DECODE_ERROR_NON_FINITE_FRAME:
        return a->non_finite_frame.row == b->non_finite_frame.row;
    case ERROR_DECODE_ERROR_INVALID_TOPOLOGY:
        return a->invalid_topology.row == b->invalid_topology.row;
    case ERROR_DECODE_ERROR_NON_CANONICAL_BOOL:
        return a->non_canonical_bool == b->non_canonical_bool;
    case ERROR_DECODE_ERROR_DUPLICATE_PROP:
        return a->duplicate_prop.row == b->duplicate_prop.row && a->duplicate_prop.prop == b->duplicate_prop.prop;
    case ERROR_DECODE_ERROR_NON_FINITE_PROP:
        return a->non_finite_prop.row == b->non_finite_prop.row && a->non_finite_prop.prop == b->non_finite_prop.prop;
    default:
        return true;
    }
}
int error_decode_error_compare(const struct error_decode_error *a, const struct error_decode_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ERROR_DECODE_ERROR_TRUNCATED: {
        int order = (a->truncated.needed > b->truncated.needed) - (a->truncated.needed < b->truncated.needed);
        return order ? order : (a->truncated.available > b->truncated.available) - (a->truncated.available < b->truncated.available);
    }
    case ERROR_DECODE_ERROR_BAD_COLOR_VALUE: {
        return (a->bad_color_value > b->bad_color_value) - (a->bad_color_value < b->bad_color_value);
    }
    case ERROR_DECODE_ERROR_BAD_AUTO_I32: {
        return (a->bad_auto_i32 > b->bad_auto_i32) - (a->bad_auto_i32 < b->bad_auto_i32);
    }
    case ERROR_DECODE_ERROR_INVALID_ANIMATION: {
        return animation_error_compare(a->invalid_animation, b->invalid_animation);
    }
    case ERROR_DECODE_ERROR_UNSUPPORTED_REVISION: {
        return (a->unsupported_revision > b->unsupported_revision) - (a->unsupported_revision < b->unsupported_revision);
    }
    case ERROR_DECODE_ERROR_SCHEMA_DIGEST_MISMATCH: {
        int order = (a->schema_digest_mismatch.expected > b->schema_digest_mismatch.expected) - (a->schema_digest_mismatch.expected < b->schema_digest_mismatch.expected);
        return order ? order : (a->schema_digest_mismatch.actual > b->schema_digest_mismatch.actual) - (a->schema_digest_mismatch.actual < b->schema_digest_mismatch.actual);
    }
    case ERROR_DECODE_ERROR_BAD_HEADER_LENGTH: {
        return (a->bad_header_length > b->bad_header_length) - (a->bad_header_length < b->bad_header_length);
    }
    case ERROR_DECODE_ERROR_FRAME_LENGTH_MISMATCH: {
        int order = (a->frame_length_mismatch.declared > b->frame_length_mismatch.declared) - (a->frame_length_mismatch.declared < b->frame_length_mismatch.declared);
        return order ? order : (a->frame_length_mismatch.actual > b->frame_length_mismatch.actual) - (a->frame_length_mismatch.actual < b->frame_length_mismatch.actual);
    }
    case ERROR_DECODE_ERROR_FRAME_NOT_ALIGNED: {
        return (a->frame_not_aligned > b->frame_not_aligned) - (a->frame_not_aligned < b->frame_not_aligned);
    }
    case ERROR_DECODE_ERROR_NON_ZERO_PADDING: {
        return (a->non_zero_padding.offset > b->non_zero_padding.offset) - (a->non_zero_padding.offset < b->non_zero_padding.offset);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_OPCODE: {
        return (a->unknown_opcode > b->unknown_opcode) - (a->unknown_opcode < b->unknown_opcode);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_NODE_TYPE: {
        return (a->unknown_node_type > b->unknown_node_type) - (a->unknown_node_type < b->unknown_node_type);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_PROP: {
        return (a->unknown_prop > b->unknown_prop) - (a->unknown_prop < b->unknown_prop);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_PROP_KIND: {
        return (a->unknown_prop_kind > b->unknown_prop_kind) - (a->unknown_prop_kind < b->unknown_prop_kind);
    }
    case ERROR_DECODE_ERROR_PROP_KIND_MISMATCH: {
        int order = (a->prop_kind_mismatch.prop > b->prop_kind_mismatch.prop) - (a->prop_kind_mismatch.prop < b->prop_kind_mismatch.prop);
        if (!order) order = (a->prop_kind_mismatch.expected > b->prop_kind_mismatch.expected) - (a->prop_kind_mismatch.expected < b->prop_kind_mismatch.expected);
        return order ? order : (a->prop_kind_mismatch.actual > b->prop_kind_mismatch.actual) - (a->prop_kind_mismatch.actual < b->prop_kind_mismatch.actual);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_ENUM_VALUE: {
        int order = (a->unknown_enum_value.style > b->unknown_enum_value.style) - (a->unknown_enum_value.style < b->unknown_enum_value.style);
        return order ? order : (a->unknown_enum_value.value > b->unknown_enum_value.value) - (a->unknown_enum_value.value < b->unknown_enum_value.value);
    }
    case ERROR_DECODE_ERROR_AUTO_NOT_ADMITTED: {
        return (a->auto_not_admitted.style > b->auto_not_admitted.style) - (a->auto_not_admitted.style < b->auto_not_admitted.style);
    }
    case ERROR_DECODE_ERROR_PERCENT_NOT_ADMITTED: {
        return (a->percent_not_admitted.style > b->percent_not_admitted.style) - (a->percent_not_admitted.style < b->percent_not_admitted.style);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_DIMENSION_KIND: {
        return (a->unknown_dimension_kind > b->unknown_dimension_kind) - (a->unknown_dimension_kind < b->unknown_dimension_kind);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_TRACK_KIND: {
        return (a->unknown_track_kind > b->unknown_track_kind) - (a->unknown_track_kind < b->unknown_track_kind);
    }
    case ERROR_DECODE_ERROR_TOO_MANY_TRACKS: {
        return (a->too_many_tracks > b->too_many_tracks) - (a->too_many_tracks < b->too_many_tracks);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_PLACEMENT_KIND: {
        return (a->unknown_placement_kind > b->unknown_placement_kind) - (a->unknown_placement_kind < b->unknown_placement_kind);
    }
    case ERROR_DECODE_ERROR_TOO_MANY_TRANSITIONS: {
        return (a->too_many_transitions > b->too_many_transitions) - (a->too_many_transitions < b->too_many_transitions);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_TRANSITION_PROPERTY: {
        return (a->unknown_transition_property > b->unknown_transition_property) - (a->unknown_transition_property < b->unknown_transition_property);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_EASING: {
        return (a->unknown_easing > b->unknown_easing) - (a->unknown_easing < b->unknown_easing);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_STEP_POSITION: {
        return (a->unknown_step_position > b->unknown_step_position) - (a->unknown_step_position < b->unknown_step_position);
    }
    case ERROR_DECODE_ERROR_TOO_MANY_EASING_STOPS: {
        return (a->too_many_easing_stops > b->too_many_easing_stops) - (a->too_many_easing_stops < b->too_many_easing_stops);
    }
    case ERROR_DECODE_ERROR_INVALID_TRANSITION: {
        return transition_error_compare(a->invalid_transition, b->invalid_transition);
    }
    case ERROR_DECODE_ERROR_TOO_MANY_CHILDREN: {
        return (a->too_many_children > b->too_many_children) - (a->too_many_children < b->too_many_children);
    }
    case ERROR_DECODE_ERROR_TOO_MANY_LOOKS: {
        return (a->too_many_looks > b->too_many_looks) - (a->too_many_looks < b->too_many_looks);
    }
    case ERROR_DECODE_ERROR_LOOK_STATE: {
        return (a->look_state > b->look_state) - (a->look_state < b->look_state);
    }
    case ERROR_DECODE_ERROR_STRING_TOO_LONG: {
        return (a->string_too_long > b->string_too_long) - (a->string_too_long < b->string_too_long);
    }
    case ERROR_DECODE_ERROR_TRAILING_PAYLOAD: {
        int order = (a->trailing_payload.opcode > b->trailing_payload.opcode) - (a->trailing_payload.opcode < b->trailing_payload.opcode);
        return order ? order : (a->trailing_payload.remaining > b->trailing_payload.remaining) - (a->trailing_payload.remaining < b->trailing_payload.remaining);
    }
    case ERROR_DECODE_ERROR_PAYLOAD_OVERRUN: {
        int order = (a->payload_overrun.opcode > b->payload_overrun.opcode) - (a->payload_overrun.opcode < b->payload_overrun.opcode);
        return order ? order : (a->payload_overrun.declared > b->payload_overrun.declared) - (a->payload_overrun.declared < b->payload_overrun.declared);
    }
    case ERROR_DECODE_ERROR_NON_FINITE: {
        return (a->non_finite > b->non_finite) - (a->non_finite < b->non_finite);
    }
    case ERROR_DECODE_ERROR_SECTION_OVERRUN: {
        return (a->section_overrun.declared > b->section_overrun.declared) - (a->section_overrun.declared < b->section_overrun.declared);
    }
    case ERROR_DECODE_ERROR_CHECKSUM_MISMATCH: {
        return (a->checksum_mismatch.section > b->checksum_mismatch.section) - (a->checksum_mismatch.section < b->checksum_mismatch.section);
    }
    case ERROR_DECODE_ERROR_MISSING_SECTION: {
        return (a->missing_section.section > b->missing_section.section) - (a->missing_section.section < b->missing_section.section);
    }
    case ERROR_DECODE_ERROR_UNEXPECTED_SECTION_COUNT: {
        return (a->unexpected_section_count > b->unexpected_section_count) - (a->unexpected_section_count < b->unexpected_section_count);
    }
    case ERROR_DECODE_ERROR_UNEXPECTED_SECTION: {
        int order = (a->unexpected_section.index > b->unexpected_section.index) - (a->unexpected_section.index < b->unexpected_section.index);
        if (!order) order = (a->unexpected_section.expected > b->unexpected_section.expected) - (a->unexpected_section.expected < b->unexpected_section.expected);
        return order ? order : (a->unexpected_section.actual > b->unexpected_section.actual) - (a->unexpected_section.actual < b->unexpected_section.actual);
    }
    case ERROR_DECODE_ERROR_INVALID_SECTION_LAYOUT: {
        return (a->invalid_section_layout.section > b->invalid_section_layout.section) - (a->invalid_section_layout.section < b->invalid_section_layout.section);
    }
    case ERROR_DECODE_ERROR_TRAILING_SECTION: {
        int order = (a->trailing_section.section > b->trailing_section.section) - (a->trailing_section.section < b->trailing_section.section);
        return order ? order : (a->trailing_section.remaining > b->trailing_section.remaining) - (a->trailing_section.remaining < b->trailing_section.remaining);
    }
    case ERROR_DECODE_ERROR_UNKNOWN_ROW_FLAGS: {
        int order = (a->unknown_row_flags.row > b->unknown_row_flags.row) - (a->unknown_row_flags.row < b->unknown_row_flags.row);
        return order ? order : (a->unknown_row_flags.flags > b->unknown_row_flags.flags) - (a->unknown_row_flags.flags < b->unknown_row_flags.flags);
    }
    case ERROR_DECODE_ERROR_DUPLICATE_NODE: {
        int order = (a->duplicate_node.row > b->duplicate_node.row) - (a->duplicate_node.row < b->duplicate_node.row);
        return order ? order : (a->duplicate_node.id > b->duplicate_node.id) - (a->duplicate_node.id < b->duplicate_node.id);
    }
    case ERROR_DECODE_ERROR_NON_FINITE_FRAME: {
        return (a->non_finite_frame.row > b->non_finite_frame.row) - (a->non_finite_frame.row < b->non_finite_frame.row);
    }
    case ERROR_DECODE_ERROR_INVALID_TOPOLOGY: {
        return (a->invalid_topology.row > b->invalid_topology.row) - (a->invalid_topology.row < b->invalid_topology.row);
    }
    case ERROR_DECODE_ERROR_NON_CANONICAL_BOOL: {
        return (a->non_canonical_bool > b->non_canonical_bool) - (a->non_canonical_bool < b->non_canonical_bool);
    }
    case ERROR_DECODE_ERROR_DUPLICATE_PROP: {
        int order = (a->duplicate_prop.row > b->duplicate_prop.row) - (a->duplicate_prop.row < b->duplicate_prop.row);
        return order ? order : (a->duplicate_prop.prop > b->duplicate_prop.prop) - (a->duplicate_prop.prop < b->duplicate_prop.prop);
    }
    case ERROR_DECODE_ERROR_NON_FINITE_PROP: {
        int order = (a->non_finite_prop.row > b->non_finite_prop.row) - (a->non_finite_prop.row < b->non_finite_prop.row);
        return order ? order : (a->non_finite_prop.prop > b->non_finite_prop.prop) - (a->non_finite_prop.prop < b->non_finite_prop.prop);
    }
    default:
        return 0;
    }
}
struct style_value_error style_value_error_clone(const struct style_value_error *x) {
    return *x;
}
bool style_value_error_equal(const struct style_value_error *a, const struct style_value_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STYLE_VALUE_ERROR_WRONG_KIND:
        return a->wrong_kind.style == b->wrong_kind.style && slice_equal(a->wrong_kind.expected, b->wrong_kind.expected);
    case STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE:
        return a->unknown_enum_value.style == b->unknown_enum_value.style;
    case STYLE_VALUE_ERROR_AUTO_NOT_ADMITTED:
        return a->auto_not_admitted.style == b->auto_not_admitted.style;
    case STYLE_VALUE_ERROR_OUT_OF_RANGE:
        return a->out_of_range.style == b->out_of_range.style;
    case STYLE_VALUE_ERROR_BAD_COLOR:
        return a->bad_color.style == b->bad_color.style;
    case STYLE_VALUE_ERROR_UNSUPPORTED:
        return a->unsupported.style == b->unsupported.style;
    case STYLE_VALUE_ERROR_BAD_GRID_TRACKS:
        return a->bad_grid_tracks.style == b->bad_grid_tracks.style;
    case STYLE_VALUE_ERROR_BAD_GRID_PLACEMENT:
        return a->bad_grid_placement.style == b->bad_grid_placement.style;
    case STYLE_VALUE_ERROR_BAD_ENV:
        return a->bad_env.style == b->bad_env.style && a->bad_env.refusal == b->bad_env.refusal;
    case STYLE_VALUE_ERROR_BAD_COMPARISON:
        return a->bad_comparison.style == b->bad_comparison.style && slice_equal(a->bad_comparison.reason, b->bad_comparison.reason);
    case STYLE_VALUE_ERROR_BAD_TRANSITION:
        return a->bad_transition.style == b->bad_transition.style;
    case STYLE_VALUE_ERROR_BAD_SHAPE_OUTSIDE:
        return a->bad_shape_outside.style == b->bad_shape_outside.style;
    case STYLE_VALUE_ERROR_BAD_CLIP_PATH:
        return a->bad_clip_path.style == b->bad_clip_path.style;
    case STYLE_VALUE_ERROR_BAD_ASPECT_RATIO:
        return a->bad_aspect_ratio.style == b->bad_aspect_ratio.style;
    case STYLE_VALUE_ERROR_BAD_BACKGROUND_IMAGE:
        return a->bad_background_image.style == b->bad_background_image.style;
    case STYLE_VALUE_ERROR_BAD_TEXT_SHADOW:
        return a->bad_text_shadow.style == b->bad_text_shadow.style;
    case STYLE_VALUE_ERROR_BAD_FONT_VARIATIONS:
        return a->bad_font_variations.style == b->bad_font_variations.style;
    case STYLE_VALUE_ERROR_BAD_FONT_FEATURES:
        return a->bad_font_features.style == b->bad_font_features.style;
    case STYLE_VALUE_ERROR_BAD_MASK_IMAGE:
        return a->bad_mask_image.style == b->bad_mask_image.style;
    case STYLE_VALUE_ERROR_BAD_CORNER_SHAPE:
        return a->bad_corner_shape.style == b->bad_corner_shape.style;
    case STYLE_VALUE_ERROR_BAD_DRAG_TIMELINE:
        return a->bad_drag_timeline.style == b->bad_drag_timeline.style;
    case STYLE_VALUE_ERROR_BAD_ANIMATION_TIMELINE:
        return a->bad_animation_timeline.style == b->bad_animation_timeline.style;
    case STYLE_VALUE_ERROR_BAD_ANIMATION_RANGE:
        return a->bad_animation_range.style == b->bad_animation_range.style;
    case STYLE_VALUE_ERROR_BAD_TIMELINE_SCOPE:
        return a->bad_timeline_scope.style == b->bad_timeline_scope.style;
    case STYLE_VALUE_ERROR_BAD_TIMELINE_NAME:
        return a->bad_timeline_name.style == b->bad_timeline_name.style;
    case STYLE_VALUE_ERROR_BAD_VIEW_TIMELINE_INSET:
        return a->bad_view_timeline_inset.style == b->bad_view_timeline_inset.style;
    case STYLE_VALUE_ERROR_BAD_POSITION_TRY_FALLBACKS:
        return a->bad_position_try_fallbacks.style == b->bad_position_try_fallbacks.style;
    case STYLE_VALUE_ERROR_BAD_ROTATE_AXIS:
        return a->bad_rotate_axis.style == b->bad_rotate_axis.style;
    case STYLE_VALUE_ERROR_BAD_SYMBOL_PALETTE:
        return a->bad_symbol_palette.style == b->bad_symbol_palette.style;
    case STYLE_VALUE_ERROR_BAD_TEXT_STROKE:
        return a->bad_text_stroke.style == b->bad_text_stroke.style && slice_equal(a->bad_text_stroke.reason, b->bad_text_stroke.reason);
    case STYLE_VALUE_ERROR_BAD_BOX_SHADOW:
        return a->bad_box_shadow.style == b->bad_box_shadow.style;
    case STYLE_VALUE_ERROR_BAD_BACKDROP_FILTER:
        return a->bad_backdrop_filter.style == b->bad_backdrop_filter.style && slice_equal(a->bad_backdrop_filter.reason, b->bad_backdrop_filter.reason);
    case STYLE_VALUE_ERROR_BAD_PAINT:
        return a->bad_paint.style == b->bad_paint.style;
    case STYLE_VALUE_ERROR_BAD_DASH_ARRAY:
        return a->bad_dash_array.style == b->bad_dash_array.style;
    case STYLE_VALUE_ERROR_BAD_TRANSFORM:
        return a->bad_transform.style == b->bad_transform.style;
    case STYLE_VALUE_ERROR_BAD_TRANSFORM_ORIGIN:
        return a->bad_transform_origin.style == b->bad_transform_origin.style;
    case STYLE_VALUE_ERROR_BAD_PAINT_ORDER:
        return a->bad_paint_order.style == b->bad_paint_order.style;
    case STYLE_VALUE_ERROR_BAD_MARKER:
        return a->bad_marker.style == b->bad_marker.style;
    case STYLE_VALUE_ERROR_BAD_FILTER:
        return a->bad_filter.style == b->bad_filter.style;
    case STYLE_VALUE_ERROR_BAD_ANIMATION:
        return a->bad_animation.style == b->bad_animation.style;
    default:
        return true;
    }
}
int style_value_error_compare(const struct style_value_error *a, const struct style_value_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STYLE_VALUE_ERROR_WRONG_KIND: {
        int order = (a->wrong_kind.style > b->wrong_kind.style) - (a->wrong_kind.style < b->wrong_kind.style);
        return order ? order : slice_compare(a->wrong_kind.expected, b->wrong_kind.expected);
    }
    case STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE: {
        return (a->unknown_enum_value.style > b->unknown_enum_value.style) - (a->unknown_enum_value.style < b->unknown_enum_value.style);
    }
    case STYLE_VALUE_ERROR_AUTO_NOT_ADMITTED: {
        return (a->auto_not_admitted.style > b->auto_not_admitted.style) - (a->auto_not_admitted.style < b->auto_not_admitted.style);
    }
    case STYLE_VALUE_ERROR_OUT_OF_RANGE: {
        return (a->out_of_range.style > b->out_of_range.style) - (a->out_of_range.style < b->out_of_range.style);
    }
    case STYLE_VALUE_ERROR_BAD_COLOR: {
        return (a->bad_color.style > b->bad_color.style) - (a->bad_color.style < b->bad_color.style);
    }
    case STYLE_VALUE_ERROR_UNSUPPORTED: {
        return (a->unsupported.style > b->unsupported.style) - (a->unsupported.style < b->unsupported.style);
    }
    case STYLE_VALUE_ERROR_BAD_GRID_TRACKS: {
        return (a->bad_grid_tracks.style > b->bad_grid_tracks.style) - (a->bad_grid_tracks.style < b->bad_grid_tracks.style);
    }
    case STYLE_VALUE_ERROR_BAD_GRID_PLACEMENT: {
        return (a->bad_grid_placement.style > b->bad_grid_placement.style) - (a->bad_grid_placement.style < b->bad_grid_placement.style);
    }
    case STYLE_VALUE_ERROR_BAD_ENV: {
        int order = (a->bad_env.style > b->bad_env.style) - (a->bad_env.style < b->bad_env.style);
        return order ? order : (a->bad_env.refusal > b->bad_env.refusal) - (a->bad_env.refusal < b->bad_env.refusal);
    }
    case STYLE_VALUE_ERROR_BAD_COMPARISON: {
        int order = (a->bad_comparison.style > b->bad_comparison.style) - (a->bad_comparison.style < b->bad_comparison.style);
        return order ? order : slice_compare(a->bad_comparison.reason, b->bad_comparison.reason);
    }
    case STYLE_VALUE_ERROR_BAD_TRANSITION: {
        return (a->bad_transition.style > b->bad_transition.style) - (a->bad_transition.style < b->bad_transition.style);
    }
    case STYLE_VALUE_ERROR_BAD_SHAPE_OUTSIDE: {
        return (a->bad_shape_outside.style > b->bad_shape_outside.style) - (a->bad_shape_outside.style < b->bad_shape_outside.style);
    }
    case STYLE_VALUE_ERROR_BAD_CLIP_PATH: {
        return (a->bad_clip_path.style > b->bad_clip_path.style) - (a->bad_clip_path.style < b->bad_clip_path.style);
    }
    case STYLE_VALUE_ERROR_BAD_ASPECT_RATIO: {
        return (a->bad_aspect_ratio.style > b->bad_aspect_ratio.style) - (a->bad_aspect_ratio.style < b->bad_aspect_ratio.style);
    }
    case STYLE_VALUE_ERROR_BAD_BACKGROUND_IMAGE: {
        return (a->bad_background_image.style > b->bad_background_image.style) - (a->bad_background_image.style < b->bad_background_image.style);
    }
    case STYLE_VALUE_ERROR_BAD_TEXT_SHADOW: {
        return (a->bad_text_shadow.style > b->bad_text_shadow.style) - (a->bad_text_shadow.style < b->bad_text_shadow.style);
    }
    case STYLE_VALUE_ERROR_BAD_FONT_VARIATIONS: {
        return (a->bad_font_variations.style > b->bad_font_variations.style) - (a->bad_font_variations.style < b->bad_font_variations.style);
    }
    case STYLE_VALUE_ERROR_BAD_FONT_FEATURES: {
        return (a->bad_font_features.style > b->bad_font_features.style) - (a->bad_font_features.style < b->bad_font_features.style);
    }
    case STYLE_VALUE_ERROR_BAD_MASK_IMAGE: {
        return (a->bad_mask_image.style > b->bad_mask_image.style) - (a->bad_mask_image.style < b->bad_mask_image.style);
    }
    case STYLE_VALUE_ERROR_BAD_CORNER_SHAPE: {
        return (a->bad_corner_shape.style > b->bad_corner_shape.style) - (a->bad_corner_shape.style < b->bad_corner_shape.style);
    }
    case STYLE_VALUE_ERROR_BAD_DRAG_TIMELINE: {
        return (a->bad_drag_timeline.style > b->bad_drag_timeline.style) - (a->bad_drag_timeline.style < b->bad_drag_timeline.style);
    }
    case STYLE_VALUE_ERROR_BAD_ANIMATION_TIMELINE: {
        return (a->bad_animation_timeline.style > b->bad_animation_timeline.style) - (a->bad_animation_timeline.style < b->bad_animation_timeline.style);
    }
    case STYLE_VALUE_ERROR_BAD_ANIMATION_RANGE: {
        return (a->bad_animation_range.style > b->bad_animation_range.style) - (a->bad_animation_range.style < b->bad_animation_range.style);
    }
    case STYLE_VALUE_ERROR_BAD_TIMELINE_SCOPE: {
        return (a->bad_timeline_scope.style > b->bad_timeline_scope.style) - (a->bad_timeline_scope.style < b->bad_timeline_scope.style);
    }
    case STYLE_VALUE_ERROR_BAD_TIMELINE_NAME: {
        return (a->bad_timeline_name.style > b->bad_timeline_name.style) - (a->bad_timeline_name.style < b->bad_timeline_name.style);
    }
    case STYLE_VALUE_ERROR_BAD_VIEW_TIMELINE_INSET: {
        return (a->bad_view_timeline_inset.style > b->bad_view_timeline_inset.style) - (a->bad_view_timeline_inset.style < b->bad_view_timeline_inset.style);
    }
    case STYLE_VALUE_ERROR_BAD_POSITION_TRY_FALLBACKS: {
        return (a->bad_position_try_fallbacks.style > b->bad_position_try_fallbacks.style) - (a->bad_position_try_fallbacks.style < b->bad_position_try_fallbacks.style);
    }
    case STYLE_VALUE_ERROR_BAD_ROTATE_AXIS: {
        return (a->bad_rotate_axis.style > b->bad_rotate_axis.style) - (a->bad_rotate_axis.style < b->bad_rotate_axis.style);
    }
    case STYLE_VALUE_ERROR_BAD_SYMBOL_PALETTE: {
        return (a->bad_symbol_palette.style > b->bad_symbol_palette.style) - (a->bad_symbol_palette.style < b->bad_symbol_palette.style);
    }
    case STYLE_VALUE_ERROR_BAD_TEXT_STROKE: {
        int order = (a->bad_text_stroke.style > b->bad_text_stroke.style) - (a->bad_text_stroke.style < b->bad_text_stroke.style);
        return order ? order : slice_compare(a->bad_text_stroke.reason, b->bad_text_stroke.reason);
    }
    case STYLE_VALUE_ERROR_BAD_BOX_SHADOW: {
        return (a->bad_box_shadow.style > b->bad_box_shadow.style) - (a->bad_box_shadow.style < b->bad_box_shadow.style);
    }
    case STYLE_VALUE_ERROR_BAD_BACKDROP_FILTER: {
        int order = (a->bad_backdrop_filter.style > b->bad_backdrop_filter.style) - (a->bad_backdrop_filter.style < b->bad_backdrop_filter.style);
        return order ? order : slice_compare(a->bad_backdrop_filter.reason, b->bad_backdrop_filter.reason);
    }
    case STYLE_VALUE_ERROR_BAD_PAINT: {
        return (a->bad_paint.style > b->bad_paint.style) - (a->bad_paint.style < b->bad_paint.style);
    }
    case STYLE_VALUE_ERROR_BAD_DASH_ARRAY: {
        return (a->bad_dash_array.style > b->bad_dash_array.style) - (a->bad_dash_array.style < b->bad_dash_array.style);
    }
    case STYLE_VALUE_ERROR_BAD_TRANSFORM: {
        return (a->bad_transform.style > b->bad_transform.style) - (a->bad_transform.style < b->bad_transform.style);
    }
    case STYLE_VALUE_ERROR_BAD_TRANSFORM_ORIGIN: {
        return (a->bad_transform_origin.style > b->bad_transform_origin.style) - (a->bad_transform_origin.style < b->bad_transform_origin.style);
    }
    case STYLE_VALUE_ERROR_BAD_PAINT_ORDER: {
        return (a->bad_paint_order.style > b->bad_paint_order.style) - (a->bad_paint_order.style < b->bad_paint_order.style);
    }
    case STYLE_VALUE_ERROR_BAD_MARKER: {
        return (a->bad_marker.style > b->bad_marker.style) - (a->bad_marker.style < b->bad_marker.style);
    }
    case STYLE_VALUE_ERROR_BAD_FILTER: {
        return (a->bad_filter.style > b->bad_filter.style) - (a->bad_filter.style < b->bad_filter.style);
    }
    case STYLE_VALUE_ERROR_BAD_ANIMATION: {
        return (a->bad_animation.style > b->bad_animation.style) - (a->bad_animation.style < b->bad_animation.style);
    }
    default:
        return 0;
    }
}
struct gradient_direction gradient_direction_clone(struct gradient_direction x) {
    return x;
}
bool gradient_direction_equal(struct gradient_direction a, struct gradient_direction b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case GRADIENT_DIRECTION_ANGLE:
        return a.angle == b.angle;
    case GRADIENT_DIRECTION_CORNER:
        return a.corner.right == b.corner.right && a.corner.bottom == b.corner.bottom;
    default:
        return true;
    }
}
int gradient_direction_compare(struct gradient_direction a, struct gradient_direction b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case GRADIENT_DIRECTION_ANGLE: {
        return (a.angle > b.angle) - (a.angle < b.angle);
    }
    case GRADIENT_DIRECTION_CORNER: {
        int order = (a.corner.right > b.corner.right) - (a.corner.right < b.corner.right);
        return order ? order : (a.corner.bottom > b.corner.bottom) - (a.corner.bottom < b.corner.bottom);
    }
    default:
        return 0;
    }
}
struct gradient_kind gradient_kind_clone(const struct gradient_kind *x) {
    return *x;
}
bool gradient_kind_equal(const struct gradient_kind *a, const struct gradient_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRADIENT_KIND_LINEAR:
        return gradient_direction_equal(a->linear, b->linear);
    case GRADIENT_KIND_CONIC:
        return a->conic.from == b->conic.from && gradient_length_x2_equal(&a->conic.at, &b->conic.at);
    case GRADIENT_KIND_RADIAL:
        return a->radial.circle == b->radial.circle && radial_size_equal(a->radial.size, b->radial.size) && gradient_length_x2_equal(&a->radial.at, &b->radial.at);
    default:
        return true;
    }
}
int gradient_kind_compare(const struct gradient_kind *a, const struct gradient_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRADIENT_KIND_LINEAR: {
        return gradient_direction_compare(a->linear, b->linear);
    }
    case GRADIENT_KIND_CONIC: {
        int order = (a->conic.from > b->conic.from) - (a->conic.from < b->conic.from);
        return order ? order : gradient_length_x2_compare(&a->conic.at, &b->conic.at);
    }
    case GRADIENT_KIND_RADIAL: {
        int order = (a->radial.circle > b->radial.circle) - (a->radial.circle < b->radial.circle);
        if (!order) order = radial_size_compare(a->radial.size, b->radial.size);
        return order ? order : gradient_length_x2_compare(&a->radial.at, &b->radial.at);
    }
    default:
        return 0;
    }
}
struct gradient_stop_list gradient_stop_list_clone(struct gradient_stop_list x) {
    struct gradient_stop_list copy = COPY(x);
    return copy;
}
bool gradient_stop_list_equal(struct gradient_stop_list a, struct gradient_stop_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(gradient_stop_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int gradient_stop_list_compare(struct gradient_stop_list a, struct gradient_stop_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = gradient_stop_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct gradient gradient_clone(const struct gradient *x) {
    struct gradient copy = *x;
    copy.stops = gradient_stop_list_clone(copy.stops);
    return copy;
}
bool gradient_equal(const struct gradient *a, const struct gradient *b) {
    return a->repeating == b->repeating && gradient_kind_equal(&a->kind, &b->kind) && gradient_stop_list_equal(a->stops, b->stops) && interpolation_option_equal(a->interpolation, b->interpolation);
}
int gradient_compare(const struct gradient *a, const struct gradient *b) {
    int order = (a->repeating > b->repeating) - (a->repeating < b->repeating);
    if (!order) order = gradient_kind_compare(&a->kind, &b->kind);
    if (!order) order = gradient_stop_list_compare(a->stops, b->stops);
    return order ? order : interpolation_option_compare(a->interpolation, b->interpolation);
}
struct gradient_stop gradient_stop_clone(struct gradient_stop x) {
    return x;
}
bool gradient_stop_equal(struct gradient_stop a, struct gradient_stop b) {
    return color_value_equal(a.color, b.color) && a.at == b.at && a.unit == b.unit;
}
int gradient_stop_compare(struct gradient_stop a, struct gradient_stop b) {
    int order = color_value_compare(a.color, b.color);
    if (!order) order = (a.at > b.at) - (a.at < b.at);
    return order ? order : (a.unit > b.unit) - (a.unit < b.unit);
}
struct gradient_words gradient_words_clone(const struct gradient_words *x) {
    struct gradient_words copy = *x;
    switch (copy.kind) {
    case GRADIENT_WORDS_HEAP:
        copy.heap = slice_list_clone(copy.heap);
        break;
    default:
        break;
    }
    return copy;
}
bool gradient_words_equal(const struct gradient_words *a, const struct gradient_words *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRADIENT_WORDS_INLINE:
        return slice_x12_equal(&a->inline_.bytes, &b->inline_.bytes) && a->inline_.length == b->inline_.length;
    case GRADIENT_WORDS_HEAP:
        return slice_list_equal(a->heap, b->heap);
    default:
        return true;
    }
}
int gradient_words_compare(const struct gradient_words *a, const struct gradient_words *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRADIENT_WORDS_INLINE: {
        int order = slice_x12_compare(&a->inline_.bytes, &b->inline_.bytes);
        return order ? order : (a->inline_.length > b->inline_.length) - (a->inline_.length < b->inline_.length);
    }
    case GRADIENT_WORDS_HEAP: {
        return slice_list_compare(a->heap, b->heap);
    }
    default:
        return 0;
    }
}
struct block_tactic block_tactic_clone(struct block_tactic x) {
    return x;
}
bool block_tactic_equal(struct block_tactic a, struct block_tactic b) {
    return u8_x4_equal(&a.value, &b.value);
}
int block_tactic_compare(struct block_tactic a, struct block_tactic b) {
    return u8_x4_compare(&a.value, &b.value);
}
struct prop_value prop_value_clone(const struct prop_value *x) {
    return *x;
}
bool prop_value_equal(const struct prop_value *a, const struct prop_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PROP_VALUE_STR:
        return slice_equal(a->str, b->str);
    case PROP_VALUE_BOOL:
        return a->bool_ == b->bool_;
    case PROP_VALUE_INT:
        return a->int_ == b->int_;
    case PROP_VALUE_FLOAT:
        return a->float_ == b->float_;
    default:
        return true;
    }
}
int prop_value_compare(const struct prop_value *a, const struct prop_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PROP_VALUE_STR: {
        return slice_compare(a->str, b->str);
    }
    case PROP_VALUE_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case PROP_VALUE_INT: {
        return (a->int_ > b->int_) - (a->int_ < b->int_);
    }
    case PROP_VALUE_FLOAT: {
        return (a->float_ > b->float_) - (a->float_ < b->float_);
    }
    default:
        return 0;
    }
}
struct generated_prop_id_prop_value_pair_list generated_prop_id_prop_value_pair_list_clone(struct generated_prop_id_prop_value_pair_list x) {
    struct generated_prop_id_prop_value_pair_list copy = COPY(x);
    return copy;
}
bool generated_prop_id_prop_value_pair_list_equal(struct generated_prop_id_prop_value_pair_list a, struct generated_prop_id_prop_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(generated_prop_id_prop_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int generated_prop_id_prop_value_pair_list_compare(struct generated_prop_id_prop_value_pair_list a, struct generated_prop_id_prop_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = generated_prop_id_prop_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct prop_list prop_list_clone(const struct prop_list *x) {
    struct prop_list copy = *x;
    copy.entries = generated_prop_id_prop_value_pair_list_clone(copy.entries);
    return copy;
}
bool prop_list_equal(const struct prop_list *a, const struct prop_list *b) {
    return generated_prop_id_prop_value_pair_list_equal(a->entries, b->entries);
}
int prop_list_compare(const struct prop_list *a, const struct prop_list *b) {
    return generated_prop_id_prop_value_pair_list_compare(a->entries, b->entries);
}
struct css_shape css_shape_clone(const struct css_shape *x) {
    struct css_shape copy = *x;
    copy.geometry = basic_shape_clone(&copy.geometry);
    return copy;
}
bool css_shape_equal(const struct css_shape *a, const struct css_shape *b) {
    return basic_shape_equal(&a->geometry, &b->geometry) && a->position_written == b->position_written;
}
int css_shape_compare(const struct css_shape *a, const struct css_shape *b) {
    int order = basic_shape_compare(&a->geometry, &b->geometry);
    return order ? order : (a->position_written > b->position_written) - (a->position_written < b->position_written);
}
struct style_value style_value_clone(const struct style_value *x) {
    return *x;
}
bool style_value_equal(const struct style_value *a, const struct style_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STYLE_VALUE_NUMBER:
        return a->number == b->number;
    case STYLE_VALUE_TEXT:
        return slice_equal(a->text, b->text);
    case STYLE_VALUE_PERCENT:
        return a->percent == b->percent;
    case STYLE_VALUE_VEC2:
        return a->vec2.x == b->vec2.x && a->vec2.y == b->vec2.y;
    default:
        return true;
    }
}
int style_value_compare(const struct style_value *a, const struct style_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STYLE_VALUE_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case STYLE_VALUE_TEXT: {
        return slice_compare(a->text, b->text);
    }
    case STYLE_VALUE_PERCENT: {
        return (a->percent > b->percent) - (a->percent < b->percent);
    }
    case STYLE_VALUE_VEC2: {
        int order = (a->vec2.x > b->vec2.x) - (a->vec2.x < b->vec2.x);
        return order ? order : (a->vec2.y > b->vec2.y) - (a->vec2.y < b->vec2.y);
    }
    default:
        return 0;
    }
}
struct row_value row_value_clone(const struct row_value *x) {
    struct row_value copy = *x;
    switch (copy.kind) {
    case ROW_VALUE_DIMENSION:
        copy.dimension = dimension_clone(&copy.dimension);
        break;
    default:
        break;
    }
    return copy;
}
bool row_value_equal(const struct row_value *a, const struct row_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ROW_VALUE_LINE_HEIGHT:
        return line_height_equal(a->line_height, b->line_height);
    case ROW_VALUE_CLIP_PATH:
        return (a->clip_path == b->clip_path || (a->clip_path && b->clip_path && clip_path_equal(a->clip_path, b->clip_path)));
    case ROW_VALUE_SHAPE_OUTSIDE:
        return (a->shape_outside == b->shape_outside || (a->shape_outside && b->shape_outside && shape_outside_equal(a->shape_outside, b->shape_outside)));
    case ROW_VALUE_ASPECT_RATIO:
        return aspect_ratio_equal(a->aspect_ratio, b->aspect_ratio);
    case ROW_VALUE_POSITION_TRY_FALLBACKS:
        return (a->position_try_fallbacks == b->position_try_fallbacks || (a->position_try_fallbacks && b->position_try_fallbacks && position_try_fallbacks_equal(a->position_try_fallbacks, b->position_try_fallbacks)));
    case ROW_VALUE_DRAG_TIMELINE:
        return (a->drag_timeline == b->drag_timeline || (a->drag_timeline && b->drag_timeline && drag_timeline_equal(a->drag_timeline, b->drag_timeline)));
    case ROW_VALUE_ANIMATION_TIMELINE:
        return (a->animation_timeline == b->animation_timeline || (a->animation_timeline && b->animation_timeline && animation_timeline_equal(a->animation_timeline, b->animation_timeline)));
    case ROW_VALUE_ANIMATION_RANGE:
        return (a->animation_range == b->animation_range || (a->animation_range && b->animation_range && animation_range_equal(a->animation_range, b->animation_range)));
    case ROW_VALUE_TIMELINE_SCOPE:
        return (a->timeline_scope == b->timeline_scope || (a->timeline_scope && b->timeline_scope && timeline_scope_equal(a->timeline_scope, b->timeline_scope)));
    case ROW_VALUE_TIMELINE_NAME:
        return (a->timeline_name == b->timeline_name || (a->timeline_name && b->timeline_name && timeline_name_equal(a->timeline_name, b->timeline_name)));
    case ROW_VALUE_VIEW_TIMELINE_INSET:
        return (a->view_timeline_inset == b->view_timeline_inset || (a->view_timeline_inset && b->view_timeline_inset && view_timeline_inset_equal(a->view_timeline_inset, b->view_timeline_inset)));
    case ROW_VALUE_PAINT:
        return (a->paint == b->paint || (a->paint && b->paint && paint_equal(a->paint, b->paint)));
    case ROW_VALUE_DASH_ARRAY:
        return (a->dash_array == b->dash_array || (a->dash_array && b->dash_array && dash_array_equal(a->dash_array, b->dash_array)));
    case ROW_VALUE_TRANSFORM:
        return (a->transform == b->transform || (a->transform && b->transform && transform_list_equal(a->transform, b->transform)));
    case ROW_VALUE_TRANSFORM_ORIGIN:
        return (a->transform_origin == b->transform_origin || (a->transform_origin && b->transform_origin && transform_origin_equal(a->transform_origin, b->transform_origin)));
    case ROW_VALUE_PAINT_ORDER:
        return paint_order_equal(a->paint_order, b->paint_order);
    case ROW_VALUE_MARKER:
        return (a->marker == b->marker || (a->marker && b->marker && marker_ref_equal(a->marker, b->marker)));
    case ROW_VALUE_FILTER:
        return (a->filter == b->filter || (a->filter && b->filter && filter_list_equal(a->filter, b->filter)));
    case ROW_VALUE_BACKGROUND_IMAGE:
        return (a->background_image == b->background_image || (a->background_image && b->background_image && background_image_equal(a->background_image, b->background_image)));
    case ROW_VALUE_BOX_SHADOW:
        return (a->box_shadow == b->box_shadow || (a->box_shadow && b->box_shadow && box_shadows_equal(a->box_shadow, b->box_shadow)));
    case ROW_VALUE_BACKDROP_FILTER:
        return (a->backdrop_filter == b->backdrop_filter || (a->backdrop_filter && b->backdrop_filter && backdrop_filter_equal(a->backdrop_filter, b->backdrop_filter)));
    case ROW_VALUE_TEXT_SHADOW:
        return (a->text_shadow == b->text_shadow || (a->text_shadow && b->text_shadow && text_shadow_equal(a->text_shadow, b->text_shadow)));
    case ROW_VALUE_FONT_VARIATIONS:
        return (a->font_variations == b->font_variations || (a->font_variations && b->font_variations && font_variations_equal(a->font_variations, b->font_variations)));
    case ROW_VALUE_FONT_FEATURES:
        return (a->font_features == b->font_features || (a->font_features && b->font_features && font_features_equal(a->font_features, b->font_features)));
    case ROW_VALUE_MASK_IMAGE:
        return (a->mask_image == b->mask_image || (a->mask_image && b->mask_image && background_image_equal(a->mask_image, b->mask_image)));
    case ROW_VALUE_CORNER_SHAPE:
        return (a->corner_shape == b->corner_shape || (a->corner_shape && b->corner_shape && corner_shape_equal(a->corner_shape, b->corner_shape)));
    case ROW_VALUE_ROTATE_AXIS:
        return rotate_axis_equal(a->rotate_axis, b->rotate_axis);
    case ROW_VALUE_SYMBOL_PALETTE:
        return (a->symbol_palette == b->symbol_palette || (a->symbol_palette && b->symbol_palette && symbol_palette_equal(a->symbol_palette, b->symbol_palette)));
    case ROW_VALUE_DIMENSION:
        return dimension_equal(&a->dimension, &b->dimension);
    case ROW_VALUE_NUMBER:
        return a->number == b->number;
    case ROW_VALUE_COLOR_VALUE:
        return color_value_equal(a->color_value, b->color_value);
    case ROW_VALUE_VEC2:
        return vec2_equal(a->vec2, b->vec2);
    case ROW_VALUE_ENUM:
        return slice_equal(a->enum_, b->enum_);
    case ROW_VALUE_TRACKS:
        return (a->tracks == b->tracks || (a->tracks && b->tracks && grid_tracks_equal(a->tracks, b->tracks)));
    case ROW_VALUE_PLACEMENT:
        return (a->placement == b->placement || (a->placement && b->placement && grid_placement_equal(a->placement, b->placement)));
    case ROW_VALUE_TRANSITIONS:
        return (a->transitions == b->transitions || (a->transitions && b->transitions && transitions_equal(a->transitions, b->transitions)));
    case ROW_VALUE_ANIMATIONS:
        return (a->animations == b->animations || (a->animations && b->animations && animations_equal(a->animations, b->animations)));
    default:
        return true;
    }
}
int row_value_compare(const struct row_value *a, const struct row_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ROW_VALUE_LINE_HEIGHT: {
        return line_height_compare(a->line_height, b->line_height);
    }
    case ROW_VALUE_CLIP_PATH: {
        return (!a->clip_path || !b->clip_path ? !!a->clip_path - !!b->clip_path : clip_path_compare(a->clip_path, b->clip_path));
    }
    case ROW_VALUE_SHAPE_OUTSIDE: {
        return (!a->shape_outside || !b->shape_outside ? !!a->shape_outside - !!b->shape_outside : shape_outside_compare(a->shape_outside, b->shape_outside));
    }
    case ROW_VALUE_ASPECT_RATIO: {
        return aspect_ratio_compare(a->aspect_ratio, b->aspect_ratio);
    }
    case ROW_VALUE_POSITION_TRY_FALLBACKS: {
        return (!a->position_try_fallbacks || !b->position_try_fallbacks ? !!a->position_try_fallbacks - !!b->position_try_fallbacks : position_try_fallbacks_compare(a->position_try_fallbacks, b->position_try_fallbacks));
    }
    case ROW_VALUE_DRAG_TIMELINE: {
        return (!a->drag_timeline || !b->drag_timeline ? !!a->drag_timeline - !!b->drag_timeline : drag_timeline_compare(a->drag_timeline, b->drag_timeline));
    }
    case ROW_VALUE_ANIMATION_TIMELINE: {
        return (!a->animation_timeline || !b->animation_timeline ? !!a->animation_timeline - !!b->animation_timeline : animation_timeline_compare(a->animation_timeline, b->animation_timeline));
    }
    case ROW_VALUE_ANIMATION_RANGE: {
        return (!a->animation_range || !b->animation_range ? !!a->animation_range - !!b->animation_range : animation_range_compare(a->animation_range, b->animation_range));
    }
    case ROW_VALUE_TIMELINE_SCOPE: {
        return (!a->timeline_scope || !b->timeline_scope ? !!a->timeline_scope - !!b->timeline_scope : timeline_scope_compare(a->timeline_scope, b->timeline_scope));
    }
    case ROW_VALUE_TIMELINE_NAME: {
        return (!a->timeline_name || !b->timeline_name ? !!a->timeline_name - !!b->timeline_name : timeline_name_compare(a->timeline_name, b->timeline_name));
    }
    case ROW_VALUE_VIEW_TIMELINE_INSET: {
        return (!a->view_timeline_inset || !b->view_timeline_inset ? !!a->view_timeline_inset - !!b->view_timeline_inset : view_timeline_inset_compare(a->view_timeline_inset, b->view_timeline_inset));
    }
    case ROW_VALUE_PAINT: {
        return (!a->paint || !b->paint ? !!a->paint - !!b->paint : paint_compare(a->paint, b->paint));
    }
    case ROW_VALUE_DASH_ARRAY: {
        return (!a->dash_array || !b->dash_array ? !!a->dash_array - !!b->dash_array : dash_array_compare(a->dash_array, b->dash_array));
    }
    case ROW_VALUE_TRANSFORM: {
        return (!a->transform || !b->transform ? !!a->transform - !!b->transform : transform_list_compare(a->transform, b->transform));
    }
    case ROW_VALUE_TRANSFORM_ORIGIN: {
        return (!a->transform_origin || !b->transform_origin ? !!a->transform_origin - !!b->transform_origin : transform_origin_compare(a->transform_origin, b->transform_origin));
    }
    case ROW_VALUE_PAINT_ORDER: {
        return paint_order_compare(a->paint_order, b->paint_order);
    }
    case ROW_VALUE_MARKER: {
        return (!a->marker || !b->marker ? !!a->marker - !!b->marker : marker_ref_compare(a->marker, b->marker));
    }
    case ROW_VALUE_FILTER: {
        return (!a->filter || !b->filter ? !!a->filter - !!b->filter : filter_list_compare(a->filter, b->filter));
    }
    case ROW_VALUE_BACKGROUND_IMAGE: {
        return (!a->background_image || !b->background_image ? !!a->background_image - !!b->background_image : background_image_compare(a->background_image, b->background_image));
    }
    case ROW_VALUE_BOX_SHADOW: {
        return (!a->box_shadow || !b->box_shadow ? !!a->box_shadow - !!b->box_shadow : box_shadows_compare(a->box_shadow, b->box_shadow));
    }
    case ROW_VALUE_BACKDROP_FILTER: {
        return (!a->backdrop_filter || !b->backdrop_filter ? !!a->backdrop_filter - !!b->backdrop_filter : backdrop_filter_compare(a->backdrop_filter, b->backdrop_filter));
    }
    case ROW_VALUE_TEXT_SHADOW: {
        return (!a->text_shadow || !b->text_shadow ? !!a->text_shadow - !!b->text_shadow : text_shadow_compare(a->text_shadow, b->text_shadow));
    }
    case ROW_VALUE_FONT_VARIATIONS: {
        return (!a->font_variations || !b->font_variations ? !!a->font_variations - !!b->font_variations : font_variations_compare(a->font_variations, b->font_variations));
    }
    case ROW_VALUE_FONT_FEATURES: {
        return (!a->font_features || !b->font_features ? !!a->font_features - !!b->font_features : font_features_compare(a->font_features, b->font_features));
    }
    case ROW_VALUE_MASK_IMAGE: {
        return (!a->mask_image || !b->mask_image ? !!a->mask_image - !!b->mask_image : background_image_compare(a->mask_image, b->mask_image));
    }
    case ROW_VALUE_CORNER_SHAPE: {
        return (!a->corner_shape || !b->corner_shape ? !!a->corner_shape - !!b->corner_shape : corner_shape_compare(a->corner_shape, b->corner_shape));
    }
    case ROW_VALUE_ROTATE_AXIS: {
        return rotate_axis_compare(a->rotate_axis, b->rotate_axis);
    }
    case ROW_VALUE_SYMBOL_PALETTE: {
        return (!a->symbol_palette || !b->symbol_palette ? !!a->symbol_palette - !!b->symbol_palette : symbol_palette_compare(a->symbol_palette, b->symbol_palette));
    }
    case ROW_VALUE_DIMENSION: {
        return dimension_compare(&a->dimension, &b->dimension);
    }
    case ROW_VALUE_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case ROW_VALUE_COLOR_VALUE: {
        return color_value_compare(a->color_value, b->color_value);
    }
    case ROW_VALUE_VEC2: {
        return vec2_compare(a->vec2, b->vec2);
    }
    case ROW_VALUE_ENUM: {
        return slice_compare(a->enum_, b->enum_);
    }
    case ROW_VALUE_TRACKS: {
        return (!a->tracks || !b->tracks ? !!a->tracks - !!b->tracks : grid_tracks_compare(a->tracks, b->tracks));
    }
    case ROW_VALUE_PLACEMENT: {
        return (!a->placement || !b->placement ? !!a->placement - !!b->placement : grid_placement_compare(a->placement, b->placement));
    }
    case ROW_VALUE_TRANSITIONS: {
        return (!a->transitions || !b->transitions ? !!a->transitions - !!b->transitions : transitions_compare(a->transitions, b->transitions));
    }
    case ROW_VALUE_ANIMATIONS: {
        return (!a->animations || !b->animations ? !!a->animations - !!b->animations : animations_compare(a->animations, b->animations));
    }
    default:
        return 0;
    }
}
struct backdrop_op backdrop_op_clone(struct backdrop_op x) {
    return x;
}
bool backdrop_op_equal(struct backdrop_op a, struct backdrop_op b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case BACKDROP_OP_BLUR:
        return a.blur == b.blur;
    case BACKDROP_OP_SATURATE:
        return a.saturate == b.saturate;
    default:
        return true;
    }
}
int backdrop_op_compare(struct backdrop_op a, struct backdrop_op b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case BACKDROP_OP_BLUR: {
        return (a.blur > b.blur) - (a.blur < b.blur);
    }
    case BACKDROP_OP_SATURATE: {
        return (a.saturate > b.saturate) - (a.saturate < b.saturate);
    }
    default:
        return 0;
    }
}
struct calc_unit calc_unit_clone(struct calc_unit x) {
    return x;
}
bool calc_unit_equal(struct calc_unit a, struct calc_unit b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CALC_UNIT_VIEWPORT:
        return a.viewport == b.viewport;
    case CALC_UNIT_CONTAINER:
        return a.container == b.container;
    default:
        return true;
    }
}
int calc_unit_compare(struct calc_unit a, struct calc_unit b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CALC_UNIT_VIEWPORT: {
        return (a.viewport > b.viewport) - (a.viewport < b.viewport);
    }
    case CALC_UNIT_CONTAINER: {
        return (a.container > b.container) - (a.container < b.container);
    }
    default:
        return 0;
    }
}
struct inline_inset inline_inset_clone(struct inline_inset x) {
    return x;
}
bool inline_inset_equal(struct inline_inset a, struct inline_inset b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case INLINE_INSET_REGION:
        return a.region == b.region;
    case INLINE_INSET_WINDOW:
        return a.window.screen == b.window.screen;
    default:
        return true;
    }
}
int inline_inset_compare(struct inline_inset a, struct inline_inset b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case INLINE_INSET_REGION: {
        return (a.region > b.region) - (a.region < b.region);
    }
    case INLINE_INSET_WINDOW: {
        return (a.window.screen > b.window.screen) - (a.window.screen < b.window.screen);
    }
    default:
        return 0;
    }
}
struct env_term env_term_clone(const struct env_term *x) {
    return *x;
}
bool env_term_equal(const struct env_term *a, const struct env_term *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ENV_TERM_INSET:
        return a->inset == b->inset;
    case ENV_TERM_SEGMENT:
        return a->segment.first == b->segment.first && a->segment.second == b->segment.second && a->segment.third == b->segment.third;
    case ENV_TERM_REGION:
        return a->region.region == b->region.region && a->region.edge == b->region.edge;
    case ENV_TERM_TITLE_BAR:
        return a->title_bar == b->title_bar;
    case ENV_TERM_TITLE_BAR_OR:
        return a->title_bar_or.variable == b->title_bar_or.variable && a->title_bar_or.first == b->title_bar_or.first && a->title_bar_or.second == b->title_bar_or.second;
    case ENV_TERM_LOCAL:
        return a->local == b->local;
    case ENV_TERM_LOCAL_REGION:
        return a->local_region.region == b->local_region.region && a->local_region.edge == b->local_region.edge;
    case ENV_TERM_WINDOW_INSET:
        return a->window_inset.maximum == b->window_inset.maximum && a->window_inset.edge == b->window_inset.edge && u32_option_equal(a->window_inset.floor, b->window_inset.floor);
    case ENV_TERM_BAR:
        return a->bar == b->bar;
    case ENV_TERM_INLINE:
        return inline_inset_equal(a->inline_.first, b->inline_.first) && a->inline_.second == b->inline_.second && u32_option_equal(a->inline_.third, b->inline_.third);
    case ENV_TERM_INPUT:
        return calc_unit_equal(a->input, b->input);
    default:
        return true;
    }
}
int env_term_compare(const struct env_term *a, const struct env_term *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ENV_TERM_INSET: {
        return (a->inset > b->inset) - (a->inset < b->inset);
    }
    case ENV_TERM_SEGMENT: {
        int order = (a->segment.first > b->segment.first) - (a->segment.first < b->segment.first);
        if (!order) order = (a->segment.second > b->segment.second) - (a->segment.second < b->segment.second);
        return order ? order : (a->segment.third > b->segment.third) - (a->segment.third < b->segment.third);
    }
    case ENV_TERM_REGION: {
        int order = (a->region.region > b->region.region) - (a->region.region < b->region.region);
        return order ? order : (a->region.edge > b->region.edge) - (a->region.edge < b->region.edge);
    }
    case ENV_TERM_TITLE_BAR: {
        return (a->title_bar > b->title_bar) - (a->title_bar < b->title_bar);
    }
    case ENV_TERM_TITLE_BAR_OR: {
        int order = (a->title_bar_or.variable > b->title_bar_or.variable) - (a->title_bar_or.variable < b->title_bar_or.variable);
        if (!order) order = (a->title_bar_or.first > b->title_bar_or.first) - (a->title_bar_or.first < b->title_bar_or.first);
        return order ? order : (a->title_bar_or.second > b->title_bar_or.second) - (a->title_bar_or.second < b->title_bar_or.second);
    }
    case ENV_TERM_LOCAL: {
        return (a->local > b->local) - (a->local < b->local);
    }
    case ENV_TERM_LOCAL_REGION: {
        int order = (a->local_region.region > b->local_region.region) - (a->local_region.region < b->local_region.region);
        return order ? order : (a->local_region.edge > b->local_region.edge) - (a->local_region.edge < b->local_region.edge);
    }
    case ENV_TERM_WINDOW_INSET: {
        int order = (a->window_inset.maximum > b->window_inset.maximum) - (a->window_inset.maximum < b->window_inset.maximum);
        if (!order) order = (a->window_inset.edge > b->window_inset.edge) - (a->window_inset.edge < b->window_inset.edge);
        return order ? order : u32_option_compare(a->window_inset.floor, b->window_inset.floor);
    }
    case ENV_TERM_BAR: {
        return (a->bar > b->bar) - (a->bar < b->bar);
    }
    case ENV_TERM_INLINE: {
        int order = inline_inset_compare(a->inline_.first, b->inline_.first);
        if (!order) order = (a->inline_.second > b->inline_.second) - (a->inline_.second < b->inline_.second);
        return order ? order : u32_option_compare(a->inline_.third, b->inline_.third);
    }
    case ENV_TERM_INPUT: {
        return calc_unit_compare(a->input, b->input);
    }
    default:
        return 0;
    }
}
struct calc_node_list calc_node_list_clone(struct calc_node_list x) {
    struct calc_node_list copy = COPY(x);
    EACH (item, copy) *item = calc_node_clone(item);
    return copy;
}
bool calc_node_list_equal(struct calc_node_list a, struct calc_node_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(calc_node_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int calc_node_list_compare(struct calc_node_list a, struct calc_node_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = calc_node_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct calc_node calc_node_clone(const struct calc_node *x) {
    struct calc_node copy = *x;
    switch (copy.kind) {
    case CALC_NODE_SUM:
        copy.sum = calc_node_list_clone(copy.sum);
        break;
    case CALC_NODE_PRODUCT:
        copy.product = calc_node_list_clone(copy.product);
        break;
    case CALC_NODE_NEGATE:
        copy.negate = copy.negate ? BOX(calc_node_clone(copy.negate)) : nullptr;
        break;
    case CALC_NODE_INVERT:
        copy.invert = copy.invert ? BOX(calc_node_clone(copy.invert)) : nullptr;
        break;
    case CALC_NODE_MIN:
        copy.min = calc_node_list_clone(copy.min);
        break;
    case CALC_NODE_MAX:
        copy.max = calc_node_list_clone(copy.max);
        break;
    case CALC_NODE_CLAMP:
        copy.clamp = copy.clamp ? BOX(calc_node_option_x3_clone(copy.clamp)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
int calc_node_compare(const struct calc_node *a, const struct calc_node *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CALC_NODE_VALUE: {
        int order = (a->value.value > b->value.value) - (a->value.value < b->value.value);
        return order ? order : calc_unit_compare(a->value.unit, b->value.unit);
    }
    case CALC_NODE_ENV: {
        return env_term_compare(&a->env, &b->env);
    }
    case CALC_NODE_SUM: {
        return calc_node_list_compare(a->sum, b->sum);
    }
    case CALC_NODE_PRODUCT: {
        return calc_node_list_compare(a->product, b->product);
    }
    case CALC_NODE_NEGATE: {
        return (!a->negate || !b->negate ? !!a->negate - !!b->negate : calc_node_compare(a->negate, b->negate));
    }
    case CALC_NODE_INVERT: {
        return (!a->invert || !b->invert ? !!a->invert - !!b->invert : calc_node_compare(a->invert, b->invert));
    }
    case CALC_NODE_MIN: {
        return calc_node_list_compare(a->min, b->min);
    }
    case CALC_NODE_MAX: {
        return calc_node_list_compare(a->max, b->max);
    }
    case CALC_NODE_CLAMP: {
        return (!a->clamp || !b->clamp ? !!a->clamp - !!b->clamp : calc_node_option_x3_compare(a->clamp, b->clamp));
    }
    default:
        return 0;
    }
}
struct style_style_calc_entry style_style_calc_entry_clone(const struct style_style_calc_entry *x) {
    struct style_style_calc_entry copy = *x;
    switch (copy.kind) {
    case STYLE_STYLE_CALC_ENTRY_TREE:
        copy.tree = calc_node_clone(&copy.tree);
        break;
    default:
        break;
    }
    return copy;
}
bool style_style_calc_entry_equal(const struct style_style_calc_entry *a, const struct style_style_calc_entry *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STYLE_STYLE_CALC_ENTRY_TREE:
        return calc_node_equal(&a->tree, &b->tree);
    case STYLE_STYLE_CALC_ENTRY_TEXT:
        return slice_equal(a->text.text, b->text.text) && a->text.row == b->text.row;
    default:
        return true;
    }
}
int style_style_calc_entry_compare(const struct style_style_calc_entry *a, const struct style_style_calc_entry *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STYLE_STYLE_CALC_ENTRY_TREE: {
        return calc_node_compare(&a->tree, &b->tree);
    }
    case STYLE_STYLE_CALC_ENTRY_TEXT: {
        int order = slice_compare(a->text.text, b->text.text);
        return order ? order : (a->text.row > b->text.row) - (a->text.row < b->text.row);
    }
    default:
        return 0;
    }
}
struct parse_refused parse_refused_clone(struct parse_refused x) {
    return x;
}
bool parse_refused_equal(struct parse_refused a, struct parse_refused b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PARSE_REFUSED_ENV:
        return a.env == b.env;
    case PARSE_REFUSED_COMPARISON:
        return slice_equal(a.comparison, b.comparison);
    default:
        return true;
    }
}
int parse_refused_compare(struct parse_refused a, struct parse_refused b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PARSE_REFUSED_ENV: {
        return (a.env > b.env) - (a.env < b.env);
    }
    case PARSE_REFUSED_COMPARISON: {
        return slice_compare(a.comparison, b.comparison);
    }
    default:
        return 0;
    }
}
struct fail fail_clone(const struct fail *x) {
    return *x;
}
bool fail_equal(const struct fail *a, const struct fail *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FAIL_ENV:
        return a->env == b->env;
    case FAIL_WHY:
        return slice_equal(a->why, b->why);
    default:
        return true;
    }
}
int fail_compare(const struct fail *a, const struct fail *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FAIL_ENV: {
        return (a->env > b->env) - (a->env < b->env);
    }
    case FAIL_WHY: {
        return slice_compare(a->why, b->why);
    }
    default:
        return 0;
    }
}
struct calc calc_clone(const struct calc *x) {
    return *x;
}
bool calc_equal(const struct calc *a, const struct calc *b) {
    return a->values == b->values && a->limited == b->limited && a->mode == b->mode && size_option_equal(a->pixel, b->pixel) && a->owner_read == b->owner_read && a->comparisons == b->comparisons;
}
int calc_compare(const struct calc *a, const struct calc *b) {
    int order = (a->values > b->values) - (a->values < b->values);
    if (!order) order = (a->limited > b->limited) - (a->limited < b->limited);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = size_option_compare(a->pixel, b->pixel);
    if (!order) order = (a->owner_read > b->owner_read) - (a->owner_read < b->owner_read);
    return order ? order : (a->comparisons > b->comparisons) - (a->comparisons < b->comparisons);
}
struct substitute_sink substitute_sink_clone(const struct substitute_sink *x) {
    return *x;
}
bool substitute_sink_equal(const struct substitute_sink *a, const struct substitute_sink *b) {
    return slice_equal(a->out, b->out) && size_size_pair_option_equal(a->prev, b->prev) && slice_equal(a->scratch, b->scratch);
}
int substitute_sink_compare(const struct substitute_sink *a, const struct substitute_sink *b) {
    int order = slice_compare(a->out, b->out);
    if (!order) order = size_size_pair_option_compare(a->prev, b->prev);
    return order ? order : slice_compare(a->scratch, b->scratch);
}
struct rect rect_clone(struct rect x) {
    return x;
}
bool rect_equal(struct rect a, struct rect b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}
int rect_compare(struct rect a, struct rect b) {
    int order = (a.x > b.x) - (a.x < b.x);
    if (!order) order = (a.y > b.y) - (a.y < b.y);
    if (!order) order = (a.width > b.width) - (a.width < b.width);
    return order ? order : (a.height > b.height) - (a.height < b.height);
}
struct rect_list rect_list_clone(struct rect_list x) {
    struct rect_list copy = COPY(x);
    return copy;
}
bool rect_list_equal(struct rect_list a, struct rect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(rect_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int rect_list_compare(struct rect_list a, struct rect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = rect_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct rect_option rect_option_clone(struct rect_option x) {
    return x;
}
bool rect_option_equal(struct rect_option a, struct rect_option b) {
    return a.some == b.some && (!a.some || rect_equal(a.value, b.value));
}
int rect_option_compare(struct rect_option a, struct rect_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rect_compare(a.value, b.value);
}
struct env_env env_env_clone(const struct env_env *x) {
    struct env_env copy = *x;
    copy.segments = rect_list_clone(copy.segments);
    return copy;
}
bool env_env_equal(const struct env_env *a, const struct env_env *b) {
    return a->top == b->top && a->right == b->right && a->bottom == b->bottom && a->left == b->left && a->cols == b->cols && a->rows == b->rows && rect_list_equal(a->segments, b->segments) && a->viewport_width == b->viewport_width && a->viewport_height == b->viewport_height && a->cell_borders == b->cell_borders && f32_option_equal(a->border_scale, b->border_scale) && a->cell_spaces == b->cell_spaces && control_text_styles_option_equal(a->control_text_styles, b->control_text_styles) && button_fonts_option_equal(a->button_fonts, b->button_fonts) && f32_f32_pair_option_equal(a->screen, b->screen) && f32_x4_x5_option_equal(a->regions, b->regions) && rect_option_equal(a->titlebar_area, b->titlebar_area) && a->root_font_size == b->root_font_size && f32_x4_option_equal(a->root_local, b->root_local) && f32_x4_option_equal(a->local, b->local);
}
int env_env_compare(const struct env_env *a, const struct env_env *b) {
    int order = (a->top > b->top) - (a->top < b->top);
    if (!order) order = (a->right > b->right) - (a->right < b->right);
    if (!order) order = (a->bottom > b->bottom) - (a->bottom < b->bottom);
    if (!order) order = (a->left > b->left) - (a->left < b->left);
    if (!order) order = (a->cols > b->cols) - (a->cols < b->cols);
    if (!order) order = (a->rows > b->rows) - (a->rows < b->rows);
    if (!order) order = rect_list_compare(a->segments, b->segments);
    if (!order) order = (a->viewport_width > b->viewport_width) - (a->viewport_width < b->viewport_width);
    if (!order) order = (a->viewport_height > b->viewport_height) - (a->viewport_height < b->viewport_height);
    if (!order) order = (a->cell_borders > b->cell_borders) - (a->cell_borders < b->cell_borders);
    if (!order) order = f32_option_compare(a->border_scale, b->border_scale);
    if (!order) order = (a->cell_spaces > b->cell_spaces) - (a->cell_spaces < b->cell_spaces);
    if (!order) order = control_text_styles_option_compare(a->control_text_styles, b->control_text_styles);
    if (!order) order = button_fonts_option_compare(a->button_fonts, b->button_fonts);
    if (!order) order = f32_f32_pair_option_compare(a->screen, b->screen);
    if (!order) order = f32_x4_x5_option_compare(a->regions, b->regions);
    if (!order) order = rect_option_compare(a->titlebar_area, b->titlebar_area);
    if (!order) order = (a->root_font_size > b->root_font_size) - (a->root_font_size < b->root_font_size);
    if (!order) order = f32_x4_option_compare(a->root_local, b->root_local);
    return order ? order : f32_x4_option_compare(a->local, b->local);
}
struct hooks hooks_clone(const struct hooks *x) {
    return *x;
}
bool hooks_equal(const struct hooks *a, const struct hooks *b) {
    return a->term == b->term && a->resolve == b->resolve && a->css == b->css && a->decode == b->decode;
}
int hooks_compare(const struct hooks *a, const struct hooks *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct grid_parsers grid_parsers_clone(const struct grid_parsers *x) {
    return *x;
}
bool grid_parsers_equal(const struct grid_parsers *a, const struct grid_parsers *b) {
    return a->tracks == b->tracks && a->placement == b->placement && a->tracks_finite == b->tracks_finite && a->tracks_valid == b->tracks_valid && a->placement_valid == b->placement_valid && a->placement_css == b->placement_css && a->set_dynamic == b->set_dynamic && a->decode == b->decode && a->encode == b->encode;
}
int grid_parsers_compare(const struct grid_parsers *a, const struct grid_parsers *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct grid_track_min grid_track_min_clone(const struct grid_track_min *x) {
    struct grid_track_min copy = *x;
    switch (copy.kind) {
    case GRID_TRACK_MIN_CALC:
        copy.calc = calc_comparison_clone(&copy.calc);
        break;
    default:
        break;
    }
    return copy;
}
bool grid_track_min_equal(const struct grid_track_min *a, const struct grid_track_min *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRID_TRACK_MIN_POINTS:
        return a->points == b->points;
    case GRID_TRACK_MIN_PERCENT:
        return a->percent == b->percent;
    case GRID_TRACK_MIN_CALC:
        return calc_comparison_equal(&a->calc, &b->calc);
    default:
        return true;
    }
}
int grid_track_min_compare(const struct grid_track_min *a, const struct grid_track_min *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRID_TRACK_MIN_POINTS: {
        return (a->points > b->points) - (a->points < b->points);
    }
    case GRID_TRACK_MIN_PERCENT: {
        return (a->percent > b->percent) - (a->percent < b->percent);
    }
    case GRID_TRACK_MIN_CALC: {
        return calc_comparison_compare(&a->calc, &b->calc);
    }
    default:
        return 0;
    }
}
struct grid_track_max grid_track_max_clone(const struct grid_track_max *x) {
    struct grid_track_max copy = *x;
    switch (copy.kind) {
    case GRID_TRACK_MAX_CALC:
        copy.calc = calc_comparison_clone(&copy.calc);
        break;
    default:
        break;
    }
    return copy;
}
bool grid_track_max_equal(const struct grid_track_max *a, const struct grid_track_max *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRID_TRACK_MAX_FR:
        return a->fr == b->fr;
    case GRID_TRACK_MAX_POINTS:
        return a->points == b->points;
    case GRID_TRACK_MAX_PERCENT:
        return a->percent == b->percent;
    case GRID_TRACK_MAX_CALC:
        return calc_comparison_equal(&a->calc, &b->calc);
    default:
        return true;
    }
}
int grid_track_max_compare(const struct grid_track_max *a, const struct grid_track_max *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRID_TRACK_MAX_FR: {
        return (a->fr > b->fr) - (a->fr < b->fr);
    }
    case GRID_TRACK_MAX_POINTS: {
        return (a->points > b->points) - (a->points < b->points);
    }
    case GRID_TRACK_MAX_PERCENT: {
        return (a->percent > b->percent) - (a->percent < b->percent);
    }
    case GRID_TRACK_MAX_CALC: {
        return calc_comparison_compare(&a->calc, &b->calc);
    }
    default:
        return 0;
    }
}
struct grid_fit_content grid_fit_content_clone(struct grid_fit_content x) {
    return x;
}
bool grid_fit_content_equal(struct grid_fit_content a, struct grid_fit_content b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case GRID_FIT_CONTENT_POINTS:
        return a.points == b.points;
    case GRID_FIT_CONTENT_PERCENT:
        return a.percent == b.percent;
    default:
        return true;
    }
}
int grid_fit_content_compare(struct grid_fit_content a, struct grid_fit_content b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case GRID_FIT_CONTENT_POINTS: {
        return (a.points > b.points) - (a.points < b.points);
    }
    case GRID_FIT_CONTENT_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    default:
        return 0;
    }
}
struct grid_track grid_track_clone(const struct grid_track *x) {
    struct grid_track copy = *x;
    switch (copy.kind) {
    case GRID_TRACK_CALC:
        copy.calc = calc_comparison_clone(&copy.calc);
        break;
    case GRID_TRACK_MIN_MAX:
        copy.min_max.minimum = grid_track_min_clone(&copy.min_max.minimum);
        copy.min_max.maximum = grid_track_max_clone(&copy.min_max.maximum);
        break;
    default:
        break;
    }
    return copy;
}
bool grid_track_equal(const struct grid_track *a, const struct grid_track *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRID_TRACK_FR:
        return a->fr == b->fr;
    case GRID_TRACK_POINTS:
        return a->points == b->points;
    case GRID_TRACK_PERCENT:
        return a->percent == b->percent;
    case GRID_TRACK_CALC:
        return calc_comparison_equal(&a->calc, &b->calc);
    case GRID_TRACK_FIT_CONTENT:
        return grid_fit_content_equal(a->fit_content, b->fit_content);
    case GRID_TRACK_MIN_MAX:
        return grid_track_min_equal(&a->min_max.minimum, &b->min_max.minimum) && grid_track_max_equal(&a->min_max.maximum, &b->min_max.maximum);
    default:
        return true;
    }
}
int grid_track_compare(const struct grid_track *a, const struct grid_track *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRID_TRACK_FR: {
        return (a->fr > b->fr) - (a->fr < b->fr);
    }
    case GRID_TRACK_POINTS: {
        return (a->points > b->points) - (a->points < b->points);
    }
    case GRID_TRACK_PERCENT: {
        return (a->percent > b->percent) - (a->percent < b->percent);
    }
    case GRID_TRACK_CALC: {
        return calc_comparison_compare(&a->calc, &b->calc);
    }
    case GRID_TRACK_FIT_CONTENT: {
        return grid_fit_content_compare(a->fit_content, b->fit_content);
    }
    case GRID_TRACK_MIN_MAX: {
        int order = grid_track_min_compare(&a->min_max.minimum, &b->min_max.minimum);
        return order ? order : grid_track_max_compare(&a->min_max.maximum, &b->min_max.maximum);
    }
    default:
        return 0;
    }
}
struct grid_repeat_count grid_repeat_count_clone(struct grid_repeat_count x) {
    return x;
}
bool grid_repeat_count_equal(struct grid_repeat_count a, struct grid_repeat_count b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case GRID_REPEAT_COUNT_COUNT:
        return a.count == b.count;
    default:
        return true;
    }
}
int grid_repeat_count_compare(struct grid_repeat_count a, struct grid_repeat_count b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case GRID_REPEAT_COUNT_COUNT: {
        return (a.count > b.count) - (a.count < b.count);
    }
    default:
        return 0;
    }
}
struct grid_track_list grid_track_list_clone(struct grid_track_list x) {
    struct grid_track_list copy = COPY(x);
    EACH (item, copy) *item = grid_track_clone(item);
    return copy;
}
bool grid_track_list_equal(struct grid_track_list a, struct grid_track_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(grid_track_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int grid_track_list_compare(struct grid_track_list a, struct grid_track_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = grid_track_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct grid_repeat grid_repeat_clone(const struct grid_repeat *x) {
    struct grid_repeat copy = *x;
    copy.tracks = grid_track_list_clone(copy.tracks);
    copy.line_names = slice_list_list_clone(copy.line_names);
    return copy;
}
bool grid_repeat_equal(const struct grid_repeat *a, const struct grid_repeat *b) {
    return grid_repeat_count_equal(a->count, b->count) && grid_track_list_equal(a->tracks, b->tracks) && slice_list_list_equal(a->line_names, b->line_names);
}
int grid_repeat_compare(const struct grid_repeat *a, const struct grid_repeat *b) {
    int order = grid_repeat_count_compare(a->count, b->count);
    if (!order) order = grid_track_list_compare(a->tracks, b->tracks);
    return order ? order : slice_list_list_compare(a->line_names, b->line_names);
}
struct grid_track_component grid_track_component_clone(const struct grid_track_component *x) {
    struct grid_track_component copy = *x;
    switch (copy.kind) {
    case GRID_TRACK_COMPONENT_SINGLE:
        copy.single = grid_track_clone(&copy.single);
        break;
    case GRID_TRACK_COMPONENT_REPEAT:
        copy.repeat = grid_repeat_clone(&copy.repeat);
        break;
    default:
        break;
    }
    return copy;
}
bool grid_track_component_equal(const struct grid_track_component *a, const struct grid_track_component *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRID_TRACK_COMPONENT_SINGLE:
        return grid_track_equal(&a->single, &b->single);
    case GRID_TRACK_COMPONENT_REPEAT:
        return grid_repeat_equal(&a->repeat, &b->repeat);
    default:
        return true;
    }
}
int grid_track_component_compare(const struct grid_track_component *a, const struct grid_track_component *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRID_TRACK_COMPONENT_SINGLE: {
        return grid_track_compare(&a->single, &b->single);
    }
    case GRID_TRACK_COMPONENT_REPEAT: {
        return grid_repeat_compare(&a->repeat, &b->repeat);
    }
    default:
        return 0;
    }
}
struct placement_part placement_part_clone(const struct placement_part *x) {
    return *x;
}
bool placement_part_equal(const struct placement_part *a, const struct placement_part *b) {
    return a->span == b->span && i32_option_equal(a->number, b->number) && slice_option_equal(a->ident, b->ident);
}
int placement_part_compare(const struct placement_part *a, const struct placement_part *b) {
    int order = (a->span > b->span) - (a->span < b->span);
    if (!order) order = i32_option_compare(a->number, b->number);
    return order ? order : slice_option_compare(a->ident, b->ident);
}
struct parsed_tracks parsed_tracks_clone(const struct parsed_tracks *x) {
    struct parsed_tracks copy = *x;
    copy.tracks = grid_track_component_list_clone(copy.tracks);
    copy.line_names = slice_list_list_clone(copy.line_names);
    return copy;
}
bool parsed_tracks_equal(const struct parsed_tracks *a, const struct parsed_tracks *b) {
    return grid_track_component_list_equal(a->tracks, b->tracks) && slice_list_list_equal(a->line_names, b->line_names);
}
int parsed_tracks_compare(const struct parsed_tracks *a, const struct parsed_tracks *b) {
    int order = grid_track_component_list_compare(a->tracks, b->tracks);
    return order ? order : slice_list_list_compare(a->line_names, b->line_names);
}
struct u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_clone(struct u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map x) {
    struct u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map copy = COPY(x);
    EACH (item, copy) {
        item->key = u8_list_clone(item->key);
        item->value = SHARE(item->value);
    }
    return copy;
}
bool u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_equal(struct u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map a, struct u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_list_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && style_intern_value_u8_list_style_style_calc_entry_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_compare(struct u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map a, struct u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_list_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : style_intern_value_u8_list_style_style_calc_entry_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_style_intern_value_u8_list_style_style_calc_entry_shared_map size_style_intern_value_u8_list_style_style_calc_entry_shared_map_clone(struct size_style_intern_value_u8_list_style_style_calc_entry_shared_map x) {
    struct size_style_intern_value_u8_list_style_style_calc_entry_shared_map copy = COPY(x);
    EACH (item, copy) {
        item->value = SHARE(item->value);
    }
    return copy;
}
bool size_style_intern_value_u8_list_style_style_calc_entry_shared_map_equal(struct size_style_intern_value_u8_list_style_style_calc_entry_shared_map a, struct size_style_intern_value_u8_list_style_style_calc_entry_shared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && style_intern_value_u8_list_style_style_calc_entry_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int size_style_intern_value_u8_list_style_style_calc_entry_shared_map_compare(struct size_style_intern_value_u8_list_style_style_calc_entry_shared_map a, struct size_style_intern_value_u8_list_style_style_calc_entry_shared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : style_intern_value_u8_list_style_style_calc_entry_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct codec_writer codec_writer_clone(const struct codec_writer *x) {
    struct codec_writer copy = *x;
    copy.buf = u8_list_clone(copy.buf);
    return copy;
}
bool codec_writer_equal(const struct codec_writer *a, const struct codec_writer *b) {
    return u8_list_equal(a->buf, b->buf);
}
int codec_writer_compare(const struct codec_writer *a, const struct codec_writer *b) {
    return u8_list_compare(a->buf, b->buf);
}
struct intern_table_u8_list_style_style_calc_entry intern_table_u8_list_style_style_calc_entry_clone(const struct intern_table_u8_list_style_style_calc_entry *x) {
    struct intern_table_u8_list_style_style_calc_entry copy = *x;
    copy.keys = u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_clone(copy.keys);
    copy.ids = size_style_intern_value_u8_list_style_style_calc_entry_shared_map_clone(copy.ids);
    copy.scratch = codec_writer_clone(&copy.scratch);
    return copy;
}
bool intern_table_u8_list_style_style_calc_entry_equal(const struct intern_table_u8_list_style_style_calc_entry *a, const struct intern_table_u8_list_style_style_calc_entry *b) {
    return u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_equal(a->keys, b->keys) && size_style_intern_value_u8_list_style_style_calc_entry_shared_map_equal(a->ids, b->ids) && a->next == b->next && a->peak == b->peak && codec_writer_equal(&a->scratch, &b->scratch);
}
int intern_table_u8_list_style_style_calc_entry_compare(const struct intern_table_u8_list_style_style_calc_entry *a, const struct intern_table_u8_list_style_style_calc_entry *b) {
    int order = u8_list_style_intern_value_u8_list_style_style_calc_entry_shared_map_compare(a->keys, b->keys);
    if (!order) order = size_style_intern_value_u8_list_style_style_calc_entry_shared_map_compare(a->ids, b->ids);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = (a->peak > b->peak) - (a->peak < b->peak);
    return order ? order : codec_writer_compare(&a->scratch, &b->scratch);
}
struct style_intern_value_u8_list_style_style_calc_entry style_intern_value_u8_list_style_style_calc_entry_clone(const struct style_intern_value_u8_list_style_style_calc_entry *x) {
    struct style_intern_value_u8_list_style_style_calc_entry copy = *x;
    copy.key = u8_list_clone(copy.key);
    copy.value = style_style_calc_entry_clone(&copy.value);
    return copy;
}
bool style_intern_value_u8_list_style_style_calc_entry_equal(const struct style_intern_value_u8_list_style_style_calc_entry *a, const struct style_intern_value_u8_list_style_style_calc_entry *b) {
    return a->id == b->id && u8_list_equal(a->key, b->key) && style_style_calc_entry_equal(&a->value, &b->value) && (a->table == b->table || (a->table && b->table && intern_table_u8_list_style_style_calc_entry_equal(a->table, b->table)));
}
int style_intern_value_u8_list_style_style_calc_entry_compare(const struct style_intern_value_u8_list_style_style_calc_entry *a, const struct style_intern_value_u8_list_style_style_calc_entry *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    if (!order) order = u8_list_compare(a->key, b->key);
    if (!order) order = style_style_calc_entry_compare(&a->value, &b->value);
    return order ? order : (!a->table || !b->table ? !!a->table - !!b->table : intern_table_u8_list_style_style_calc_entry_compare(a->table, b->table));
}
struct sheet_metric sheet_metric_clone(const struct sheet_metric *x) {
    return *x;
}
bool sheet_metric_equal(const struct sheet_metric *a, const struct sheet_metric *b) {
    return (a->row == b->row || (a->row && b->row && metric_equal(a->row, b->row))) && a->inset == b->inset;
}
int sheet_metric_compare(const struct sheet_metric *a, const struct sheet_metric *b) {
    int order = (!a->row || !b->row ? !!a->row - !!b->row : metric_compare(a->row, b->row));
    return order ? order : (a->inset > b->inset) - (a->inset < b->inset);
}
struct profiled_source profiled_source_clone(const struct profiled_source *x) {
    return *x;
}
bool profiled_source_equal(const struct profiled_source *a, const struct profiled_source *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PROFILED_SOURCE_NAMED:
        return slice_equal(a->named, b->named);
    case PROFILED_SOURCE_ICC:
        return slice_equal(a->icc.src, b->icc.src) && slice_equal(a->icc.intent, b->icc.intent);
    default:
        return true;
    }
}
int profiled_source_compare(const struct profiled_source *a, const struct profiled_source *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PROFILED_SOURCE_NAMED: {
        return slice_compare(a->named, b->named);
    }
    case PROFILED_SOURCE_ICC: {
        int order = slice_compare(a->icc.src, b->icc.src);
        return order ? order : slice_compare(a->icc.intent, b->icc.intent);
    }
    default:
        return 0;
    }
}
struct profiled_value profiled_value_clone(const struct profiled_value *x) {
    struct profiled_value copy = *x;
    copy.components = f32_list_clone(copy.components);
    return copy;
}
bool profiled_value_equal(const struct profiled_value *a, const struct profiled_value *b) {
    return profiled_source_equal(&a->source, &b->source) && f32_list_equal(a->components, b->components) && a->alpha == b->alpha && slice_equal(a->text, b->text);
}
int profiled_value_compare(const struct profiled_value *a, const struct profiled_value *b) {
    int order = profiled_source_compare(&a->source, &b->source);
    if (!order) order = f32_list_compare(a->components, b->components);
    if (!order) order = (a->alpha > b->alpha) - (a->alpha < b->alpha);
    return order ? order : slice_compare(a->text, b->text);
}
struct declaration_scope declaration_scope_clone(const struct declaration_scope *x) {
    struct declaration_scope copy = *x;
    copy.previous = slice_slice_slice_triple_list_clone(copy.previous);
    return copy;
}
bool declaration_scope_equal(const struct declaration_scope *a, const struct declaration_scope *b) {
    return slice_slice_slice_triple_list_equal(a->previous, b->previous);
}
int declaration_scope_compare(const struct declaration_scope *a, const struct declaration_scope *b) {
    return slice_slice_slice_triple_list_compare(a->previous, b->previous);
}
struct relative_unit relative_unit_clone(const struct relative_unit *x) {
    struct relative_unit copy = *x;
    switch (copy.kind) {
    case RELATIVE_UNIT_FONT_MATH:
        copy.font_math = calc_comparison_clone(&copy.font_math);
        break;
    default:
        break;
    }
    return copy;
}
bool relative_unit_equal(const struct relative_unit *a, const struct relative_unit *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RELATIVE_UNIT_VIEWPORT:
        return a->viewport == b->viewport;
    case RELATIVE_UNIT_TEXT_STYLE:
        return a->text_style == b->text_style;
    case RELATIVE_UNIT_RAMP:
        return a->ramp == b->ramp;
    case RELATIVE_UNIT_TEXT_STYLE_AT_MOST:
        return a->text_style_at_most == b->text_style_at_most;
    case RELATIVE_UNIT_FONT_MATH:
        return calc_comparison_equal(&a->font_math, &b->font_math);
    default:
        return true;
    }
}
int relative_unit_compare(const struct relative_unit *a, const struct relative_unit *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RELATIVE_UNIT_VIEWPORT: {
        return (a->viewport > b->viewport) - (a->viewport < b->viewport);
    }
    case RELATIVE_UNIT_TEXT_STYLE: {
        return (a->text_style > b->text_style) - (a->text_style < b->text_style);
    }
    case RELATIVE_UNIT_RAMP: {
        return (a->ramp > b->ramp) - (a->ramp < b->ramp);
    }
    case RELATIVE_UNIT_TEXT_STYLE_AT_MOST: {
        return (a->text_style_at_most > b->text_style_at_most) - (a->text_style_at_most < b->text_style_at_most);
    }
    case RELATIVE_UNIT_FONT_MATH: {
        return calc_comparison_compare(&a->font_math, &b->font_math);
    }
    default:
        return 0;
    }
}
struct platform_color platform_color_clone(const struct platform_color *x) {
    return *x;
}
bool platform_color_equal(const struct platform_color *a, const struct platform_color *b) {
    return slice_option_equal(a->ios, b->ios) && slice_option_equal(a->macos, b->macos) && slice_option_equal(a->web, b->web) && color_value_equal(a->fallback, b->fallback) && slice_equal(a->text, b->text);
}
int platform_color_compare(const struct platform_color *a, const struct platform_color *b) {
    int order = slice_option_compare(a->ios, b->ios);
    if (!order) order = slice_option_compare(a->macos, b->macos);
    if (!order) order = slice_option_compare(a->web, b->web);
    if (!order) order = color_value_compare(a->fallback, b->fallback);
    return order ? order : slice_compare(a->text, b->text);
}
struct accent_scope accent_scope_clone(const struct accent_scope *x) {
    return *x;
}
bool accent_scope_equal(const struct accent_scope *a, const struct accent_scope *b) {
    return color_value_option_equal(a->previous, b->previous);
}
int accent_scope_compare(const struct accent_scope *a, const struct accent_scope *b) {
    return color_value_option_compare(a->previous, b->previous);
}
struct u8_color_value_pair_list u8_color_value_pair_list_clone(struct u8_color_value_pair_list x) {
    struct u8_color_value_pair_list copy = COPY(x);
    return copy;
}
bool u8_color_value_pair_list_equal(struct u8_color_value_pair_list a, struct u8_color_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_color_value_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u8_color_value_pair_list_compare(struct u8_color_value_pair_list a, struct u8_color_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_color_value_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct holder holder_clone(const struct holder *x) {
    return *x;
}
bool holder_equal(const struct holder *a, const struct holder *b) {
    return a->id == b->id && u64_option_equal(a->thread, b->thread);
}
int holder_compare(const struct holder *a, const struct holder *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    return order ? order : u64_option_compare(a->thread, b->thread);
}
struct holder_option holder_option_clone(struct holder_option x) {
    return x;
}
bool holder_option_equal(struct holder_option a, struct holder_option b) {
    return a.some == b.some && (!a.some || holder_equal(&a.value, &b.value));
}
int holder_option_compare(struct holder_option a, struct holder_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return holder_compare(&a.value, &b.value);
}
int keep_compare(const struct keep *a, const struct keep *b) {
    return holder_option_compare(a->_held, b->_held);
}
struct roles roles_clone(const struct roles *x) {
    struct roles copy = *x;
    copy.table = u8_color_value_pair_list_clone(copy.table);
    return copy;
}
bool roles_equal(const struct roles *a, const struct roles *b) {
    return u8_color_value_pair_list_equal(a->table, b->table) && keep_equal((struct keep *)&a->kept, (struct keep *)&b->kept) && a->generation == b->generation;
}
int roles_compare(const struct roles *a, const struct roles *b) {
    int order = u8_color_value_pair_list_compare(a->table, b->table);
    if (!order) order = keep_compare(&a->kept, &b->kept);
    return order ? order : (a->generation > b->generation) - (a->generation < b->generation);
}
struct box_shadow box_shadow_clone(const struct box_shadow *x) {
    return *x;
}
bool box_shadow_equal(const struct box_shadow *a, const struct box_shadow *b) {
    return color_value_equal(a->color, b->color) && vec2_equal(a->offset, b->offset) && a->blur == b->blur && a->spread == b->spread && a->inset == b->inset;
}
int box_shadow_compare(const struct box_shadow *a, const struct box_shadow *b) {
    int order = color_value_compare(a->color, b->color);
    if (!order) order = vec2_compare(a->offset, b->offset);
    if (!order) order = (a->blur > b->blur) - (a->blur < b->blur);
    if (!order) order = (a->spread > b->spread) - (a->spread < b->spread);
    return order ? order : (a->inset > b->inset) - (a->inset < b->inset);
}
struct style_style_theme_entry style_style_theme_entry_clone(const struct style_style_theme_entry *x) {
    return *x;
}
bool style_style_theme_entry_equal(const struct style_style_theme_entry *a, const struct style_style_theme_entry *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->value, b->value) && a->role == b->role && a->kind == b->kind && a->varies == b->varies;
}
int style_style_theme_entry_compare(const struct style_style_theme_entry *a, const struct style_style_theme_entry *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->value, b->value);
    if (!order) order = (a->role > b->role) - (a->role < b->role);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    return order ? order : (a->varies > b->varies) - (a->varies < b->varies);
}
struct style_style_theme_entry_list style_style_theme_entry_list_clone(struct style_style_theme_entry_list x) {
    struct style_style_theme_entry_list copy = COPY(x);
    return copy;
}
bool style_style_theme_entry_list_equal(struct style_style_theme_entry_list a, struct style_style_theme_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_style_theme_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int style_style_theme_entry_list_compare(struct style_style_theme_entry_list a, struct style_style_theme_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_style_theme_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_style_theme_entry_list_option style_style_theme_entry_list_option_clone(struct style_style_theme_entry_list_option x) {
    struct style_style_theme_entry_list_option copy = x;
    if (copy.some) copy.value = style_style_theme_entry_list_clone(copy.value);
    return copy;
}
bool style_style_theme_entry_list_option_equal(struct style_style_theme_entry_list_option a, struct style_style_theme_entry_list_option b) {
    return a.some == b.some && (!a.some || style_style_theme_entry_list_equal(a.value, b.value));
}
int style_style_theme_entry_list_option_compare(struct style_style_theme_entry_list_option a, struct style_style_theme_entry_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_style_theme_entry_list_compare(a.value, b.value);
}
struct theme_scope theme_scope_clone(const struct theme_scope *x) {
    struct theme_scope copy = *x;
    copy.previous = style_style_theme_entry_list_option_clone(copy.previous);
    return copy;
}
bool theme_scope_equal(const struct theme_scope *a, const struct theme_scope *b) {
    return style_style_theme_entry_list_option_equal(a->previous, b->previous);
}
int theme_scope_compare(const struct theme_scope *a, const struct theme_scope *b) {
    return style_style_theme_entry_list_option_compare(a->previous, b->previous);
}
struct type_parts type_parts_clone(const struct type_parts *x) {
    return *x;
}
bool type_parts_equal(const struct type_parts *a, const struct type_parts *b) {
    return slice_option_equal(a->style, b->style) && slice_option_equal(a->weight, b->weight) && slice_equal(a->size, b->size) && slice_option_equal(a->leading, b->leading) && slice_option_equal(a->family, b->family);
}
int type_parts_compare(const struct type_parts *a, const struct type_parts *b) {
    int order = slice_option_compare(a->style, b->style);
    if (!order) order = slice_option_compare(a->weight, b->weight);
    if (!order) order = slice_compare(a->size, b->size);
    if (!order) order = slice_option_compare(a->leading, b->leading);
    return order ? order : slice_option_compare(a->family, b->family);
}
struct wide_value wide_value_clone(const struct wide_value *x) {
    return *x;
}
bool wide_value_equal(const struct wide_value *a, const struct wide_value *b) {
    return wide_equal(&a->light, &b->light) && wide_option_equal(a->dark, b->dark) && slice_equal(a->text, b->text) && bool_x2_equal(&a->modern, &b->modern);
}
int wide_value_compare(const struct wide_value *a, const struct wide_value *b) {
    int order = wide_compare(&a->light, &b->light);
    if (!order) order = wide_option_compare(a->dark, b->dark);
    if (!order) order = slice_compare(a->text, b->text);
    return order ? order : bool_x2_compare(&a->modern, &b->modern);
}
struct u16_wide_value_shared_pair_list u16_wide_value_shared_pair_list_clone(struct u16_wide_value_shared_pair_list x) {
    struct u16_wide_value_shared_pair_list copy = COPY(x);
    EACH (item, copy) *item = u16_wide_value_shared_pair_clone((*item));
    return copy;
}
bool u16_wide_value_shared_pair_list_equal(struct u16_wide_value_shared_pair_list a, struct u16_wide_value_shared_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u16_wide_value_shared_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u16_wide_value_shared_pair_list_compare(struct u16_wide_value_shared_pair_list a, struct u16_wide_value_shared_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u16_wide_value_shared_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct values values_clone(const struct values *x) {
    struct values copy = *x;
    copy.value = u16_wide_value_shared_pair_list_clone(copy.value);
    return copy;
}
bool values_equal(const struct values *a, const struct values *b) {
    return u16_wide_value_shared_pair_list_equal(a->value, b->value);
}
int values_compare(const struct values *a, const struct values *b) {
    return u16_wide_value_shared_pair_list_compare(a->value, b->value);
}
struct parsed_half parsed_half_clone(const struct parsed_half *x) {
    return *x;
}
bool parsed_half_equal(const struct parsed_half *a, const struct parsed_half *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PARSED_HALF_WIDE:
        return wide_equal(&a->wide, &b->wide);
    case PARSED_HALF_LEGACY:
        return rgba8_equal(a->legacy.rgba, b->legacy.rgba) && wide_equal(&a->legacy.wide, &b->legacy.wide) && a->legacy.unrounded == b->legacy.unrounded;
    default:
        return true;
    }
}
int parsed_half_compare(const struct parsed_half *a, const struct parsed_half *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PARSED_HALF_WIDE: {
        return wide_compare(&a->wide, &b->wide);
    }
    case PARSED_HALF_LEGACY: {
        int order = rgba8_compare(a->legacy.rgba, b->legacy.rgba);
        if (!order) order = wide_compare(&a->legacy.wide, &b->legacy.wide);
        return order ? order : (a->legacy.unrounded > b->legacy.unrounded) - (a->legacy.unrounded < b->legacy.unrounded);
    }
    default:
        return 0;
    }
}
struct text_key text_key_clone(const struct text_key *x) {
    struct text_key copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int text_key_compare(const struct text_key *a, const struct text_key *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : wide_value_compare(a->value, b->value));
}
struct reclaim_slot reclaim_slot_clone(const struct reclaim_slot *x) {
    struct reclaim_slot copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
bool reclaim_slot_equal(const struct reclaim_slot *a, const struct reclaim_slot *b) {
    return (a->value == b->value || (a->value && b->value && wide_value_equal(a->value, b->value))) && a->generation == b->generation && a->minted == b->minted;
}
int reclaim_slot_compare(const struct reclaim_slot *a, const struct reclaim_slot *b) {
    int order = (!a->value || !b->value ? !!a->value - !!b->value : wide_value_compare(a->value, b->value));
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    return order ? order : (a->minted > b->minted) - (a->minted < b->minted);
}
struct reclaim_slot_list reclaim_slot_list_clone(struct reclaim_slot_list x) {
    struct reclaim_slot_list copy = COPY(x);
    EACH (item, copy) *item = reclaim_slot_clone(item);
    return copy;
}
bool reclaim_slot_list_equal(struct reclaim_slot_list a, struct reclaim_slot_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(reclaim_slot_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int reclaim_slot_list_compare(struct reclaim_slot_list a, struct reclaim_slot_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = reclaim_slot_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_key_u16_map text_key_u16_map_clone(struct text_key_u16_map x) {
    struct text_key_u16_map copy = COPY(x);
    EACH (item, copy) {
        item->key = text_key_clone(&item->key);
    }
    return copy;
}
bool text_key_u16_map_equal(struct text_key_u16_map a, struct text_key_u16_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(text_key_equal(&a.at[i].key, &b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int text_key_u16_map_compare(struct text_key_u16_map a, struct text_key_u16_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = text_key_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_wide_mark_box_map u64_wide_mark_box_map_clone(struct u64_wide_mark_box_map x) {
    struct u64_wide_mark_box_map copy = COPY(x);
    EACH (item, copy) {
        item->value = item->value ? BOX(*item->value) : nullptr;
    }
    return copy;
}
bool u64_wide_mark_box_map_equal(struct u64_wide_mark_box_map a, struct u64_wide_mark_box_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && wide_mark_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int u64_wide_mark_box_map_compare(struct u64_wide_mark_box_map a, struct u64_wide_mark_box_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : wide_mark_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct reclaim_table reclaim_table_clone(const struct reclaim_table *x) {
    struct reclaim_table copy = *x;
    copy.slots = reclaim_slot_list_clone(copy.slots);
    copy.free = u16_list_clone(copy.free);
    copy.by_text = text_key_u16_map_clone(copy.by_text);
    copy.holders = u64_wide_mark_box_map_clone(copy.holders);
    copy.holder_threads = u64_size_map_clone(copy.holder_threads);
    copy.batches = u64_u64_map_clone(copy.batches);
    copy.opened = u64_u64_map_clone(copy.opened);
    return copy;
}
bool reclaim_table_equal(const struct reclaim_table *a, const struct reclaim_table *b) {
    return reclaim_slot_list_equal(a->slots, b->slots) && u16_list_equal(a->free, b->free) && text_key_u16_map_equal(a->by_text, b->by_text) && u64_wide_mark_box_map_equal(a->holders, b->holders) && a->next_holder == b->next_holder && a->interns == b->interns && u64_size_map_equal(a->holder_threads, b->holder_threads) && u64_u64_map_equal(a->batches, b->batches) && u64_u64_map_equal(a->opened, b->opened) && a->next_batch == b->next_batch && a->stirred == b->stirred && a->refusals == b->refusals && a->told == b->told;
}
int reclaim_table_compare(const struct reclaim_table *a, const struct reclaim_table *b) {
    int order = reclaim_slot_list_compare(a->slots, b->slots);
    if (!order) order = u16_list_compare(a->free, b->free);
    if (!order) order = text_key_u16_map_compare(a->by_text, b->by_text);
    if (!order) order = u64_wide_mark_box_map_compare(a->holders, b->holders);
    if (!order) order = (a->next_holder > b->next_holder) - (a->next_holder < b->next_holder);
    if (!order) order = (a->interns > b->interns) - (a->interns < b->interns);
    if (!order) order = u64_size_map_compare(a->holder_threads, b->holder_threads);
    if (!order) order = u64_u64_map_compare(a->batches, b->batches);
    if (!order) order = u64_u64_map_compare(a->opened, b->opened);
    if (!order) order = (a->next_batch > b->next_batch) - (a->next_batch < b->next_batch);
    if (!order) order = (a->stirred > b->stirred) - (a->stirred < b->stirred);
    if (!order) order = (a->refusals > b->refusals) - (a->refusals < b->refusals);
    return order ? order : (a->told > b->told) - (a->told < b->told);
}
struct registry registry_clone(const struct registry *x) {
    struct registry copy = *x;
    copy.slots = reclaim_table_clone(&copy.slots);
    return copy;
}
bool registry_equal(const struct registry *a, const struct registry *b) {
    return reclaim_table_equal(&a->slots, &b->slots) && a->live == b->live;
}
int registry_compare(const struct registry *a, const struct registry *b) {
    int order = reclaim_table_compare(&a->slots, &b->slots);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct wide_mark wide_mark_clone(const struct wide_mark *x) {
    return *x;
}
bool wide_mark_equal(const struct wide_mark *a, const struct wide_mark *b) {
    return u64_x64_equal(&a->value, &b->value);
}
int wide_mark_compare(const struct wide_mark *a, const struct wide_mark *b) {
    return u64_x64_compare(&a->value, &b->value);
}
struct filter_fn filter_fn_clone(const struct filter_fn *x) {
    return *x;
}
bool filter_fn_equal(const struct filter_fn *a, const struct filter_fn *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FILTER_FN_URL:
        return slice_equal(a->url, b->url);
    case FILTER_FN_BLUR:
        return a->blur == b->blur;
    case FILTER_FN_BRIGHTNESS:
        return a->brightness == b->brightness;
    case FILTER_FN_CONTRAST:
        return a->contrast == b->contrast;
    case FILTER_FN_DROP_SHADOW:
        return a->drop_shadow.x == b->drop_shadow.x && a->drop_shadow.y == b->drop_shadow.y && a->drop_shadow.blur == b->drop_shadow.blur && color_value_option_equal(a->drop_shadow.color, b->drop_shadow.color);
    case FILTER_FN_GRAYSCALE:
        return a->grayscale == b->grayscale;
    case FILTER_FN_HUE_ROTATE:
        return a->hue_rotate == b->hue_rotate;
    case FILTER_FN_INVERT:
        return a->invert == b->invert;
    case FILTER_FN_OPACITY:
        return a->opacity == b->opacity;
    case FILTER_FN_SATURATE:
        return a->saturate == b->saturate;
    case FILTER_FN_SEPIA:
        return a->sepia == b->sepia;
    default:
        return true;
    }
}
int filter_fn_compare(const struct filter_fn *a, const struct filter_fn *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FILTER_FN_URL: {
        return slice_compare(a->url, b->url);
    }
    case FILTER_FN_BLUR: {
        return (a->blur > b->blur) - (a->blur < b->blur);
    }
    case FILTER_FN_BRIGHTNESS: {
        return (a->brightness > b->brightness) - (a->brightness < b->brightness);
    }
    case FILTER_FN_CONTRAST: {
        return (a->contrast > b->contrast) - (a->contrast < b->contrast);
    }
    case FILTER_FN_DROP_SHADOW: {
        int order = (a->drop_shadow.x > b->drop_shadow.x) - (a->drop_shadow.x < b->drop_shadow.x);
        if (!order) order = (a->drop_shadow.y > b->drop_shadow.y) - (a->drop_shadow.y < b->drop_shadow.y);
        if (!order) order = (a->drop_shadow.blur > b->drop_shadow.blur) - (a->drop_shadow.blur < b->drop_shadow.blur);
        return order ? order : color_value_option_compare(a->drop_shadow.color, b->drop_shadow.color);
    }
    case FILTER_FN_GRAYSCALE: {
        return (a->grayscale > b->grayscale) - (a->grayscale < b->grayscale);
    }
    case FILTER_FN_HUE_ROTATE: {
        return (a->hue_rotate > b->hue_rotate) - (a->hue_rotate < b->hue_rotate);
    }
    case FILTER_FN_INVERT: {
        return (a->invert > b->invert) - (a->invert < b->invert);
    }
    case FILTER_FN_OPACITY: {
        return (a->opacity > b->opacity) - (a->opacity < b->opacity);
    }
    case FILTER_FN_SATURATE: {
        return (a->saturate > b->saturate) - (a->saturate < b->saturate);
    }
    case FILTER_FN_SEPIA: {
        return (a->sepia > b->sepia) - (a->sepia < b->sepia);
    }
    default:
        return 0;
    }
}
struct attribute_length attribute_length_clone(struct attribute_length x) {
    struct attribute_length copy = x;
    copy.keywords = slice_list_clone(copy.keywords);
    return copy;
}
bool attribute_length_equal(struct attribute_length a, struct attribute_length b) {
    return a.list == b.list && slice_list_equal(a.keywords, b.keywords);
}
int attribute_length_compare(struct attribute_length a, struct attribute_length b) {
    int order = (a.list > b.list) - (a.list < b.list);
    return order ? order : slice_list_compare(a.keywords, b.keywords);
}
struct length_length length_length_clone(struct length_length x) {
    return x;
}
bool length_length_equal(struct length_length a, struct length_length b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case LENGTH_LENGTH_UNITS:
        return a.units == b.units;
    case LENGTH_LENGTH_PERCENT:
        return a.percent == b.percent;
    default:
        return true;
    }
}
int length_length_compare(struct length_length a, struct length_length b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case LENGTH_LENGTH_UNITS: {
        return (a.units > b.units) - (a.units < b.units);
    }
    case LENGTH_LENGTH_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    default:
        return 0;
    }
}
struct length_viewport length_viewport_clone(struct length_viewport x) {
    return x;
}
bool length_viewport_equal(struct length_viewport a, struct length_viewport b) {
    return (a.env == b.env || (a.env && b.env && env_env_equal(a.env, b.env))) && a.width == b.width && a.height == b.height;
}
int length_viewport_compare(struct length_viewport a, struct length_viewport b) {
    int order = (!a.env || !b.env ? !!a.env - !!b.env : env_env_compare(a.env, b.env));
    if (!order) order = (a.width > b.width) - (a.width < b.width);
    return order ? order : (a.height > b.height) - (a.height < b.height);
}
struct timeline_grammar timeline_grammar_clone(const struct timeline_grammar *x) {
    return *x;
}
bool timeline_grammar_equal(const struct timeline_grammar *a, const struct timeline_grammar *b) {
    return a->drag == b->drag && a->timeline == b->timeline && a->range == b->range && a->scope == b->scope && a->name == b->name && a->inset == b->inset;
}
int timeline_grammar_compare(const struct timeline_grammar *a, const struct timeline_grammar *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct anonymous anonymous_clone(const struct anonymous *x) {
    return *x;
}
bool anonymous_equal(const struct anonymous *a, const struct anonymous *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ANONYMOUS_SCROLL:
        return a->scroll.scroller == b->scroll.scroller && a->scroll.axis == b->scroll.axis;
    case ANONYMOUS_VIEW:
        return a->view.axis == b->view.axis && view_timeline_inset_equal(&a->view.inset, &b->view.inset);
    default:
        return true;
    }
}
int anonymous_compare(const struct anonymous *a, const struct anonymous *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ANONYMOUS_SCROLL: {
        int order = (a->scroll.scroller > b->scroll.scroller) - (a->scroll.scroller < b->scroll.scroller);
        return order ? order : (a->scroll.axis > b->scroll.axis) - (a->scroll.axis < b->scroll.axis);
    }
    case ANONYMOUS_VIEW: {
        int order = (a->view.axis > b->view.axis) - (a->view.axis < b->view.axis);
        return order ? order : view_timeline_inset_compare(&a->view.inset, &b->view.inset);
    }
    default:
        return 0;
    }
}
struct codec_reader codec_reader_clone(const struct codec_reader *x) {
    struct codec_reader copy = *x;
    copy.bytes = u8_list_clone(copy.bytes);
    return copy;
}
bool codec_reader_equal(const struct codec_reader *a, const struct codec_reader *b) {
    return u8_list_equal(a->bytes, b->bytes) && a->pos == b->pos;
}
int codec_reader_compare(const struct codec_reader *a, const struct codec_reader *b) {
    int order = u8_list_compare(a->bytes, b->bytes);
    return order ? order : (a->pos > b->pos) - (a->pos < b->pos);
}
struct f32_style_color_pair_list f32_style_color_pair_list_clone(struct f32_style_color_pair_list x) {
    struct f32_style_color_pair_list copy = COPY(x);
    return copy;
}
bool f32_style_color_pair_list_equal(struct f32_style_color_pair_list a, struct f32_style_color_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f32_style_color_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int f32_style_color_pair_list_compare(struct f32_style_color_pair_list a, struct f32_style_color_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f32_style_color_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_style_color_pair f32_style_color_pair_clone(struct f32_style_color_pair x) {
    return x;
}
bool f32_style_color_pair_equal(struct f32_style_color_pair a, struct f32_style_color_pair b) {
    return a.first == b.first && style_color_equal(a.second, b.second);
}
int f32_style_color_pair_compare(struct f32_style_color_pair a, struct f32_style_color_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : style_color_compare(a.second, b.second);
}
struct slice_corner_slice_triple slice_corner_slice_triple_clone(const struct slice_corner_slice_triple *x) {
    return *x;
}
bool slice_corner_slice_triple_equal(const struct slice_corner_slice_triple *a, const struct slice_corner_slice_triple *b) {
    return slice_equal(a->first, b->first) && corner_equal(a->second, b->second) && slice_equal(a->third, b->third);
}
int slice_corner_slice_triple_compare(const struct slice_corner_slice_triple *a, const struct slice_corner_slice_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = corner_compare(a->second, b->second);
    return order ? order : slice_compare(a->third, b->third);
}
struct slice_corner_slice_triple_x7 slice_corner_slice_triple_x7_clone(const struct slice_corner_slice_triple_x7 *x) {
    return *x;
}
bool slice_corner_slice_triple_x7_equal(const struct slice_corner_slice_triple_x7 *a, const struct slice_corner_slice_triple_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_corner_slice_triple_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int slice_corner_slice_triple_x7_compare(const struct slice_corner_slice_triple_x7 *a, const struct slice_corner_slice_triple_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_corner_slice_triple_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct corner_shape_option corner_shape_option_clone(struct corner_shape_option x) {
    return x;
}
bool corner_shape_option_equal(struct corner_shape_option a, struct corner_shape_option b) {
    return a.some == b.some && (!a.some || corner_shape_equal(&a.value, &b.value));
}
int corner_shape_option_compare(struct corner_shape_option a, struct corner_shape_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return corner_shape_compare(&a.value, &b.value);
}
struct rare_rows_option rare_rows_option_clone(struct rare_rows_option x) {
    struct rare_rows_option copy = x;
    if (copy.some) copy.value = rare_rows_clone(&copy.value);
    return copy;
}
bool rare_rows_option_equal(struct rare_rows_option a, struct rare_rows_option b) {
    return a.some == b.some && (!a.some || rare_rows_equal(&a.value, &b.value));
}
int rare_rows_option_compare(struct rare_rows_option a, struct rare_rows_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rare_rows_compare(&a.value, &b.value);
}
struct calc_node_option calc_node_option_clone(struct calc_node_option x) {
    struct calc_node_option copy = x;
    if (copy.some) copy.value = calc_node_clone(&copy.value);
    return copy;
}
bool calc_node_option_equal(struct calc_node_option a, struct calc_node_option b) {
    return a.some == b.some && (!a.some || calc_node_equal(&a.value, &b.value));
}
int calc_node_option_compare(struct calc_node_option a, struct calc_node_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return calc_node_compare(&a.value, &b.value);
}
struct calc_node_option_x3 calc_node_option_x3_clone(const struct calc_node_option_x3 *x) {
    struct calc_node_option_x3 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = calc_node_option_clone(copy.at[i]);
    return copy;
}
bool calc_node_option_x3_equal(const struct calc_node_option_x3 *a, const struct calc_node_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(calc_node_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int calc_node_option_x3_compare(const struct calc_node_option_x3 *a, const struct calc_node_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = calc_node_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shape_length_shape_length_pair shape_length_shape_length_pair_clone(struct shape_length_shape_length_pair x) {
    return x;
}
bool shape_length_shape_length_pair_equal(struct shape_length_shape_length_pair a, struct shape_length_shape_length_pair b) {
    return shape_length_equal(a.first, b.first) && shape_length_equal(a.second, b.second);
}
int shape_length_shape_length_pair_compare(struct shape_length_shape_length_pair a, struct shape_length_shape_length_pair b) {
    int order = shape_length_compare(a.first, b.first);
    return order ? order : shape_length_compare(a.second, b.second);
}
struct cold_rows_option cold_rows_option_clone(struct cold_rows_option x) {
    struct cold_rows_option copy = x;
    if (copy.some) copy.value = cold_rows_clone(&copy.value);
    return copy;
}
bool cold_rows_option_equal(struct cold_rows_option a, struct cold_rows_option b) {
    return a.some == b.some && (!a.some || cold_rows_equal(&a.value, &b.value));
}
int cold_rows_option_compare(struct cold_rows_option a, struct cold_rows_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return cold_rows_compare(&a.value, &b.value);
}
struct ordinary_rows_option ordinary_rows_option_clone(struct ordinary_rows_option x) {
    struct ordinary_rows_option copy = x;
    if (copy.some) copy.value = ordinary_rows_clone(&copy.value);
    return copy;
}
bool ordinary_rows_option_equal(struct ordinary_rows_option a, struct ordinary_rows_option b) {
    return a.some == b.some && (!a.some || ordinary_rows_equal(&a.value, &b.value));
}
int ordinary_rows_option_compare(struct ordinary_rows_option a, struct ordinary_rows_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ordinary_rows_compare(&a.value, &b.value);
}
struct gradient_kind_bool_pair gradient_kind_bool_pair_clone(const struct gradient_kind_bool_pair *x) {
    return *x;
}
bool gradient_kind_bool_pair_equal(const struct gradient_kind_bool_pair *a, const struct gradient_kind_bool_pair *b) {
    return gradient_kind_equal(&a->first, &b->first) && a->second == b->second;
}
int gradient_kind_bool_pair_compare(const struct gradient_kind_bool_pair *a, const struct gradient_kind_bool_pair *b) {
    int order = gradient_kind_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct background_image_option background_image_option_clone(struct background_image_option x) {
    struct background_image_option copy = x;
    if (copy.some) copy.value = background_image_clone(&copy.value);
    return copy;
}
bool background_image_option_equal(struct background_image_option a, struct background_image_option b) {
    return a.some == b.some && (!a.some || background_image_equal(&a.value, &b.value));
}
int background_image_option_compare(struct background_image_option a, struct background_image_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return background_image_compare(&a.value, &b.value);
}
struct parsed_tracks_option parsed_tracks_option_clone(struct parsed_tracks_option x) {
    struct parsed_tracks_option copy = x;
    if (copy.some) copy.value = parsed_tracks_clone(&copy.value);
    return copy;
}
bool parsed_tracks_option_equal(struct parsed_tracks_option a, struct parsed_tracks_option b) {
    return a.some == b.some && (!a.some || parsed_tracks_equal(&a.value, &b.value));
}
int parsed_tracks_option_compare(struct parsed_tracks_option a, struct parsed_tracks_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return parsed_tracks_compare(&a.value, &b.value);
}
struct grid_track_list_slice_list_list_pair grid_track_list_slice_list_list_pair_clone(const struct grid_track_list_slice_list_list_pair *x) {
    struct grid_track_list_slice_list_list_pair copy = *x;
    copy.first = grid_track_list_clone(copy.first);
    copy.second = slice_list_list_clone(copy.second);
    return copy;
}
bool grid_track_list_slice_list_list_pair_equal(const struct grid_track_list_slice_list_list_pair *a, const struct grid_track_list_slice_list_list_pair *b) {
    return grid_track_list_equal(a->first, b->first) && slice_list_list_equal(a->second, b->second);
}
int grid_track_list_slice_list_list_pair_compare(const struct grid_track_list_slice_list_list_pair *a, const struct grid_track_list_slice_list_list_pair *b) {
    int order = grid_track_list_compare(a->first, b->first);
    return order ? order : slice_list_list_compare(a->second, b->second);
}
struct grid_track_component_list_slice_list_list_pair grid_track_component_list_slice_list_list_pair_clone(const struct grid_track_component_list_slice_list_list_pair *x) {
    struct grid_track_component_list_slice_list_list_pair copy = *x;
    copy.first = grid_track_component_list_clone(copy.first);
    copy.second = slice_list_list_clone(copy.second);
    return copy;
}
bool grid_track_component_list_slice_list_list_pair_equal(const struct grid_track_component_list_slice_list_list_pair *a, const struct grid_track_component_list_slice_list_list_pair *b) {
    return grid_track_component_list_equal(a->first, b->first) && slice_list_list_equal(a->second, b->second);
}
int grid_track_component_list_slice_list_list_pair_compare(const struct grid_track_component_list_slice_list_list_pair *a, const struct grid_track_component_list_slice_list_list_pair *b) {
    int order = grid_track_component_list_compare(a->first, b->first);
    return order ? order : slice_list_list_compare(a->second, b->second);
}
struct grid_line_option grid_line_option_clone(struct grid_line_option x) {
    return x;
}
bool grid_line_option_equal(struct grid_line_option a, struct grid_line_option b) {
    return a.some == b.some && (!a.some || grid_line_equal(&a.value, &b.value));
}
int grid_line_option_compare(struct grid_line_option a, struct grid_line_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return grid_line_compare(&a.value, &b.value);
}
struct grid_line_grid_line_option_pair grid_line_grid_line_option_pair_clone(const struct grid_line_grid_line_option_pair *x) {
    return *x;
}
bool grid_line_grid_line_option_pair_equal(const struct grid_line_grid_line_option_pair *a, const struct grid_line_grid_line_option_pair *b) {
    return grid_line_equal(&a->first, &b->first) && grid_line_option_equal(a->second, b->second);
}
int grid_line_grid_line_option_pair_compare(const struct grid_line_grid_line_option_pair *a, const struct grid_line_grid_line_option_pair *b) {
    int order = grid_line_compare(&a->first, &b->first);
    return order ? order : grid_line_option_compare(a->second, b->second);
}
struct grid_line_grid_line_option_pair_option grid_line_grid_line_option_pair_option_clone(struct grid_line_grid_line_option_pair_option x) {
    return x;
}
bool grid_line_grid_line_option_pair_option_equal(struct grid_line_grid_line_option_pair_option a, struct grid_line_grid_line_option_pair_option b) {
    return a.some == b.some && (!a.some || grid_line_grid_line_option_pair_equal(&a.value, &b.value));
}
int grid_line_grid_line_option_pair_option_compare(struct grid_line_grid_line_option_pair_option a, struct grid_line_grid_line_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return grid_line_grid_line_option_pair_compare(&a.value, &b.value);
}
struct generated_style_id_relative_unit_f32_triple generated_style_id_relative_unit_f32_triple_clone(const struct generated_style_id_relative_unit_f32_triple *x) {
    struct generated_style_id_relative_unit_f32_triple copy = *x;
    copy.second = relative_unit_clone(&copy.second);
    return copy;
}
bool generated_style_id_relative_unit_f32_triple_equal(const struct generated_style_id_relative_unit_f32_triple *a, const struct generated_style_id_relative_unit_f32_triple *b) {
    return a->first == b->first && relative_unit_equal(&a->second, &b->second) && a->third == b->third;
}
int generated_style_id_relative_unit_f32_triple_compare(const struct generated_style_id_relative_unit_f32_triple *a, const struct generated_style_id_relative_unit_f32_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = relative_unit_compare(&a->second, &b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct grid_parsers_option grid_parsers_option_clone(struct grid_parsers_option x) {
    return x;
}
bool grid_parsers_option_equal(struct grid_parsers_option a, struct grid_parsers_option b) {
    return a.some == b.some && (!a.some || grid_parsers_equal(&a.value, &b.value));
}
int grid_parsers_option_compare(struct grid_parsers_option a, struct grid_parsers_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return grid_parsers_compare(&a.value, &b.value);
}
struct grid_tracks_option grid_tracks_option_clone(struct grid_tracks_option x) {
    struct grid_tracks_option copy = x;
    if (copy.some) copy.value = grid_tracks_clone(&copy.value);
    return copy;
}
bool grid_tracks_option_equal(struct grid_tracks_option a, struct grid_tracks_option b) {
    return a.some == b.some && (!a.some || grid_tracks_equal(&a.value, &b.value));
}
int grid_tracks_option_compare(struct grid_tracks_option a, struct grid_tracks_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return grid_tracks_compare(&a.value, &b.value);
}
struct grid_placement_option grid_placement_option_clone(struct grid_placement_option x) {
    return x;
}
bool grid_placement_option_equal(struct grid_placement_option a, struct grid_placement_option b) {
    return a.some == b.some && (!a.some || grid_placement_equal(&a.value, &b.value));
}
int grid_placement_option_compare(struct grid_placement_option a, struct grid_placement_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return grid_placement_compare(&a.value, &b.value);
}
struct dimension_option dimension_option_clone(struct dimension_option x) {
    struct dimension_option copy = x;
    if (copy.some) copy.value = dimension_clone(&copy.value);
    return copy;
}
bool dimension_option_equal(struct dimension_option a, struct dimension_option b) {
    return a.some == b.some && (!a.some || dimension_equal(&a.value, &b.value));
}
int dimension_option_compare(struct dimension_option a, struct dimension_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return dimension_compare(&a.value, &b.value);
}
struct calc_comparison_option calc_comparison_option_clone(struct calc_comparison_option x) {
    struct calc_comparison_option copy = x;
    if (copy.some) copy.value = calc_comparison_clone(&copy.value);
    return copy;
}
bool calc_comparison_option_equal(struct calc_comparison_option a, struct calc_comparison_option b) {
    return a.some == b.some && (!a.some || calc_comparison_equal(&a.value, &b.value));
}
int calc_comparison_option_compare(struct calc_comparison_option a, struct calc_comparison_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return calc_comparison_compare(&a.value, &b.value);
}
struct env_term_slice_option_pair env_term_slice_option_pair_clone(const struct env_term_slice_option_pair *x) {
    return *x;
}
bool env_term_slice_option_pair_equal(const struct env_term_slice_option_pair *a, const struct env_term_slice_option_pair *b) {
    return env_term_equal(&a->first, &b->first) && slice_option_equal(a->second, b->second);
}
int env_term_slice_option_pair_compare(const struct env_term_slice_option_pair *a, const struct env_term_slice_option_pair *b) {
    int order = env_term_compare(&a->first, &b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct f64_calc_unit_pair f64_calc_unit_pair_clone(struct f64_calc_unit_pair x) {
    return x;
}
bool f64_calc_unit_pair_equal(struct f64_calc_unit_pair a, struct f64_calc_unit_pair b) {
    return a.first == b.first && calc_unit_equal(a.second, b.second);
}
int f64_calc_unit_pair_compare(struct f64_calc_unit_pair a, struct f64_calc_unit_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : calc_unit_compare(a.second, b.second);
}
struct f64_calc_unit_pair_option f64_calc_unit_pair_option_clone(struct f64_calc_unit_pair_option x) {
    return x;
}
bool f64_calc_unit_pair_option_equal(struct f64_calc_unit_pair_option a, struct f64_calc_unit_pair_option b) {
    return a.some == b.some && (!a.some || f64_calc_unit_pair_equal(a.value, b.value));
}
int f64_calc_unit_pair_option_compare(struct f64_calc_unit_pair_option a, struct f64_calc_unit_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_calc_unit_pair_compare(a.value, b.value);
}
struct calc_node_ref_list calc_node_ref_list_clone(struct calc_node_ref_list x) {
    struct calc_node_ref_list copy = COPY(x);
    return copy;
}
bool calc_node_ref_list_equal(struct calc_node_ref_list a, struct calc_node_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && calc_node_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int calc_node_ref_list_compare(struct calc_node_ref_list a, struct calc_node_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : calc_node_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct intern_table_u8_list_style_style_calc_entry_option intern_table_u8_list_style_style_calc_entry_option_clone(struct intern_table_u8_list_style_style_calc_entry_option x) {
    struct intern_table_u8_list_style_style_calc_entry_option copy = x;
    if (copy.some) copy.value = intern_table_u8_list_style_style_calc_entry_clone(&copy.value);
    return copy;
}
bool intern_table_u8_list_style_style_calc_entry_option_equal(struct intern_table_u8_list_style_style_calc_entry_option a, struct intern_table_u8_list_style_style_calc_entry_option b) {
    return a.some == b.some && (!a.some || intern_table_u8_list_style_style_calc_entry_equal(&a.value, &b.value));
}
int intern_table_u8_list_style_style_calc_entry_option_compare(struct intern_table_u8_list_style_style_calc_entry_option a, struct intern_table_u8_list_style_style_calc_entry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return intern_table_u8_list_style_style_calc_entry_compare(&a.value, &b.value);
}
struct hooks_option hooks_option_clone(struct hooks_option x) {
    return x;
}
bool hooks_option_equal(struct hooks_option a, struct hooks_option b) {
    return a.some == b.some && (!a.some || hooks_equal(&a.value, &b.value));
}
int hooks_option_compare(struct hooks_option a, struct hooks_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return hooks_compare(&a.value, &b.value);
}
struct bool_env_edge_pair bool_env_edge_pair_clone(struct bool_env_edge_pair x) {
    return x;
}
bool bool_env_edge_pair_equal(struct bool_env_edge_pair a, struct bool_env_edge_pair b) {
    return a.first == b.first && a.second == b.second;
}
int bool_env_edge_pair_compare(struct bool_env_edge_pair a, struct bool_env_edge_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct bool_env_edge_pair_option bool_env_edge_pair_option_clone(struct bool_env_edge_pair_option x) {
    return x;
}
bool bool_env_edge_pair_option_equal(struct bool_env_edge_pair_option a, struct bool_env_edge_pair_option b) {
    return a.some == b.some && (!a.some || bool_env_edge_pair_equal(a.value, b.value));
}
int bool_env_edge_pair_option_compare(struct bool_env_edge_pair_option a, struct bool_env_edge_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_env_edge_pair_compare(a.value, b.value);
}
struct style_value_option style_value_option_clone(struct style_value_option x) {
    return x;
}
bool style_value_option_equal(struct style_value_option a, struct style_value_option b) {
    return a.some == b.some && (!a.some || style_value_equal(&a.value, &b.value));
}
int style_value_option_compare(struct style_value_option a, struct style_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_value_compare(&a.value, &b.value);
}
struct sheet_metric_option sheet_metric_option_clone(struct sheet_metric_option x) {
    return x;
}
bool sheet_metric_option_equal(struct sheet_metric_option a, struct sheet_metric_option b) {
    return a.some == b.some && (!a.some || sheet_metric_equal(&a.value, &b.value));
}
int sheet_metric_option_compare(struct sheet_metric_option a, struct sheet_metric_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return sheet_metric_compare(&a.value, &b.value);
}
struct style_value_option_option style_value_option_option_clone(struct style_value_option_option x) {
    return x;
}
bool style_value_option_option_equal(struct style_value_option_option a, struct style_value_option_option b) {
    return a.some == b.some && (!a.some || style_value_option_equal(a.value, b.value));
}
int style_value_option_option_compare(struct style_value_option_option a, struct style_value_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_value_option_compare(a.value, b.value);
}
struct profiled_value_shared_list profiled_value_shared_list_clone(struct profiled_value_shared_list x) {
    struct profiled_value_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool profiled_value_shared_list_equal(struct profiled_value_shared_list a, struct profiled_value_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && profiled_value_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int profiled_value_shared_list_compare(struct profiled_value_shared_list a, struct profiled_value_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : profiled_value_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct relative_unit_option relative_unit_option_clone(struct relative_unit_option x) {
    struct relative_unit_option copy = x;
    if (copy.some) copy.value = relative_unit_clone(&copy.value);
    return copy;
}
bool relative_unit_option_equal(struct relative_unit_option a, struct relative_unit_option b) {
    return a.some == b.some && (!a.some || relative_unit_equal(&a.value, &b.value));
}
int relative_unit_option_compare(struct relative_unit_option a, struct relative_unit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return relative_unit_compare(&a.value, &b.value);
}
struct relative_unit_f32_pair relative_unit_f32_pair_clone(const struct relative_unit_f32_pair *x) {
    struct relative_unit_f32_pair copy = *x;
    copy.first = relative_unit_clone(&copy.first);
    return copy;
}
bool relative_unit_f32_pair_equal(const struct relative_unit_f32_pair *a, const struct relative_unit_f32_pair *b) {
    return relative_unit_equal(&a->first, &b->first) && a->second == b->second;
}
int relative_unit_f32_pair_compare(const struct relative_unit_f32_pair *a, const struct relative_unit_f32_pair *b) {
    int order = relative_unit_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct relative_unit_f32_pair_option relative_unit_f32_pair_option_clone(struct relative_unit_f32_pair_option x) {
    struct relative_unit_f32_pair_option copy = x;
    if (copy.some) copy.value = relative_unit_f32_pair_clone(&copy.value);
    return copy;
}
bool relative_unit_f32_pair_option_equal(struct relative_unit_f32_pair_option a, struct relative_unit_f32_pair_option b) {
    return a.some == b.some && (!a.some || relative_unit_f32_pair_equal(&a.value, &b.value));
}
int relative_unit_f32_pair_option_compare(struct relative_unit_f32_pair_option a, struct relative_unit_f32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return relative_unit_f32_pair_compare(&a.value, &b.value);
}
struct relative_unit_f32_pair_option_style_value_option_pair relative_unit_f32_pair_option_style_value_option_pair_clone(const struct relative_unit_f32_pair_option_style_value_option_pair *x) {
    struct relative_unit_f32_pair_option_style_value_option_pair copy = *x;
    copy.first = relative_unit_f32_pair_option_clone(copy.first);
    return copy;
}
bool relative_unit_f32_pair_option_style_value_option_pair_equal(const struct relative_unit_f32_pair_option_style_value_option_pair *a, const struct relative_unit_f32_pair_option_style_value_option_pair *b) {
    return relative_unit_f32_pair_option_equal(a->first, b->first) && style_value_option_equal(a->second, b->second);
}
int relative_unit_f32_pair_option_style_value_option_pair_compare(const struct relative_unit_f32_pair_option_style_value_option_pair *a, const struct relative_unit_f32_pair_option_style_value_option_pair *b) {
    int order = relative_unit_f32_pair_option_compare(a->first, b->first);
    return order ? order : style_value_option_compare(a->second, b->second);
}
struct u8_color_value_pair u8_color_value_pair_clone(struct u8_color_value_pair x) {
    return x;
}
bool u8_color_value_pair_equal(struct u8_color_value_pair a, struct u8_color_value_pair b) {
    return a.first == b.first && color_value_equal(a.second, b.second);
}
int u8_color_value_pair_compare(struct u8_color_value_pair a, struct u8_color_value_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : color_value_compare(a.second, b.second);
}
struct roles_shared_list roles_shared_list_clone(struct roles_shared_list x) {
    struct roles_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool roles_shared_list_equal(struct roles_shared_list a, struct roles_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && roles_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int roles_shared_list_compare(struct roles_shared_list a, struct roles_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : roles_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_u16_bool_triple_style_color_map u8_u16_bool_triple_style_color_map_clone(struct u8_u16_bool_triple_style_color_map x) {
    struct u8_u16_bool_triple_style_color_map copy = COPY(x);
    return copy;
}
bool u8_u16_bool_triple_style_color_map_equal(struct u8_u16_bool_triple_style_color_map a, struct u8_u16_bool_triple_style_color_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_u16_bool_triple_equal(a.at[i].key, b.at[i].key) && style_color_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u8_u16_bool_triple_style_color_map_compare(struct u8_u16_bool_triple_style_color_map a, struct u8_u16_bool_triple_style_color_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_u16_bool_triple_compare(a.at[i].key, b.at[i].key);
        if (!order) order = style_color_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_color_option style_color_option_clone(struct style_color_option x) {
    return x;
}
bool style_color_option_equal(struct style_color_option a, struct style_color_option b) {
    return a.some == b.some && (!a.some || style_color_equal(a.value, b.value));
}
int style_color_option_compare(struct style_color_option a, struct style_color_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_color_compare(a.value, b.value);
}
struct platform_color_shared_list platform_color_shared_list_clone(struct platform_color_shared_list x) {
    struct platform_color_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool platform_color_shared_list_equal(struct platform_color_shared_list a, struct platform_color_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && platform_color_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int platform_color_shared_list_compare(struct platform_color_shared_list a, struct platform_color_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : platform_color_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct closure_11 closure_11_clone(struct closure_11 x) {
    return x;
}
bool closure_11_equal(struct closure_11 a, struct closure_11 b) {
    return a.call == b.call;
}
int closure_11_compare(struct closure_11 a, struct closure_11 b) {
    return 0;
}
struct closure_12 closure_12_clone(struct closure_12 x) {
    return x;
}
bool closure_12_equal(struct closure_12 a, struct closure_12 b) {
    return a.call == b.call;
}
int closure_12_compare(struct closure_12 a, struct closure_12 b) {
    return 0;
}
struct closure_11_closure_12_pair closure_11_closure_12_pair_clone(struct closure_11_closure_12_pair x) {
    return x;
}
bool closure_11_closure_12_pair_equal(struct closure_11_closure_12_pair a, struct closure_11_closure_12_pair b) {
    return closure_11_equal(a.first, b.first) && closure_12_equal(a.second, b.second);
}
int closure_11_closure_12_pair_compare(struct closure_11_closure_12_pair a, struct closure_11_closure_12_pair b) {
    int order = closure_11_compare(a.first, b.first);
    return order ? order : closure_12_compare(a.second, b.second);
}
struct closure_11_closure_12_pair_option closure_11_closure_12_pair_option_clone(struct closure_11_closure_12_pair_option x) {
    return x;
}
bool closure_11_closure_12_pair_option_equal(struct closure_11_closure_12_pair_option a, struct closure_11_closure_12_pair_option b) {
    return a.some == b.some && (!a.some || closure_11_closure_12_pair_equal(a.value, b.value));
}
int closure_11_closure_12_pair_option_compare(struct closure_11_closure_12_pair_option a, struct closure_11_closure_12_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return closure_11_closure_12_pair_compare(a.value, b.value);
}
struct box_shadows_option box_shadows_option_clone(struct box_shadows_option x) {
    struct box_shadows_option copy = x;
    if (copy.some) copy.value = box_shadows_clone(&copy.value);
    return copy;
}
bool box_shadows_option_equal(struct box_shadows_option a, struct box_shadows_option b) {
    return a.some == b.some && (!a.some || box_shadows_equal(&a.value, &b.value));
}
int box_shadows_option_compare(struct box_shadows_option a, struct box_shadows_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return box_shadows_compare(&a.value, &b.value);
}
struct text_shadow_option text_shadow_option_clone(struct text_shadow_option x) {
    return x;
}
bool text_shadow_option_equal(struct text_shadow_option a, struct text_shadow_option b) {
    return a.some == b.some && (!a.some || text_shadow_equal(&a.value, &b.value));
}
int text_shadow_option_compare(struct text_shadow_option a, struct text_shadow_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return text_shadow_compare(&a.value, &b.value);
}
struct vec2_vec2_f32_triple vec2_vec2_f32_triple_clone(struct vec2_vec2_f32_triple x) {
    return x;
}
bool vec2_vec2_f32_triple_equal(struct vec2_vec2_f32_triple a, struct vec2_vec2_f32_triple b) {
    return vec2_equal(a.first, b.first) && vec2_equal(a.second, b.second) && a.third == b.third;
}
int vec2_vec2_f32_triple_compare(struct vec2_vec2_f32_triple a, struct vec2_vec2_f32_triple b) {
    int order = vec2_compare(a.first, b.first);
    if (!order) order = vec2_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct vec2_vec2_f32_triple_option vec2_vec2_f32_triple_option_clone(struct vec2_vec2_f32_triple_option x) {
    return x;
}
bool vec2_vec2_f32_triple_option_equal(struct vec2_vec2_f32_triple_option a, struct vec2_vec2_f32_triple_option b) {
    return a.some == b.some && (!a.some || vec2_vec2_f32_triple_equal(a.value, b.value));
}
int vec2_vec2_f32_triple_option_compare(struct vec2_vec2_f32_triple_option a, struct vec2_vec2_f32_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return vec2_vec2_f32_triple_compare(a.value, b.value);
}
struct vec2_vec2_pair vec2_vec2_pair_clone(struct vec2_vec2_pair x) {
    return x;
}
bool vec2_vec2_pair_equal(struct vec2_vec2_pair a, struct vec2_vec2_pair b) {
    return vec2_equal(a.first, b.first) && vec2_equal(a.second, b.second);
}
int vec2_vec2_pair_compare(struct vec2_vec2_pair a, struct vec2_vec2_pair b) {
    int order = vec2_compare(a.first, b.first);
    return order ? order : vec2_compare(a.second, b.second);
}
struct vec2_vec2_pair_option vec2_vec2_pair_option_clone(struct vec2_vec2_pair_option x) {
    return x;
}
bool vec2_vec2_pair_option_equal(struct vec2_vec2_pair_option a, struct vec2_vec2_pair_option b) {
    return a.some == b.some && (!a.some || vec2_vec2_pair_equal(a.value, b.value));
}
int vec2_vec2_pair_option_compare(struct vec2_vec2_pair_option a, struct vec2_vec2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return vec2_vec2_pair_compare(a.value, b.value);
}
struct f32_style_value_error_result f32_style_value_error_result_clone(const struct f32_style_value_error_result *x) {
    return *x;
}
bool f32_style_value_error_result_equal(const struct f32_style_value_error_result *a, const struct f32_style_value_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? a->value == b->value : style_value_error_equal(&a->error, &b->error);
}
int f32_style_value_error_result_compare(const struct f32_style_value_error_result *a, const struct f32_style_value_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? (a->value > b->value) - (a->value < b->value) : style_value_error_compare(&a->error, &b->error);
}
struct f32_style_value_error_result_option f32_style_value_error_result_option_clone(struct f32_style_value_error_result_option x) {
    return x;
}
bool f32_style_value_error_result_option_equal(struct f32_style_value_error_result_option a, struct f32_style_value_error_result_option b) {
    return a.some == b.some && (!a.some || f32_style_value_error_result_equal(&a.value, &b.value));
}
int f32_style_value_error_result_option_compare(struct f32_style_value_error_result_option a, struct f32_style_value_error_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_style_value_error_result_compare(&a.value, &b.value);
}
struct closure_14 closure_14_clone(struct closure_14 x) {
    return x;
}
bool closure_14_equal(struct closure_14 a, struct closure_14 b) {
    return a.call == b.call;
}
int closure_14_compare(struct closure_14 a, struct closure_14 b) {
    return 0;
}
struct closure_13_closure_14_pair closure_13_closure_14_pair_clone(struct closure_13_closure_14_pair x) {
    return x;
}
bool closure_13_closure_14_pair_equal(struct closure_13_closure_14_pair a, struct closure_13_closure_14_pair b) {
    return closure_13_equal(a.first, b.first) && closure_14_equal(a.second, b.second);
}
int closure_13_closure_14_pair_compare(struct closure_13_closure_14_pair a, struct closure_13_closure_14_pair b) {
    int order = closure_13_compare(a.first, b.first);
    return order ? order : closure_14_compare(a.second, b.second);
}
struct closure_13_closure_14_pair_option closure_13_closure_14_pair_option_clone(struct closure_13_closure_14_pair_option x) {
    return x;
}
bool closure_13_closure_14_pair_option_equal(struct closure_13_closure_14_pair_option a, struct closure_13_closure_14_pair_option b) {
    return a.some == b.some && (!a.some || closure_13_closure_14_pair_equal(a.value, b.value));
}
int closure_13_closure_14_pair_option_compare(struct closure_13_closure_14_pair_option a, struct closure_13_closure_14_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return closure_13_closure_14_pair_compare(a.value, b.value);
}
struct rotate_axis_option rotate_axis_option_clone(struct rotate_axis_option x) {
    return x;
}
bool rotate_axis_option_equal(struct rotate_axis_option a, struct rotate_axis_option b) {
    return a.some == b.some && (!a.some || rotate_axis_equal(a.value, b.value));
}
int rotate_axis_option_compare(struct rotate_axis_option a, struct rotate_axis_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rotate_axis_compare(a.value, b.value);
}
struct f32_color_value_option_pair f32_color_value_option_pair_clone(struct f32_color_value_option_pair x) {
    return x;
}
bool f32_color_value_option_pair_equal(struct f32_color_value_option_pair a, struct f32_color_value_option_pair b) {
    return a.first == b.first && color_value_option_equal(a.second, b.second);
}
int f32_color_value_option_pair_compare(struct f32_color_value_option_pair a, struct f32_color_value_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : color_value_option_compare(a.second, b.second);
}
struct symbol_palette_option symbol_palette_option_clone(struct symbol_palette_option x) {
    struct symbol_palette_option copy = x;
    if (copy.some) copy.value = symbol_palette_clone(&copy.value);
    return copy;
}
bool symbol_palette_option_equal(struct symbol_palette_option a, struct symbol_palette_option b) {
    return a.some == b.some && (!a.some || symbol_palette_equal(&a.value, &b.value));
}
int symbol_palette_option_compare(struct symbol_palette_option a, struct symbol_palette_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return symbol_palette_compare(&a.value, &b.value);
}
struct type_parts_option type_parts_option_clone(struct type_parts_option x) {
    return x;
}
bool type_parts_option_equal(struct type_parts_option a, struct type_parts_option b) {
    return a.some == b.some && (!a.some || type_parts_equal(&a.value, &b.value));
}
int type_parts_option_compare(struct type_parts_option a, struct type_parts_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return type_parts_compare(&a.value, &b.value);
}
struct style_table_slice_result style_table_slice_result_clone(const struct style_table_slice_result *x) {
    struct style_table_slice_result copy = *x;
    if (copy.ok) copy.value = style_table_clone(&copy.value);
    return copy;
}
bool style_table_slice_result_equal(const struct style_table_slice_result *a, const struct style_table_slice_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? style_table_equal(&a->value, &b->value) : slice_equal(a->error, b->error);
}
int style_table_slice_result_compare(const struct style_table_slice_result *a, const struct style_table_slice_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? style_table_compare(&a->value, &b->value) : slice_compare(a->error, b->error);
}
struct style_table_slice_result_slice_list_pair style_table_slice_result_slice_list_pair_clone(const struct style_table_slice_result_slice_list_pair *x) {
    struct style_table_slice_result_slice_list_pair copy = *x;
    copy.first = style_table_slice_result_clone(&copy.first);
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool style_table_slice_result_slice_list_pair_equal(const struct style_table_slice_result_slice_list_pair *a, const struct style_table_slice_result_slice_list_pair *b) {
    return style_table_slice_result_equal(&a->first, &b->first) && slice_list_equal(a->second, b->second);
}
int style_table_slice_result_slice_list_pair_compare(const struct style_table_slice_result_slice_list_pair *a, const struct style_table_slice_result_slice_list_pair *b) {
    int order = style_table_slice_result_compare(&a->first, &b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct unit_style_value_error_result unit_style_value_error_result_clone(const struct unit_style_value_error_result *x) {
    return *x;
}
bool unit_style_value_error_result_equal(const struct unit_style_value_error_result *a, const struct unit_style_value_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? true : style_value_error_equal(&a->error, &b->error);
}
int unit_style_value_error_result_compare(const struct unit_style_value_error_result *a, const struct unit_style_value_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? 0 : style_value_error_compare(&a->error, &b->error);
}
struct unit_style_value_error_result_slice_list_pair unit_style_value_error_result_slice_list_pair_clone(const struct unit_style_value_error_result_slice_list_pair *x) {
    struct unit_style_value_error_result_slice_list_pair copy = *x;
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool unit_style_value_error_result_slice_list_pair_equal(const struct unit_style_value_error_result_slice_list_pair *a, const struct unit_style_value_error_result_slice_list_pair *b) {
    return unit_style_value_error_result_equal(&a->first, &b->first) && slice_list_equal(a->second, b->second);
}
int unit_style_value_error_result_slice_list_pair_compare(const struct unit_style_value_error_result_slice_list_pair *a, const struct unit_style_value_error_result_slice_list_pair *b) {
    int order = unit_style_value_error_result_compare(&a->first, &b->first);
    return order ? order : slice_list_compare(a->second, b->second);
}
struct slice_slice_bool_theme_kind_bool_tuple_list slice_slice_bool_theme_kind_bool_tuple_list_clone(struct slice_slice_bool_theme_kind_bool_tuple_list x) {
    struct slice_slice_bool_theme_kind_bool_tuple_list copy = COPY(x);
    return copy;
}
bool slice_slice_bool_theme_kind_bool_tuple_list_equal(struct slice_slice_bool_theme_kind_bool_tuple_list a, struct slice_slice_bool_theme_kind_bool_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_bool_theme_kind_bool_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_bool_theme_kind_bool_tuple_list_compare(struct slice_slice_bool_theme_kind_bool_tuple_list a, struct slice_slice_bool_theme_kind_bool_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_bool_theme_kind_bool_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_bool_theme_kind_bool_tuple slice_slice_bool_theme_kind_bool_tuple_clone(const struct slice_slice_bool_theme_kind_bool_tuple *x) {
    return *x;
}
bool slice_slice_bool_theme_kind_bool_tuple_equal(const struct slice_slice_bool_theme_kind_bool_tuple *a, const struct slice_slice_bool_theme_kind_bool_tuple *b) {
    return slice_equal(a->first, b->first) && slice_equal(a->second, b->second) && a->third == b->third && a->fourth == b->fourth && a->fifth == b->fifth;
}
int slice_slice_bool_theme_kind_bool_tuple_compare(const struct slice_slice_bool_theme_kind_bool_tuple *a, const struct slice_slice_bool_theme_kind_bool_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_compare(a->second, b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    if (!order) order = (a->fourth > b->fourth) - (a->fourth < b->fourth);
    return order ? order : (a->fifth > b->fifth) - (a->fifth < b->fifth);
}
struct theme_kind_slice_pair theme_kind_slice_pair_clone(struct theme_kind_slice_pair x) {
    return x;
}
bool theme_kind_slice_pair_equal(struct theme_kind_slice_pair a, struct theme_kind_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int theme_kind_slice_pair_compare(struct theme_kind_slice_pair a, struct theme_kind_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct theme_kind_slice_pair_option theme_kind_slice_pair_option_clone(struct theme_kind_slice_pair_option x) {
    return x;
}
bool theme_kind_slice_pair_option_equal(struct theme_kind_slice_pair_option a, struct theme_kind_slice_pair_option b) {
    return a.some == b.some && (!a.some || theme_kind_slice_pair_equal(a.value, b.value));
}
int theme_kind_slice_pair_option_compare(struct theme_kind_slice_pair_option a, struct theme_kind_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return theme_kind_slice_pair_compare(a.value, b.value);
}
struct color_value_option_option color_value_option_option_clone(struct color_value_option_option x) {
    return x;
}
bool color_value_option_option_equal(struct color_value_option_option a, struct color_value_option_option b) {
    return a.some == b.some && (!a.some || color_value_option_equal(a.value, b.value));
}
int color_value_option_option_compare(struct color_value_option_option a, struct color_value_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return color_value_option_compare(a.value, b.value);
}
struct registry_option registry_option_clone(struct registry_option x) {
    struct registry_option copy = x;
    if (copy.some) copy.value = registry_clone(&copy.value);
    return copy;
}
bool registry_option_equal(struct registry_option a, struct registry_option b) {
    return a.some == b.some && (!a.some || registry_equal(&a.value, &b.value));
}
int registry_option_compare(struct registry_option a, struct registry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return registry_compare(&a.value, &b.value);
}
struct range_offset_option_option range_offset_option_option_clone(struct range_offset_option_option x) {
    return x;
}
bool range_offset_option_option_equal(struct range_offset_option_option a, struct range_offset_option_option b) {
    return a.some == b.some && (!a.some || range_offset_option_equal(a.value, b.value));
}
int range_offset_option_option_compare(struct range_offset_option_option a, struct range_offset_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return range_offset_option_compare(a.value, b.value);
}
struct timeline_grammar_option timeline_grammar_option_clone(struct timeline_grammar_option x) {
    return x;
}
bool timeline_grammar_option_equal(struct timeline_grammar_option a, struct timeline_grammar_option b) {
    return a.some == b.some && (!a.some || timeline_grammar_equal(&a.value, &b.value));
}
int timeline_grammar_option_compare(struct timeline_grammar_option a, struct timeline_grammar_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return timeline_grammar_compare(&a.value, &b.value);
}
struct drag_timeline_option drag_timeline_option_clone(struct drag_timeline_option x) {
    return x;
}
bool drag_timeline_option_equal(struct drag_timeline_option a, struct drag_timeline_option b) {
    return a.some == b.some && (!a.some || drag_timeline_equal(&a.value, &b.value));
}
int drag_timeline_option_compare(struct drag_timeline_option a, struct drag_timeline_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return drag_timeline_compare(&a.value, &b.value);
}
struct animation_timeline_option animation_timeline_option_clone(struct animation_timeline_option x) {
    return x;
}
bool animation_timeline_option_equal(struct animation_timeline_option a, struct animation_timeline_option b) {
    return a.some == b.some && (!a.some || animation_timeline_equal(&a.value, &b.value));
}
int animation_timeline_option_compare(struct animation_timeline_option a, struct animation_timeline_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return animation_timeline_compare(&a.value, &b.value);
}
struct animation_range_option animation_range_option_clone(struct animation_range_option x) {
    return x;
}
bool animation_range_option_equal(struct animation_range_option a, struct animation_range_option b) {
    return a.some == b.some && (!a.some || animation_range_equal(&a.value, &b.value));
}
int animation_range_option_compare(struct animation_range_option a, struct animation_range_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return animation_range_compare(&a.value, &b.value);
}
struct timeline_scope_option timeline_scope_option_clone(struct timeline_scope_option x) {
    return x;
}
bool timeline_scope_option_equal(struct timeline_scope_option a, struct timeline_scope_option b) {
    return a.some == b.some && (!a.some || timeline_scope_equal(&a.value, &b.value));
}
int timeline_scope_option_compare(struct timeline_scope_option a, struct timeline_scope_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return timeline_scope_compare(&a.value, &b.value);
}
struct timeline_name_option timeline_name_option_clone(struct timeline_name_option x) {
    return x;
}
bool timeline_name_option_equal(struct timeline_name_option a, struct timeline_name_option b) {
    return a.some == b.some && (!a.some || timeline_name_equal(&a.value, &b.value));
}
int timeline_name_option_compare(struct timeline_name_option a, struct timeline_name_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return timeline_name_compare(&a.value, &b.value);
}
struct view_timeline_inset_option view_timeline_inset_option_clone(struct view_timeline_inset_option x) {
    return x;
}
bool view_timeline_inset_option_equal(struct view_timeline_inset_option a, struct view_timeline_inset_option b) {
    return a.some == b.some && (!a.some || view_timeline_inset_equal(&a.value, &b.value));
}
int view_timeline_inset_option_compare(struct view_timeline_inset_option a, struct view_timeline_inset_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return view_timeline_inset_compare(&a.value, &b.value);
}
struct anonymous_option anonymous_option_clone(struct anonymous_option x) {
    return x;
}
bool anonymous_option_equal(struct anonymous_option a, struct anonymous_option b) {
    return a.some == b.some && (!a.some || anonymous_equal(&a.value, &b.value));
}
int anonymous_option_compare(struct anonymous_option a, struct anonymous_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return anonymous_compare(&a.value, &b.value);
}
struct shape_radius_option shape_radius_option_clone(struct shape_radius_option x) {
    return x;
}
bool shape_radius_option_equal(struct shape_radius_option a, struct shape_radius_option b) {
    return a.some == b.some && (!a.some || shape_radius_equal(a.value, b.value));
}
int shape_radius_option_compare(struct shape_radius_option a, struct shape_radius_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shape_radius_compare(a.value, b.value);
}
struct parsed_half_option parsed_half_option_clone(struct parsed_half_option x) {
    return x;
}
bool parsed_half_option_equal(struct parsed_half_option a, struct parsed_half_option b) {
    return a.some == b.some && (!a.some || parsed_half_equal(&a.value, &b.value));
}
int parsed_half_option_compare(struct parsed_half_option a, struct parsed_half_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return parsed_half_compare(&a.value, &b.value);
}
struct transform_origin_option transform_origin_option_clone(struct transform_origin_option x) {
    struct transform_origin_option copy = x;
    if (copy.some) copy.value = transform_origin_clone(&copy.value);
    return copy;
}
bool transform_origin_option_equal(struct transform_origin_option a, struct transform_origin_option b) {
    return a.some == b.some && (!a.some || transform_origin_equal(&a.value, &b.value));
}
int transform_origin_option_compare(struct transform_origin_option a, struct transform_origin_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return transform_origin_compare(&a.value, &b.value);
}
struct env_edge_x4 env_edge_x4_clone(const struct env_edge_x4 *x) {
    return *x;
}
bool env_edge_x4_equal(const struct env_edge_x4 *a, const struct env_edge_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int env_edge_x4_compare(const struct env_edge_x4 *a, const struct env_edge_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct env_edge_option env_edge_option_clone(struct env_edge_option x) {
    return x;
}
bool env_edge_option_equal(struct env_edge_option a, struct env_edge_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int env_edge_option_compare(struct env_edge_option a, struct env_edge_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct filter_list_option filter_list_option_clone(struct filter_list_option x) {
    struct filter_list_option copy = x;
    if (copy.some) copy.value = filter_list_clone(&copy.value);
    return copy;
}
bool filter_list_option_equal(struct filter_list_option a, struct filter_list_option b) {
    return a.some == b.some && (!a.some || filter_list_equal(&a.value, &b.value));
}
int filter_list_option_compare(struct filter_list_option a, struct filter_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return filter_list_compare(&a.value, &b.value);
}
struct region_x5 region_x5_clone(const struct region_x5 *x) {
    return *x;
}
bool region_x5_equal(const struct region_x5 *a, const struct region_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int region_x5_compare(const struct region_x5 *a, const struct region_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct region_env_edge_pair region_env_edge_pair_clone(struct region_env_edge_pair x) {
    return x;
}
bool region_env_edge_pair_equal(struct region_env_edge_pair a, struct region_env_edge_pair b) {
    return a.first == b.first && a.second == b.second;
}
int region_env_edge_pair_compare(struct region_env_edge_pair a, struct region_env_edge_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct region_env_edge_pair_option region_env_edge_pair_option_clone(struct region_env_edge_pair_option x) {
    return x;
}
bool region_env_edge_pair_option_equal(struct region_env_edge_pair_option a, struct region_env_edge_pair_option b) {
    return a.some == b.some && (!a.some || region_env_edge_pair_equal(a.value, b.value));
}
int region_env_edge_pair_option_compare(struct region_env_edge_pair_option a, struct region_env_edge_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return region_env_edge_pair_compare(a.value, b.value);
}
struct theme_kind_option theme_kind_option_clone(struct theme_kind_option x) {
    return x;
}
bool theme_kind_option_equal(struct theme_kind_option a, struct theme_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int theme_kind_option_compare(struct theme_kind_option a, struct theme_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct attribute_length_option attribute_length_option_clone(struct attribute_length_option x) {
    struct attribute_length_option copy = x;
    if (copy.some) copy.value = attribute_length_clone(copy.value);
    return copy;
}
bool attribute_length_option_equal(struct attribute_length_option a, struct attribute_length_option b) {
    return a.some == b.some && (!a.some || attribute_length_equal(a.value, b.value));
}
int attribute_length_option_compare(struct attribute_length_option a, struct attribute_length_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return attribute_length_compare(a.value, b.value);
}
struct css_shape_option css_shape_option_clone(struct css_shape_option x) {
    struct css_shape_option copy = x;
    if (copy.some) copy.value = css_shape_clone(&copy.value);
    return copy;
}
bool css_shape_option_equal(struct css_shape_option a, struct css_shape_option b) {
    return a.some == b.some && (!a.some || css_shape_equal(&a.value, &b.value));
}
int css_shape_option_compare(struct css_shape_option a, struct css_shape_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return css_shape_compare(&a.value, &b.value);
}
struct clip_path_option clip_path_option_clone(struct clip_path_option x) {
    struct clip_path_option copy = x;
    if (copy.some) copy.value = clip_path_clone(&copy.value);
    return copy;
}
bool clip_path_option_equal(struct clip_path_option a, struct clip_path_option b) {
    return a.some == b.some && (!a.some || clip_path_equal(&a.value, &b.value));
}
int clip_path_option_compare(struct clip_path_option a, struct clip_path_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return clip_path_compare(&a.value, &b.value);
}
struct position_try_fallbacks_option position_try_fallbacks_option_clone(struct position_try_fallbacks_option x) {
    struct position_try_fallbacks_option copy = x;
    if (copy.some) copy.value = position_try_fallbacks_clone(&copy.value);
    return copy;
}
bool position_try_fallbacks_option_equal(struct position_try_fallbacks_option a, struct position_try_fallbacks_option b) {
    return a.some == b.some && (!a.some || position_try_fallbacks_equal(&a.value, &b.value));
}
int position_try_fallbacks_option_compare(struct position_try_fallbacks_option a, struct position_try_fallbacks_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return position_try_fallbacks_compare(&a.value, &b.value);
}
struct shape_outside_option shape_outside_option_clone(struct shape_outside_option x) {
    struct shape_outside_option copy = x;
    if (copy.some) copy.value = shape_outside_clone(&copy.value);
    return copy;
}
bool shape_outside_option_equal(struct shape_outside_option a, struct shape_outside_option b) {
    return a.some == b.some && (!a.some || shape_outside_equal(&a.value, &b.value));
}
int shape_outside_option_compare(struct shape_outside_option a, struct shape_outside_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shape_outside_compare(&a.value, &b.value);
}
struct paint_order_option paint_order_option_clone(struct paint_order_option x) {
    return x;
}
bool paint_order_option_equal(struct paint_order_option a, struct paint_order_option b) {
    return a.some == b.some && (!a.some || paint_order_equal(a.value, b.value));
}
int paint_order_option_compare(struct paint_order_option a, struct paint_order_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return paint_order_compare(a.value, b.value);
}
struct paint_option paint_option_clone(struct paint_option x) {
    return x;
}
bool paint_option_equal(struct paint_option a, struct paint_option b) {
    return a.some == b.some && (!a.some || paint_equal(&a.value, &b.value));
}
int paint_option_compare(struct paint_option a, struct paint_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return paint_compare(&a.value, &b.value);
}
struct intrinsic_size_x3 intrinsic_size_x3_clone(const struct intrinsic_size_x3 *x) {
    return *x;
}
bool intrinsic_size_x3_equal(const struct intrinsic_size_x3 *a, const struct intrinsic_size_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int intrinsic_size_x3_compare(const struct intrinsic_size_x3 *a, const struct intrinsic_size_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct intrinsic_size_option intrinsic_size_option_clone(struct intrinsic_size_option x) {
    return x;
}
bool intrinsic_size_option_equal(struct intrinsic_size_option a, struct intrinsic_size_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int intrinsic_size_option_compare(struct intrinsic_size_option a, struct intrinsic_size_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct f32_style_color_pair_list_option f32_style_color_pair_list_option_clone(struct f32_style_color_pair_list_option x) {
    struct f32_style_color_pair_list_option copy = x;
    if (copy.some) copy.value = f32_style_color_pair_list_clone(copy.value);
    return copy;
}
bool f32_style_color_pair_list_option_equal(struct f32_style_color_pair_list_option a, struct f32_style_color_pair_list_option b) {
    return a.some == b.some && (!a.some || f32_style_color_pair_list_equal(a.value, b.value));
}
int f32_style_color_pair_list_option_compare(struct f32_style_color_pair_list_option a, struct f32_style_color_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f32_style_color_pair_list_compare(a.value, b.value);
}
struct aspect_ratio_option aspect_ratio_option_clone(struct aspect_ratio_option x) {
    return x;
}
bool aspect_ratio_option_equal(struct aspect_ratio_option a, struct aspect_ratio_option b) {
    return a.some == b.some && (!a.some || aspect_ratio_equal(a.value, b.value));
}
int aspect_ratio_option_compare(struct aspect_ratio_option a, struct aspect_ratio_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return aspect_ratio_compare(a.value, b.value);
}
struct container_unit_x6 container_unit_x6_clone(const struct container_unit_x6 *x) {
    return *x;
}
bool container_unit_x6_equal(const struct container_unit_x6 *a, const struct container_unit_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int container_unit_x6_compare(const struct container_unit_x6 *a, const struct container_unit_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct container_unit_option container_unit_option_clone(struct container_unit_option x) {
    return x;
}
bool container_unit_option_equal(struct container_unit_option a, struct container_unit_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int container_unit_option_compare(struct container_unit_option a, struct container_unit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct generated_prop_id_prop_value_pair generated_prop_id_prop_value_pair_clone(const struct generated_prop_id_prop_value_pair *x) {
    return *x;
}
bool generated_prop_id_prop_value_pair_equal(const struct generated_prop_id_prop_value_pair *a, const struct generated_prop_id_prop_value_pair *b) {
    return a->first == b->first && prop_value_equal(&a->second, &b->second);
}
int generated_prop_id_prop_value_pair_compare(const struct generated_prop_id_prop_value_pair *a, const struct generated_prop_id_prop_value_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : prop_value_compare(&a->second, &b->second);
}
struct calc_node_parse_ty_pair calc_node_parse_ty_pair_clone(const struct calc_node_parse_ty_pair *x) {
    struct calc_node_parse_ty_pair copy = *x;
    copy.first = calc_node_clone(&copy.first);
    return copy;
}
bool calc_node_parse_ty_pair_equal(const struct calc_node_parse_ty_pair *a, const struct calc_node_parse_ty_pair *b) {
    return calc_node_equal(&a->first, &b->first) && a->second == b->second;
}
int calc_node_parse_ty_pair_compare(const struct calc_node_parse_ty_pair *a, const struct calc_node_parse_ty_pair *b) {
    int order = calc_node_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct length_length_option length_length_option_clone(struct length_length_option x) {
    return x;
}
bool length_length_option_equal(struct length_length_option a, struct length_length_option b) {
    return a.some == b.some && (!a.some || length_length_equal(a.value, b.value));
}
int length_length_option_compare(struct length_length_option a, struct length_length_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return length_length_compare(a.value, b.value);
}
struct viewport_unit_x10 viewport_unit_x10_clone(const struct viewport_unit_x10 *x) {
    return *x;
}
bool viewport_unit_x10_equal(const struct viewport_unit_x10 *a, const struct viewport_unit_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int viewport_unit_x10_compare(const struct viewport_unit_x10 *a, const struct viewport_unit_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct shape_length_option shape_length_option_clone(struct shape_length_option x) {
    return x;
}
bool shape_length_option_equal(struct shape_length_option a, struct shape_length_option b) {
    return a.some == b.some && (!a.some || shape_length_equal(a.value, b.value));
}
int shape_length_option_compare(struct shape_length_option a, struct shape_length_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shape_length_compare(a.value, b.value);
}
struct segment_var_x6 segment_var_x6_clone(const struct segment_var_x6 *x) {
    return *x;
}
bool segment_var_x6_equal(const struct segment_var_x6 *a, const struct segment_var_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int segment_var_x6_compare(const struct segment_var_x6 *a, const struct segment_var_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct segment_var_option segment_var_option_clone(struct segment_var_option x) {
    return x;
}
bool segment_var_option_equal(struct segment_var_option a, struct segment_var_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int segment_var_option_compare(struct segment_var_option a, struct segment_var_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct title_bar_var_x4 title_bar_var_x4_clone(const struct title_bar_var_x4 *x) {
    return *x;
}
bool title_bar_var_x4_equal(const struct title_bar_var_x4 *a, const struct title_bar_var_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int title_bar_var_x4_compare(const struct title_bar_var_x4 *a, const struct title_bar_var_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct title_bar_var_option title_bar_var_option_clone(struct title_bar_var_option x) {
    return x;
}
bool title_bar_var_option_equal(struct title_bar_var_option a, struct title_bar_var_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int title_bar_var_option_compare(struct title_bar_var_option a, struct title_bar_var_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct dash_array_option dash_array_option_clone(struct dash_array_option x) {
    struct dash_array_option copy = x;
    if (copy.some) copy.value = dash_array_clone(&copy.value);
    return copy;
}
bool dash_array_option_equal(struct dash_array_option a, struct dash_array_option b) {
    return a.some == b.some && (!a.some || dash_array_equal(&a.value, &b.value));
}
int dash_array_option_compare(struct dash_array_option a, struct dash_array_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return dash_array_compare(&a.value, &b.value);
}
struct marker_ref_option marker_ref_option_clone(struct marker_ref_option x) {
    return x;
}
bool marker_ref_option_equal(struct marker_ref_option a, struct marker_ref_option b) {
    return a.some == b.some && (!a.some || marker_ref_equal(&a.value, &b.value));
}
int marker_ref_option_compare(struct marker_ref_option a, struct marker_ref_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return marker_ref_compare(&a.value, &b.value);
}
struct inline_inset_bool_pair inline_inset_bool_pair_clone(struct inline_inset_bool_pair x) {
    return x;
}
bool inline_inset_bool_pair_equal(struct inline_inset_bool_pair a, struct inline_inset_bool_pair b) {
    return inline_inset_equal(a.first, b.first) && a.second == b.second;
}
int inline_inset_bool_pair_compare(struct inline_inset_bool_pair a, struct inline_inset_bool_pair b) {
    int order = inline_inset_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct inline_inset_bool_pair_option inline_inset_bool_pair_option_clone(struct inline_inset_bool_pair_option x) {
    return x;
}
bool inline_inset_bool_pair_option_equal(struct inline_inset_bool_pair_option a, struct inline_inset_bool_pair_option b) {
    return a.some == b.some && (!a.some || inline_inset_bool_pair_equal(a.value, b.value));
}
int inline_inset_bool_pair_option_compare(struct inline_inset_bool_pair_option a, struct inline_inset_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return inline_inset_bool_pair_compare(a.value, b.value);
}
struct slice_range_name_pair slice_range_name_pair_clone(struct slice_range_name_pair x) {
    return x;
}
bool slice_range_name_pair_equal(struct slice_range_name_pair a, struct slice_range_name_pair b) {
    return slice_equal(a.first, b.first) && a.second == b.second;
}
int slice_range_name_pair_compare(struct slice_range_name_pair a, struct slice_range_name_pair b) {
    int order = slice_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct slice_range_name_pair_x6 slice_range_name_pair_x6_clone(const struct slice_range_name_pair_x6 *x) {
    return *x;
}
bool slice_range_name_pair_x6_equal(const struct slice_range_name_pair_x6 *a, const struct slice_range_name_pair_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_range_name_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int slice_range_name_pair_x6_compare(const struct slice_range_name_pair_x6 *a, const struct slice_range_name_pair_x6 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_range_name_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct style_props_option style_props_option_clone(struct style_props_option x) {
    struct style_props_option copy = x;
    if (copy.some) copy.value = style_props_clone(&copy.value);
    return copy;
}
bool style_props_option_equal(struct style_props_option a, struct style_props_option b) {
    return a.some == b.some && (!a.some || style_props_equal(&a.value, &b.value));
}
int style_props_option_compare(struct style_props_option a, struct style_props_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_props_compare(&a.value, &b.value);
}
struct style_style_theme_entry_list_list style_style_theme_entry_list_list_clone(struct style_style_theme_entry_list_list x) {
    struct style_style_theme_entry_list_list copy = COPY(x);
    EACH (item, copy) *item = style_style_theme_entry_list_clone((*item));
    return copy;
}
bool style_style_theme_entry_list_list_equal(struct style_style_theme_entry_list_list a, struct style_style_theme_entry_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_style_theme_entry_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int style_style_theme_entry_list_list_compare(struct style_style_theme_entry_list_list a, struct style_style_theme_entry_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_style_theme_entry_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_style_theme_entry_list_list_option style_style_theme_entry_list_list_option_clone(struct style_style_theme_entry_list_list_option x) {
    struct style_style_theme_entry_list_list_option copy = x;
    if (copy.some) copy.value = style_style_theme_entry_list_list_clone(copy.value);
    return copy;
}
bool style_style_theme_entry_list_list_option_equal(struct style_style_theme_entry_list_list_option a, struct style_style_theme_entry_list_list_option b) {
    return a.some == b.some && (!a.some || style_style_theme_entry_list_list_equal(a.value, b.value));
}
int style_style_theme_entry_list_list_option_compare(struct style_style_theme_entry_list_list_option a, struct style_style_theme_entry_list_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_style_theme_entry_list_list_compare(a.value, b.value);
}
struct background_image_x2 background_image_x2_clone(const struct background_image_x2 *x) {
    struct background_image_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = background_image_clone(&copy.at[i]);
    return copy;
}
bool background_image_x2_equal(const struct background_image_x2 *a, const struct background_image_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(background_image_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int background_image_x2_compare(const struct background_image_x2 *a, const struct background_image_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = background_image_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct u16_wide_value_shared_pair u16_wide_value_shared_pair_clone(struct u16_wide_value_shared_pair x) {
    struct u16_wide_value_shared_pair copy = x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool u16_wide_value_shared_pair_equal(struct u16_wide_value_shared_pair a, struct u16_wide_value_shared_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && wide_value_equal(a.second, b.second)));
}
int u16_wide_value_shared_pair_compare(struct u16_wide_value_shared_pair a, struct u16_wide_value_shared_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : wide_value_compare(a.second, b.second));
}
struct slice_corner_slice_triple_list slice_corner_slice_triple_list_clone(struct slice_corner_slice_triple_list x) {
    struct slice_corner_slice_triple_list copy = COPY(x);
    return copy;
}
bool slice_corner_slice_triple_list_equal(struct slice_corner_slice_triple_list a, struct slice_corner_slice_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_corner_slice_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_corner_slice_triple_list_compare(struct slice_corner_slice_triple_list a, struct slice_corner_slice_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_corner_slice_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct env_edge_list env_edge_list_clone(struct env_edge_list x) {
    struct env_edge_list copy = COPY(x);
    return copy;
}
bool env_edge_list_equal(struct env_edge_list a, struct env_edge_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int env_edge_list_compare(struct env_edge_list a, struct env_edge_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct region_list region_list_clone(struct region_list x) {
    struct region_list copy = COPY(x);
    return copy;
}
bool region_list_equal(struct region_list a, struct region_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int region_list_compare(struct region_list a, struct region_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct intrinsic_size_list intrinsic_size_list_clone(struct intrinsic_size_list x) {
    struct intrinsic_size_list copy = COPY(x);
    return copy;
}
bool intrinsic_size_list_equal(struct intrinsic_size_list a, struct intrinsic_size_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int intrinsic_size_list_compare(struct intrinsic_size_list a, struct intrinsic_size_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct container_unit_list container_unit_list_clone(struct container_unit_list x) {
    struct container_unit_list copy = COPY(x);
    return copy;
}
bool container_unit_list_equal(struct container_unit_list a, struct container_unit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int container_unit_list_compare(struct container_unit_list a, struct container_unit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct viewport_unit_list viewport_unit_list_clone(struct viewport_unit_list x) {
    struct viewport_unit_list copy = COPY(x);
    return copy;
}
bool viewport_unit_list_equal(struct viewport_unit_list a, struct viewport_unit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int viewport_unit_list_compare(struct viewport_unit_list a, struct viewport_unit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct segment_var_list segment_var_list_clone(struct segment_var_list x) {
    struct segment_var_list copy = COPY(x);
    return copy;
}
bool segment_var_list_equal(struct segment_var_list a, struct segment_var_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int segment_var_list_compare(struct segment_var_list a, struct segment_var_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct title_bar_var_list title_bar_var_list_clone(struct title_bar_var_list x) {
    struct title_bar_var_list copy = COPY(x);
    return copy;
}
bool title_bar_var_list_equal(struct title_bar_var_list a, struct title_bar_var_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int title_bar_var_list_compare(struct title_bar_var_list a, struct title_bar_var_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_range_name_pair_list slice_range_name_pair_list_clone(struct slice_range_name_pair_list x) {
    struct slice_range_name_pair_list copy = COPY(x);
    return copy;
}
bool slice_range_name_pair_list_equal(struct slice_range_name_pair_list a, struct slice_range_name_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_range_name_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_range_name_pair_list_compare(struct slice_range_name_pair_list a, struct slice_range_name_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_range_name_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int text_key_order(const void *a, const void *b) {
    return text_key_compare(&(*(const struct text_key *)a), &(*(const struct text_key *)b));
}
