// exact-kernel-style/out/schema.rs
#include "../style.h"

static struct dimension dimension_points(float n) {
    return (struct dimension){.kind = DIMENSION_POINTS, .points = n};
}

static struct color_value fixed_color(uint32_t rgba) {
    return (struct color_value){.kind = COLOR_VALUE_FIXED, .fixed = {rgba}};
}

static struct color_value role_color(uint8_t role) {
    return (struct color_value){.kind = COLOR_VALUE_ROLE, .role = role};
}

// schema.rs:485-549
struct rare_rows rare_rows_default(void) {
    return (struct rare_rows){
        .aspect_ratio = aspect_ratio_default(),
        .grid_template_columns = grid_tracks_default(),
        .grid_template_rows = grid_tracks_default(),
        .grid_column = grid_placement_default(),
        .grid_row = grid_placement_default(),
        .stop_color = PAINT_BLACK,
        .stop_opacity = 1.0f,
        .flood_color = PAINT_BLACK,
        .flood_opacity = 1.0f,
        .lighting_color = PAINT_WHITE,
        .drag_timeline = drag_timeline_default(),
        .corner_shape = corner_shape_default(),
        .perspective_origin = transform_origin_default(),
        .animation_trigger = ANIMATION_TRIGGER_VIEW,
        .scroll_padding_top = dimension_points(0.0f),
        .scroll_padding_right = dimension_points(0.0f),
        .scroll_padding_bottom = dimension_points(0.0f),
        .scroll_padding_left = dimension_points(0.0f),
        .placeholder_color = fixed_color(0),
        .scroll_margin_top = dimension_points(0.0f),
        .scroll_margin_right = dimension_points(0.0f),
        .scroll_margin_bottom = dimension_points(0.0f),
        .scroll_margin_left = dimension_points(0.0f),
        .zoom = 1.0f,
        .vertical_align = VERTICAL_ALIGN_BASELINE,
        .baseline_shift = dimension_points(0.0f),
        .outline_color = {},
        .tint_adjustment = TINT_ADJUSTMENT_AUTO,
        .hit_slop_top = dimension_points(0.0f),
        .hit_slop_right = dimension_points(0.0f),
        .hit_slop_bottom = dimension_points(0.0f),
        .hit_slop_left = dimension_points(0.0f),
        .glass_tint = fixed_color(0),
        .scroll_timeline_axis = TIMELINE_AXIS_BLOCK,
        .view_timeline_axis = TIMELINE_AXIS_BLOCK,
        .content_visibility = CONTENT_VISIBILITY_VISIBLE,
        .contain_intrinsic_height = {},
        .padding_inline_start = dimension_points(0.0f),
        .padding_inline_end = dimension_points(0.0f),
        .margin_inline_start = dimension_points(0.0f),
        .margin_inline_end = dimension_points(0.0f),
    };
}

// schema.rs:551-551
thread_local struct rare_rows_option INITIAL_RARE;

// schema.rs:559-559
bool rare_is_initial(const struct rare *self) {
    return !self->value;
}

// schema.rs:569-569
const struct rare_rows *rare_deref(const struct rare *self) {
    if (self->value)
        return self->value;
    if (!INITIAL_RARE.some) {
        clear_at_end(&INITIAL_RARE, sizeof INITIAL_RARE);
        INITIAL_RARE = (struct rare_rows_option){true, rare_rows_default()};
    }
    return &INITIAL_RARE.value;
}

// schema.rs:572-574
struct rare_rows *rare_deref_mut(struct rare *self) {
    if (!self->value)
        self->value = BOX(rare_rows_default());
    OWN(&self->value, rare_rows_clone(self->value));
    return self->value;
}

// schema.rs:577-583
bool rare_equal(const struct rare *self, const struct rare *other) {
    if (self->value && other->value && self->value == other->value)
        return true;
    if (!self->value && !other->value)
        return true;
    return rare_rows_equal(rare_deref(self), rare_deref(other));
}

// schema.rs:661-735
struct cold_rows cold_rows_default(void) {
    return (struct cold_rows){
        .z_index = {},
        .border_color_top = {},
        .border_color_right = {},
        .border_color_bottom = {},
        .border_color_left = {},
        .box_shadow = {},
        .backdrop_filter = {},
        .translate = {},
        .scale = {1.0f, 1.0f},
        .rotate = 0.0f,
        .object_fit = OBJECT_FIT_FILL,
        .text_overflow = TEXT_OVERFLOW_CLIP,
        .transition = {},
        .overscroll_behavior_x = OVERSCROLL_BEHAVIOR_AUTO,
        .overscroll_behavior_y = OVERSCROLL_BEHAVIOR_AUTO,
        .scroll_snap_type = SCROLL_SNAP_TYPE_NONE,
        .scroll_snap_align = SCROLL_SNAP_ALIGN_NONE,
        .touch_action = GENERATED_TOUCH_ACTION_AUTO,
        .scrollbar_width = SCROLLBAR_WIDTH_AUTO,
        .tint_color = {true, role_color(43)},
        .scroll_behavior = SCROLL_BEHAVIOR_AUTO,
        .cx = dimension_points(0.0f),
        .cy = dimension_points(0.0f),
        .r = dimension_points(0.0f),
        .x = dimension_points(0.0f),
        .y = dimension_points(0.0f),
        .rx = {},
        .ry = {},
        .transform = {},
        .transform_origin = transform_origin_default(),
        .transform_box = TRANSFORM_BOX_VIEW_BOX,
        .vector_effect = VECTOR_EFFECT_NONE,
        .mask_type = MASK_TYPE_LUMINANCE,
        .filter = {},
        .mix_blend_mode = MIX_BLEND_MODE_NORMAL,
        .isolation = ISOLATION_AUTO,
        .background_image = {},
        .press_scale = 1.0f,
        .animation_range = {},
        .background_clip = BACKGROUND_CLIP_BORDER_BOX,
        .rotate_axis = rotate_axis_default(),
        .translate_z = 0.0f,
        .perspective = 0.0f,
        .backface_visibility = BACKFACE_VISIBILITY_VISIBLE,
        .symbol_value = -1.0f,
        .symbol_effect = SYMBOL_EFFECT_NONE,
        .press_haptic = PRESS_HAPTIC_NONE,
        .content_transition = CONTENT_TRANSITION_NONE,
        .scroll_edge_effect = 0,
        .hover_effect = HOVER_EFFECT_AUTO,
        .smart_invert = SMART_INVERT_AUTO,
        .background_attachment = BACKGROUND_ATTACHMENT_SCROLL,
        .resize = RESIZE_NONE,
        .user_select = USER_SELECT_AUTO,
        .position_area = POSITION_AREA_NONE,
        .translate_percent = {},
        .column_rule_width = 3.0f,
        .column_rule_style = COLUMN_RULE_STYLE_NONE,
        .column_rule_color = {},
        .control_corner_style = CONTROL_CORNER_STYLE_DYNAMIC,
        .fit = 100.0f,
        .position_try_fallbacks = {},
        .press_opacity = 1.0f,
        .press_background_color = fixed_color(0),
        .press_color = fixed_color(0),
        .press_opacity_to = 1.0f,
        .translate_velocity = {},
        .scroll_snap_stop = SCROLL_SNAP_STOP_NORMAL,
        .press_cursor = CURSOR_AUTO,
        .scroll_edge_effect_hidden = 0,
        .writing_mode = WRITING_MODE_HORIZONTAL_TB,
    };
}

// schema.rs:737-737
thread_local struct cold_rows_option INITIAL_COLD;

// schema.rs:745-745
bool cold_is_initial(const struct cold *self) {
    return !self->value;
}

// schema.rs:755-755
const struct cold_rows *cold_deref(const struct cold *self) {
    if (self->value)
        return self->value;
    if (!INITIAL_COLD.some) {
        clear_at_end(&INITIAL_COLD, sizeof INITIAL_COLD);
        INITIAL_COLD = (struct cold_rows_option){true, cold_rows_default()};
    }
    return &INITIAL_COLD.value;
}

// schema.rs:758-760
struct cold_rows *cold_deref_mut(struct cold *self) {
    if (!self->value)
        self->value = BOX(cold_rows_default());
    OWN(&self->value, cold_rows_clone(self->value));
    return self->value;
}

// schema.rs:763-769
bool cold_equal(const struct cold *self, const struct cold *other) {
    if (self->value && other->value && self->value == other->value)
        return true;
    if (!self->value && !other->value)
        return true;
    return cold_rows_equal(cold_deref(self), cold_deref(other));
}

// schema.rs:771-771
const struct cold_rows *ordinary_rows_deref(const struct ordinary_rows *self) {
    return cold_deref(&self->cold);
}

// schema.rs:772-772
struct cold_rows *ordinary_rows_deref_mut(struct ordinary_rows *self) {
    return cold_deref_mut(&self->cold);
}

// schema.rs:792-792
struct animation_declaration animation_declaration_share(struct animations *rows) {
    return (struct animation_declaration){rows};
}

// schema.rs:794-794
struct animation_declaration animation_declaration_from_animations(struct animations rows) {
    return animation_declaration_share(BOX(rows));
}

// schema.rs:797-800
const struct animations *animation_declaration_deref(const struct animation_declaration *self) {
    static const struct animations INITIAL = {};
    return self->rows ? self->rows : &INITIAL;
}

// schema.rs:806-810
bool animation_declaration_equal(const struct animation_declaration *self,
                                 const struct animation_declaration *other) {
    if (self->rows && other->rows && self->rows == other->rows)
        return true;
    if (!self->rows && !other->rows)
        return true;
    return animations_equal(animation_declaration_deref(self), animation_declaration_deref(other));
}

// schema.rs:813-946
struct ordinary_rows ordinary_rows_default(void) {
    return (struct ordinary_rows){
        .width = {},
        .height = {},
        .min_width = {},
        .min_height = {},
        .max_width = {},
        .max_height = {},
        .padding_top = dimension_points(0.0f),
        .padding_right = dimension_points(0.0f),
        .padding_bottom = dimension_points(0.0f),
        .padding_left = dimension_points(0.0f),
        .margin_top = dimension_points(0.0f),
        .margin_right = dimension_points(0.0f),
        .margin_bottom = dimension_points(0.0f),
        .margin_left = dimension_points(0.0f),
        .flex_direction = FLEX_DIRECTION_ROW,
        .flex_wrap = FLEX_WRAP_NOWRAP,
        .justify_content = JUSTIFY_CONTENT_NORMAL,
        .align_items = ALIGN_ITEMS_NORMAL,
        .align_self = ALIGN_SELF_AUTO,
        .align_content = ALIGN_CONTENT_NORMAL,
        .flex_grow = 0.0f,
        .flex_shrink = 1.0f,
        .flex_basis = {},
        .position_type = POSITION_TYPE_STATIC,
        .top = {},
        .right = {},
        .bottom = {},
        .left = {},
        .row_gap = 0.0f,
        .column_gap = 0.0f,
        .display = DISPLAY_BLOCK,
        .box_sizing = BOX_SIZING_CONTENT_BOX,
        .overflow_x = GENERATED_OVERFLOW_VISIBLE,
        .overflow_y = GENERATED_OVERFLOW_VISIBLE,
        .grid_auto_flow = GRID_AUTO_FLOW_ROW,
        .justify_items = JUSTIFY_ITEMS_NORMAL,
        .direction = GENERATED_DIRECTION_LTR,
        .border_width_top = 3.0f,
        .border_width_right = 3.0f,
        .border_width_bottom = 3.0f,
        .border_width_left = 3.0f,
        .background_color = {true, fixed_color(0)},
        .opacity = 1.0f,
        .border_radius_top_left = dimension_points(0.0f),
        .border_radius_top_right = dimension_points(0.0f),
        .border_radius_bottom_right = dimension_points(0.0f),
        .border_radius_bottom_left = dimension_points(0.0f),
        .caret_color = {},
        .font_size = 16.0f,
        .font_weight = 400,
        .font_style = FONT_STYLE_NORMAL,
        .font_family = 0,
        .text_align = TEXT_ALIGN_START,
        .line_height = {.kind = LINE_HEIGHT_NORMAL},
        .letter_spacing = 0.0f,
        .text_decoration_line = TEXT_DECORATION_LINE_NONE,
        .font_variant_numeric = 0,
        .line_clamp = 0,
        .text_color = role_color(1),
        .white_space = WHITE_SPACE_NORMAL,
        .field_sizing = FIELD_SIZING_FIXED,
        .overflow_wrap = OVERFLOW_WRAP_NORMAL,
        .border_style_top = BORDER_STYLE_NONE,
        .border_style_right = BORDER_STYLE_NONE,
        .border_style_bottom = BORDER_STYLE_NONE,
        .border_style_left = BORDER_STYLE_NONE,
        .wrap_flow = WRAP_FLOW_AUTO,
        .shape_margin = 0.0f,
        .interpolate_size = INTERPOLATE_SIZE_NUMERIC_ONLY,
        .fill = {.kind = PAINT_CURRENT_COLOR},
        .stroke = {.kind = PAINT_NONE},
        .stroke_width = 1.0f,
        .stroke_linecap = STROKE_LINECAP_BUTT,
        .stroke_linejoin = STROKE_LINEJOIN_MITER,
        .stroke_miterlimit = 4.0f,
        .stroke_dasharray = {},
        .stroke_dashoffset = 0.0f,
        .fill_opacity = 1.0f,
        .stroke_opacity = 1.0f,
        .fill_rule = FILL_RULE_NONZERO,
        .visibility = VISIBILITY_VISIBLE,
        .paint_order = paint_order_default(),
        .clip_rule = CLIP_RULE_NONZERO,
        .text_anchor = TEXT_ANCHOR_START,
        .dominant_baseline = DOMINANT_BASELINE_AUTO,
        .pointer_events = POINTER_EVENTS_AUTO,
        .marker_start = {},
        .marker_mid = {},
        .marker_end = {},
        .color_interpolation_filters = COLOR_INTERPOLATION_FILTERS_LINEAR_RGB,
        .text_transform = TEXT_TRANSFORM_NONE,
        .accent_color = {},
        .appearance = APPEARANCE_AUTO,
        .text_shadow = {},
        .text_stroke_width = 0.0f,
        .text_stroke_color = {},
        .symbol_rendering = SYMBOL_RENDERING_MONOCHROME,
        .symbol_palette = {},
        .cursor = CURSOR_AUTO,
        .order = 0,
        .text_indent = 0.0f,
        .hyphens = HYPHENS_MANUAL,
        .column_count = 0,
        .column_fill = COLUMN_FILL_BALANCE,
        .widows = 2,
        .orphans = 2,
        .break_before = BREAK_BETWEEN_AUTO,
        .break_after = BREAK_BETWEEN_AUTO,
        .break_inside = BREAK_INSIDE_AUTO,
        .dynamic_range_limit = DYNAMIC_RANGE_LIMIT_NO_LIMIT,
        .color_scheme = COLOR_SCHEME_NORMAL,
        .control_size = CONTROL_SIZE_MEDIUM,
        .text_box_trim = TEXT_BOX_TRIM_NONE,
        .text_box_edge = TEXT_BOX_EDGE_AUTO,
        .outline_style = OUTLINE_STYLE_NONE,
        .text_wrap_style = TEXT_WRAP_STYLE_AUTO,
        .mode = 0,
        .font_stretch = 100.0f,
        .font_variation_settings = {},
        .font_optical_sizing = FONT_OPTICAL_SIZING_AUTO,
        .font_smoothing = FONT_SMOOTHING_AUTO,
        .font_variant_ligatures = 0,
        .font_feature_settings = {},
        .local_inset_top = dimension_points(0.0f),
        .local_inset_right = dimension_points(0.0f),
        .local_inset_bottom = dimension_points(0.0f),
        .local_inset_left = dimension_points(0.0f),
        .image_rendering = IMAGE_RENDERING_AUTO,
        .rare = {},
        .cold = {},
    };
}

// schema.rs:951-951
thread_local struct ordinary_rows_option INITIAL_ORDINARY;

// schema.rs:960-960
const struct ordinary_rows *ordinary_deref(const struct ordinary *self) {
    if (self->value)
        return self->value;
    if (!INITIAL_ORDINARY.some) {
        clear_at_end(&INITIAL_ORDINARY, sizeof INITIAL_ORDINARY);
        INITIAL_ORDINARY = (struct ordinary_rows_option){true, ordinary_rows_default()};
    }
    return &INITIAL_ORDINARY.value;
}

// schema.rs:963-963
struct ordinary_rows *ordinary_deref_mut(struct ordinary *self) {
    if (!self->value)
        self->value = BOX(ordinary_rows_default());
    OWN(&self->value, ordinary_rows_clone(self->value));
    return self->value;
}

// schema.rs:966-970
bool ordinary_equal(const struct ordinary *self, const struct ordinary *other) {
    if (self->value && other->value && self->value == other->value)
        return true;
    if (!self->value && !other->value)
        return true;
    return ordinary_rows_equal(ordinary_deref(self), ordinary_deref(other));
}

// schema.rs:987-987
const struct ordinary_rows *style_props_deref(const struct style_props *self) {
    return ordinary_deref(&self->ordinary);
}

// schema.rs:988-988
struct ordinary_rows *style_props_deref_mut(struct style_props *self) {
    return ordinary_deref_mut(&self->ordinary);
}

// schema.rs:1039-1044
void style_props_clear(struct style_props *self, struct style_mask mask) {
    struct style_mask before = self->mask;
    struct style_props defaults = {};
    style_props_copy_rows(self, &defaults, mask);
    self->mask = style_mask_minus(before, mask);
    self->written = style_mask_minus(self->written, mask);
}
