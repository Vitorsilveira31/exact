// exact-kernel-style/out/schema.rs
#include "../style.h"

static struct row_value style_number(double n) {
    return (struct row_value){.kind = ROW_VALUE_NUMBER, .number = n};
}

static struct row_value style_enum(struct slice name) {
    return (struct row_value){.kind = ROW_VALUE_ENUM, .enum_ = name};
}

static struct row_value style_dimension(struct dimension d) {
    return (struct row_value){.kind = ROW_VALUE_DIMENSION, .dimension = d};
}

static struct row_value style_color(struct color_value color) {
    return (struct row_value){.kind = ROW_VALUE_COLOR_VALUE, .color_value = color};
}

// A colour option, or the keyword the row shows while it is unset.
static struct row_value style_color_or(struct color_value_option color, struct slice keyword) {
    return color.some ? style_color(color.value) : style_enum(keyword);
}

// schema.rs:2434-2698
// Read one row by id, untyped. Every codec has a form; nothing is skipped.
struct row_value style_props_get(const struct style_props *self, enum generated_style_id id) {
    const struct ordinary_rows *o = style_props_deref(self);
    const struct cold_rows *c = cold_deref(&o->cold);
    const struct rare_rows *r = rare_deref(&o->rare);
    switch (id) {
    case GENERATED_STYLE_ID_WIDTH:
        return style_dimension(dimension_clone(&o->width));
    case GENERATED_STYLE_ID_HEIGHT:
        return style_dimension(dimension_clone(&o->height));
    case GENERATED_STYLE_ID_MIN_WIDTH:
        return style_dimension(dimension_clone(&o->min_width));
    case GENERATED_STYLE_ID_MIN_HEIGHT:
        return style_dimension(dimension_clone(&o->min_height));
    case GENERATED_STYLE_ID_MAX_WIDTH:
        return style_dimension(dimension_clone(&o->max_width));
    case GENERATED_STYLE_ID_MAX_HEIGHT:
        return style_dimension(dimension_clone(&o->max_height));
    case GENERATED_STYLE_ID_PADDING_TOP:
        return style_dimension(dimension_clone(&o->padding_top));
    case GENERATED_STYLE_ID_PADDING_RIGHT:
        return style_dimension(dimension_clone(&o->padding_right));
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
        return style_dimension(dimension_clone(&o->padding_bottom));
    case GENERATED_STYLE_ID_PADDING_LEFT:
        return style_dimension(dimension_clone(&o->padding_left));
    case GENERATED_STYLE_ID_MARGIN_TOP:
        return style_dimension(dimension_clone(&o->margin_top));
    case GENERATED_STYLE_ID_MARGIN_RIGHT:
        return style_dimension(dimension_clone(&o->margin_right));
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
        return style_dimension(dimension_clone(&o->margin_bottom));
    case GENERATED_STYLE_ID_MARGIN_LEFT:
        return style_dimension(dimension_clone(&o->margin_left));
    case GENERATED_STYLE_ID_FLEX_DIRECTION:
        return style_enum(flex_direction_name(o->flex_direction));
    case GENERATED_STYLE_ID_FLEX_WRAP:
        return style_enum(flex_wrap_name(o->flex_wrap));
    case GENERATED_STYLE_ID_JUSTIFY_CONTENT:
        return style_enum(justify_content_name(o->justify_content));
    case GENERATED_STYLE_ID_ALIGN_ITEMS:
        return style_enum(align_items_name(o->align_items));
    case GENERATED_STYLE_ID_ALIGN_SELF:
        return style_enum(align_self_name(o->align_self));
    case GENERATED_STYLE_ID_ALIGN_CONTENT:
        return style_enum(align_content_name(o->align_content));
    case GENERATED_STYLE_ID_FLEX_GROW:
        return style_number(o->flex_grow);
    case GENERATED_STYLE_ID_FLEX_SHRINK:
        return style_number(o->flex_shrink);
    case GENERATED_STYLE_ID_FLEX_BASIS:
        return style_dimension(dimension_clone(&o->flex_basis));
    case GENERATED_STYLE_ID_POSITION_TYPE:
        return style_enum(position_type_name(o->position_type));
    case GENERATED_STYLE_ID_TOP:
        return style_dimension(dimension_clone(&o->top));
    case GENERATED_STYLE_ID_RIGHT:
        return style_dimension(dimension_clone(&o->right));
    case GENERATED_STYLE_ID_BOTTOM:
        return style_dimension(dimension_clone(&o->bottom));
    case GENERATED_STYLE_ID_LEFT:
        return style_dimension(dimension_clone(&o->left));
    case GENERATED_STYLE_ID_ROW_GAP:
        return style_number(o->row_gap);
    case GENERATED_STYLE_ID_COLUMN_GAP:
        return style_number(o->column_gap);
    case GENERATED_STYLE_ID_ASPECT_RATIO:
        return (struct row_value){.kind = ROW_VALUE_ASPECT_RATIO, .aspect_ratio = r->aspect_ratio};
    case GENERATED_STYLE_ID_DISPLAY:
        return style_enum(display_name(o->display));
    case GENERATED_STYLE_ID_BOX_SIZING:
        return style_enum(box_sizing_name(o->box_sizing));
    case GENERATED_STYLE_ID_OVERFLOW_X:
        return style_enum(generated_overflow_name(o->overflow_x));
    case GENERATED_STYLE_ID_OVERFLOW_Y:
        return style_enum(generated_overflow_name(o->overflow_y));
    case GENERATED_STYLE_ID_Z_INDEX:
        return c->z_index.some ? style_number(c->z_index.value) : style_enum(TEXT("auto"));
    case GENERATED_STYLE_ID_GRID_AUTO_FLOW:
        return style_enum(grid_auto_flow_name(o->grid_auto_flow));
    case GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS:
        return (struct row_value){.kind = ROW_VALUE_TRACKS, .tracks = &r->grid_template_columns};
    case GENERATED_STYLE_ID_GRID_TEMPLATE_ROWS:
        return (struct row_value){.kind = ROW_VALUE_TRACKS, .tracks = &r->grid_template_rows};
    case GENERATED_STYLE_ID_GRID_COLUMN:
        return (struct row_value){.kind = ROW_VALUE_PLACEMENT, .placement = &r->grid_column};
    case GENERATED_STYLE_ID_GRID_ROW:
        return (struct row_value){.kind = ROW_VALUE_PLACEMENT, .placement = &r->grid_row};
    case GENERATED_STYLE_ID_JUSTIFY_ITEMS:
        return style_enum(justify_items_name(o->justify_items));
    case GENERATED_STYLE_ID_DIRECTION:
        return style_enum(generated_direction_name(o->direction));
    case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
        return style_number(o->border_width_top);
    case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
        return style_number(o->border_width_right);
    case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
        return style_number(o->border_width_bottom);
    case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
        return style_number(o->border_width_left);
    case GENERATED_STYLE_ID_BACKGROUND_COLOR:
        return style_color_or(o->background_color, TEXT("currentcolor"));
    case GENERATED_STYLE_ID_OPACITY:
        return style_number(o->opacity);
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
        return style_dimension(dimension_clone(&o->border_radius_top_left));
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
        return style_dimension(dimension_clone(&o->border_radius_top_right));
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
        return style_dimension(dimension_clone(&o->border_radius_bottom_right));
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
        return style_dimension(dimension_clone(&o->border_radius_bottom_left));
    case GENERATED_STYLE_ID_BORDER_COLOR_TOP:
        return style_color_or(c->border_color_top, TEXT("currentcolor"));
    case GENERATED_STYLE_ID_BORDER_COLOR_RIGHT:
        return style_color_or(c->border_color_right, TEXT("currentcolor"));
    case GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM:
        return style_color_or(c->border_color_bottom, TEXT("currentcolor"));
    case GENERATED_STYLE_ID_BORDER_COLOR_LEFT:
        return style_color_or(c->border_color_left, TEXT("currentcolor"));
    case GENERATED_STYLE_ID_BOX_SHADOW:
        return (struct row_value){.kind = ROW_VALUE_BOX_SHADOW, .box_shadow = &c->box_shadow};
    case GENERATED_STYLE_ID_CARET_COLOR:
        return style_color_or(o->caret_color, TEXT("auto"));
    case GENERATED_STYLE_ID_BACKDROP_FILTER:
        return (struct row_value){.kind = ROW_VALUE_BACKDROP_FILTER, .backdrop_filter = &c->backdrop_filter};
    case GENERATED_STYLE_ID_TRANSLATE:
        return (struct row_value){.kind = ROW_VALUE_VEC2, .vec2 = c->translate};
    case GENERATED_STYLE_ID_SCALE:
        return (struct row_value){.kind = ROW_VALUE_VEC2, .vec2 = c->scale};
    case GENERATED_STYLE_ID_ROTATE:
        return style_number(c->rotate);
    case GENERATED_STYLE_ID_OBJECT_FIT:
        return style_enum(object_fit_name(c->object_fit));
    case GENERATED_STYLE_ID_FONT_SIZE:
        return style_number(o->font_size);
    case GENERATED_STYLE_ID_FONT_WEIGHT:
        return style_number(o->font_weight);
    case GENERATED_STYLE_ID_FONT_STYLE:
        return style_enum(font_style_name(o->font_style));
    case GENERATED_STYLE_ID_FONT_FAMILY:
        return style_number(o->font_family);
    case GENERATED_STYLE_ID_TEXT_ALIGN:
        return style_enum(text_align_name(o->text_align));
    case GENERATED_STYLE_ID_LINE_HEIGHT:
        return (struct row_value){.kind = ROW_VALUE_LINE_HEIGHT, .line_height = o->line_height};
    case GENERATED_STYLE_ID_LETTER_SPACING:
        return style_number(o->letter_spacing);
    case GENERATED_STYLE_ID_TEXT_DECORATION_LINE:
        return style_enum(text_decoration_line_name(o->text_decoration_line));
    case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC:
        return style_number(o->font_variant_numeric);
    case GENERATED_STYLE_ID_LINE_CLAMP:
        return style_number(o->line_clamp);
    case GENERATED_STYLE_ID_TEXT_OVERFLOW:
        return style_enum(text_overflow_name(c->text_overflow));
    case GENERATED_STYLE_ID_TEXT_COLOR:
        return style_color(o->text_color);
    case GENERATED_STYLE_ID_TRANSITION:
        return (struct row_value){.kind = ROW_VALUE_TRANSITIONS, .transitions = &c->transition};
    case GENERATED_STYLE_ID_WHITE_SPACE:
        return style_enum(white_space_name(o->white_space));
    case GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_X:
        return style_enum(overscroll_behavior_name(c->overscroll_behavior_x));
    case GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_Y:
        return style_enum(overscroll_behavior_name(c->overscroll_behavior_y));
    case GENERATED_STYLE_ID_FIELD_SIZING:
        return style_enum(field_sizing_name(o->field_sizing));
    case GENERATED_STYLE_ID_SCROLL_SNAP_TYPE:
        return style_enum(scroll_snap_type_name(c->scroll_snap_type));
    case GENERATED_STYLE_ID_SCROLL_SNAP_ALIGN:
        return style_enum(scroll_snap_align_name(c->scroll_snap_align));
    case GENERATED_STYLE_ID_TOUCH_ACTION:
        return style_enum(generated_touch_action_name(c->touch_action));
    case GENERATED_STYLE_ID_CLIP_PATH:
        return (struct row_value){.kind = ROW_VALUE_CLIP_PATH, .clip_path = &r->clip_path};
    case GENERATED_STYLE_ID_SCROLLBAR_WIDTH:
        return style_enum(scrollbar_width_name(c->scrollbar_width));
    case GENERATED_STYLE_ID_TINT_COLOR:
        return style_color_or(c->tint_color, TEXT("currentcolor"));
    case GENERATED_STYLE_ID_OVERFLOW_WRAP:
        return style_enum(overflow_wrap_name(o->overflow_wrap));
    case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
        return style_enum(border_style_name(o->border_style_top));
    case GENERATED_STYLE_ID_BORDER_STYLE_RIGHT:
        return style_enum(border_style_name(o->border_style_right));
    case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
        return style_enum(border_style_name(o->border_style_bottom));
    case GENERATED_STYLE_ID_BORDER_STYLE_LEFT:
        return style_enum(border_style_name(o->border_style_left));
    case GENERATED_STYLE_ID_WRAP_FLOW:
        return style_enum(wrap_flow_name(o->wrap_flow));
    case GENERATED_STYLE_ID_SHAPE_OUTSIDE:
        return (struct row_value){.kind = ROW_VALUE_SHAPE_OUTSIDE, .shape_outside = &r->shape_outside};
    case GENERATED_STYLE_ID_SHAPE_MARGIN:
        return style_number(o->shape_margin);
    case GENERATED_STYLE_ID_INTERPOLATE_SIZE:
        return style_enum(interpolate_size_name(o->interpolate_size));
    case GENERATED_STYLE_ID_SCROLL_BEHAVIOR:
        return style_enum(scroll_behavior_name(c->scroll_behavior));
    case GENERATED_STYLE_ID_FILL:
        return (struct row_value){.kind = ROW_VALUE_PAINT, .paint = &o->fill};
    case GENERATED_STYLE_ID_STROKE:
        return (struct row_value){.kind = ROW_VALUE_PAINT, .paint = &o->stroke};
    case GENERATED_STYLE_ID_STROKE_WIDTH:
        return style_number(o->stroke_width);
    case GENERATED_STYLE_ID_STROKE_LINECAP:
        return style_enum(stroke_linecap_name(o->stroke_linecap));
    case GENERATED_STYLE_ID_STROKE_LINEJOIN:
        return style_enum(stroke_linejoin_name(o->stroke_linejoin));
    case GENERATED_STYLE_ID_STROKE_MITERLIMIT:
        return style_number(o->stroke_miterlimit);
    case GENERATED_STYLE_ID_STROKE_DASHARRAY:
        return (struct row_value){.kind = ROW_VALUE_DASH_ARRAY, .dash_array = &o->stroke_dasharray};
    case GENERATED_STYLE_ID_STROKE_DASHOFFSET:
        return style_number(o->stroke_dashoffset);
    case GENERATED_STYLE_ID_FILL_OPACITY:
        return style_number(o->fill_opacity);
    case GENERATED_STYLE_ID_STROKE_OPACITY:
        return style_number(o->stroke_opacity);
    case GENERATED_STYLE_ID_FILL_RULE:
        return style_enum(fill_rule_name(o->fill_rule));
    case GENERATED_STYLE_ID_CX:
        return style_dimension(dimension_clone(&c->cx));
    case GENERATED_STYLE_ID_CY:
        return style_dimension(dimension_clone(&c->cy));
    case GENERATED_STYLE_ID_R:
        return style_dimension(dimension_clone(&c->r));
    case GENERATED_STYLE_ID_ANIMATION:
        return (struct row_value){.kind = ROW_VALUE_ANIMATIONS,
                                  .animations = animation_declaration_deref(&self->animation)};
    case GENERATED_STYLE_ID_X:
        return style_dimension(dimension_clone(&c->x));
    case GENERATED_STYLE_ID_Y:
        return style_dimension(dimension_clone(&c->y));
    case GENERATED_STYLE_ID_RX:
        return style_dimension(dimension_clone(&c->rx));
    case GENERATED_STYLE_ID_RY:
        return style_dimension(dimension_clone(&c->ry));
    case GENERATED_STYLE_ID_TRANSFORM:
        return (struct row_value){.kind = ROW_VALUE_TRANSFORM, .transform = &c->transform};
    case GENERATED_STYLE_ID_TRANSFORM_ORIGIN:
        return (struct row_value){.kind = ROW_VALUE_TRANSFORM_ORIGIN,
                                  .transform_origin = &c->transform_origin};
    case GENERATED_STYLE_ID_TRANSFORM_BOX:
        return style_enum(transform_box_name(c->transform_box));
    case GENERATED_STYLE_ID_VECTOR_EFFECT:
        return style_enum(vector_effect_name(c->vector_effect));
    case GENERATED_STYLE_ID_VISIBILITY:
        return style_enum(visibility_name(o->visibility));
    case GENERATED_STYLE_ID_STOP_COLOR:
        return (struct row_value){.kind = ROW_VALUE_PAINT, .paint = &r->stop_color};
    case GENERATED_STYLE_ID_STOP_OPACITY:
        return style_number(r->stop_opacity);
    case GENERATED_STYLE_ID_PAINT_ORDER:
        return (struct row_value){.kind = ROW_VALUE_PAINT_ORDER, .paint_order = o->paint_order};
    case GENERATED_STYLE_ID_CLIP_RULE:
        return style_enum(clip_rule_name(o->clip_rule));
    case GENERATED_STYLE_ID_TEXT_ANCHOR:
        return style_enum(text_anchor_name(o->text_anchor));
    case GENERATED_STYLE_ID_DOMINANT_BASELINE:
        return style_enum(dominant_baseline_name(o->dominant_baseline));
    case GENERATED_STYLE_ID_POINTER_EVENTS:
        return style_enum(pointer_events_name(o->pointer_events));
    case GENERATED_STYLE_ID_MARKER_START:
        return (struct row_value){.kind = ROW_VALUE_MARKER, .marker = &o->marker_start};
    case GENERATED_STYLE_ID_MARKER_MID:
        return (struct row_value){.kind = ROW_VALUE_MARKER, .marker = &o->marker_mid};
    case GENERATED_STYLE_ID_MARKER_END:
        return (struct row_value){.kind = ROW_VALUE_MARKER, .marker = &o->marker_end};
    case GENERATED_STYLE_ID_SVG_MASK:
        return (struct row_value){.kind = ROW_VALUE_MARKER, .marker = &r->svg_mask};
    case GENERATED_STYLE_ID_MASK_TYPE:
        return style_enum(mask_type_name(c->mask_type));
    case GENERATED_STYLE_ID_FILTER:
        return (struct row_value){.kind = ROW_VALUE_FILTER, .filter = &c->filter};
    case GENERATED_STYLE_ID_FLOOD_COLOR:
        return (struct row_value){.kind = ROW_VALUE_PAINT, .paint = &r->flood_color};
    case GENERATED_STYLE_ID_FLOOD_OPACITY:
        return style_number(r->flood_opacity);
    case GENERATED_STYLE_ID_LIGHTING_COLOR:
        return (struct row_value){.kind = ROW_VALUE_PAINT, .paint = &r->lighting_color};
    case GENERATED_STYLE_ID_COLOR_INTERPOLATION_FILTERS:
        return style_enum(color_interpolation_filters_name(o->color_interpolation_filters));
    case GENERATED_STYLE_ID_MIX_BLEND_MODE:
        return style_enum(mix_blend_mode_name(c->mix_blend_mode));
    case GENERATED_STYLE_ID_ISOLATION:
        return style_enum(isolation_name(c->isolation));
    case GENERATED_STYLE_ID_TEXT_TRANSFORM:
        return style_enum(text_transform_name(o->text_transform));
    case GENERATED_STYLE_ID_BACKGROUND_IMAGE:
        return (struct row_value){.kind = ROW_VALUE_BACKGROUND_IMAGE,
                                  .background_image = &c->background_image};
    case GENERATED_STYLE_ID_EXIT_ANIMATION:
        return (struct row_value){.kind = ROW_VALUE_ANIMATIONS, .animations = &r->exit_animation};
    case GENERATED_STYLE_ID_LAYOUT_TRANSITION:
        return (struct row_value){.kind = ROW_VALUE_TRANSITIONS, .transitions = &r->layout_transition};
    case GENERATED_STYLE_ID_PRESS_SCALE:
        return style_number(c->press_scale);
    case GENERATED_STYLE_ID_ACCENT_COLOR:
        return style_color_or(o->accent_color, TEXT("auto"));
    case GENERATED_STYLE_ID_APPEARANCE:
        return style_enum(appearance_name(o->appearance));
    case GENERATED_STYLE_ID_DRAG_TIMELINE:
        return (struct row_value){.kind = ROW_VALUE_DRAG_TIMELINE, .drag_timeline = &r->drag_timeline};
    case GENERATED_STYLE_ID_ANIMATION_TIMELINE:
        return (struct row_value){.kind = ROW_VALUE_ANIMATION_TIMELINE,
                                  .animation_timeline = &r->animation_timeline};
    case GENERATED_STYLE_ID_ANIMATION_RANGE:
        return (struct row_value){.kind = ROW_VALUE_ANIMATION_RANGE, .animation_range = &c->animation_range};
    case GENERATED_STYLE_ID_TIMELINE_SCOPE:
        return (struct row_value){.kind = ROW_VALUE_TIMELINE_SCOPE, .timeline_scope = &r->timeline_scope};
    case GENERATED_STYLE_ID_TEXT_SHADOW:
        return (struct row_value){.kind = ROW_VALUE_TEXT_SHADOW, .text_shadow = &o->text_shadow};
    case GENERATED_STYLE_ID_MASK_IMAGE:
        return (struct row_value){.kind = ROW_VALUE_MASK_IMAGE, .mask_image = &r->mask_image};
    case GENERATED_STYLE_ID_CORNER_SHAPE:
        return (struct row_value){.kind = ROW_VALUE_CORNER_SHAPE, .corner_shape = &r->corner_shape};
    case GENERATED_STYLE_ID_TEXT_STROKE_WIDTH:
        return style_number(o->text_stroke_width);
    case GENERATED_STYLE_ID_TEXT_STROKE_COLOR:
        return style_color_or(o->text_stroke_color, TEXT("currentcolor"));
    case GENERATED_STYLE_ID_BACKGROUND_CLIP:
        return style_enum(background_clip_name(c->background_clip));
    case GENERATED_STYLE_ID_ROTATE_AXIS:
        return (struct row_value){.kind = ROW_VALUE_ROTATE_AXIS, .rotate_axis = c->rotate_axis};
    case GENERATED_STYLE_ID_TRANSLATE_Z:
        return style_number(c->translate_z);
    case GENERATED_STYLE_ID_PERSPECTIVE:
        return style_number(c->perspective);
    case GENERATED_STYLE_ID_PERSPECTIVE_ORIGIN:
        return (struct row_value){.kind = ROW_VALUE_TRANSFORM_ORIGIN,
                                  .transform_origin = &r->perspective_origin};
    case GENERATED_STYLE_ID_BACKFACE_VISIBILITY:
        return style_enum(backface_visibility_name(c->backface_visibility));
    case GENERATED_STYLE_ID_SYMBOL_RENDERING:
        return style_enum(symbol_rendering_name(o->symbol_rendering));
    case GENERATED_STYLE_ID_SYMBOL_PALETTE:
        return (struct row_value){.kind = ROW_VALUE_SYMBOL_PALETTE, .symbol_palette = &o->symbol_palette};
    case GENERATED_STYLE_ID_SYMBOL_VALUE:
        return style_number(c->symbol_value);
    case GENERATED_STYLE_ID_SYMBOL_EFFECT:
        return style_enum(symbol_effect_name(c->symbol_effect));
    case GENERATED_STYLE_ID_PRESS_HAPTIC:
        return style_enum(press_haptic_name(c->press_haptic));
    case GENERATED_STYLE_ID_CONTENT_TRANSITION:
        return style_enum(content_transition_name(c->content_transition));
    case GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT:
        return style_number(c->scroll_edge_effect);
    case GENERATED_STYLE_ID_HOVER_EFFECT:
        return style_enum(hover_effect_name(c->hover_effect));
    case GENERATED_STYLE_ID_SMART_INVERT:
        return style_enum(smart_invert_name(c->smart_invert));
    case GENERATED_STYLE_ID_BACKGROUND_ATTACHMENT:
        return style_enum(background_attachment_name(c->background_attachment));
    case GENERATED_STYLE_ID_CURSOR:
        return style_enum(cursor_name(o->cursor));
    case GENERATED_STYLE_ID_RESIZE:
        return style_enum(resize_name(c->resize));
    case GENERATED_STYLE_ID_USER_SELECT:
        return style_enum(user_select_name(c->user_select));
    case GENERATED_STYLE_ID_ORDER:
        return style_number(o->order);
    case GENERATED_STYLE_ID_POSITION_AREA:
        return style_enum(position_area_name(c->position_area));
    case GENERATED_STYLE_ID_TEXT_INDENT:
        return style_number(o->text_indent);
    case GENERATED_STYLE_ID_HYPHENS:
        return style_enum(hyphens_name(o->hyphens));
    case GENERATED_STYLE_ID_TRANSLATE_PERCENT:
        return (struct row_value){.kind = ROW_VALUE_VEC2, .vec2 = c->translate_percent};
    case GENERATED_STYLE_ID_COLUMN_COUNT:
        return style_number(o->column_count);
    case GENERATED_STYLE_ID_COLUMN_WIDTH:
        return style_dimension(dimension_clone(&r->column_width));
    case GENERATED_STYLE_ID_COLUMN_FILL:
        return style_enum(column_fill_name(o->column_fill));
    case GENERATED_STYLE_ID_COLUMN_RULE_WIDTH:
        return style_number(c->column_rule_width);
    case GENERATED_STYLE_ID_COLUMN_RULE_STYLE:
        return style_enum(column_rule_style_name(c->column_rule_style));
    case GENERATED_STYLE_ID_COLUMN_RULE_COLOR:
        return style_color_or(c->column_rule_color, TEXT("currentcolor"));
    case GENERATED_STYLE_ID_WIDOWS:
        return style_number(o->widows);
    case GENERATED_STYLE_ID_ORPHANS:
        return style_number(o->orphans);
    case GENERATED_STYLE_ID_BREAK_BEFORE:
        return style_enum(break_between_name(o->break_before));
    case GENERATED_STYLE_ID_BREAK_AFTER:
        return style_enum(break_between_name(o->break_after));
    case GENERATED_STYLE_ID_BREAK_INSIDE:
        return style_enum(break_inside_name(o->break_inside));
    case GENERATED_STYLE_ID_DYNAMIC_RANGE_LIMIT:
        return style_enum(dynamic_range_limit_name(o->dynamic_range_limit));
    case GENERATED_STYLE_ID_COLOR_SCHEME:
        return style_enum(color_scheme_name(o->color_scheme));
    case GENERATED_STYLE_ID_ANIMATION_TRIGGER:
        return style_enum(animation_trigger_name(r->animation_trigger));
    case GENERATED_STYLE_ID_SCROLL_PADDING_TOP:
        return style_dimension(dimension_clone(&r->scroll_padding_top));
    case GENERATED_STYLE_ID_SCROLL_PADDING_RIGHT:
        return style_dimension(dimension_clone(&r->scroll_padding_right));
    case GENERATED_STYLE_ID_SCROLL_PADDING_BOTTOM:
        return style_dimension(dimension_clone(&r->scroll_padding_bottom));
    case GENERATED_STYLE_ID_SCROLL_PADDING_LEFT:
        return style_dimension(dimension_clone(&r->scroll_padding_left));
    case GENERATED_STYLE_ID_CONTROL_SIZE:
        return style_enum(control_size_name(o->control_size));
    case GENERATED_STYLE_ID_CONTROL_CORNER_STYLE:
        return style_enum(control_corner_style_name(c->control_corner_style));
    case GENERATED_STYLE_ID_FIT:
        return style_number(c->fit);
    case GENERATED_STYLE_ID_TEXT_BOX_TRIM:
        return style_enum(text_box_trim_name(o->text_box_trim));
    case GENERATED_STYLE_ID_TEXT_BOX_EDGE:
        return style_enum(text_box_edge_name(o->text_box_edge));
    case GENERATED_STYLE_ID_OUTLINE_STYLE:
        return style_enum(outline_style_name(o->outline_style));
    case GENERATED_STYLE_ID_TEXT_WRAP_STYLE:
        return style_enum(text_wrap_style_name(o->text_wrap_style));
    case GENERATED_STYLE_ID_PLACEHOLDER_COLOR:
        return style_color(r->placeholder_color);
    case GENERATED_STYLE_ID_POSITION_TRY_FALLBACKS:
        return (struct row_value){.kind = ROW_VALUE_POSITION_TRY_FALLBACKS,
                                  .position_try_fallbacks = &c->position_try_fallbacks};
    case GENERATED_STYLE_ID_SCROLL_MARGIN_TOP:
        return style_dimension(dimension_clone(&r->scroll_margin_top));
    case GENERATED_STYLE_ID_SCROLL_MARGIN_RIGHT:
        return style_dimension(dimension_clone(&r->scroll_margin_right));
    case GENERATED_STYLE_ID_SCROLL_MARGIN_BOTTOM:
        return style_dimension(dimension_clone(&r->scroll_margin_bottom));
    case GENERATED_STYLE_ID_SCROLL_MARGIN_LEFT:
        return style_dimension(dimension_clone(&r->scroll_margin_left));
    case GENERATED_STYLE_ID_MODE:
        return style_number(o->mode);
    case GENERATED_STYLE_ID_PRESS_OPACITY:
        return style_number(c->press_opacity);
    case GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR:
        return style_color(c->press_background_color);
    case GENERATED_STYLE_ID_PRESS_COLOR:
        return style_color(c->press_color);
    case GENERATED_STYLE_ID_PRESS_OPACITY_TO:
        return style_number(c->press_opacity_to);
    case GENERATED_STYLE_ID_FONT_STRETCH:
        return style_number(o->font_stretch);
    case GENERATED_STYLE_ID_FONT_VARIATION_SETTINGS:
        return (struct row_value){.kind = ROW_VALUE_FONT_VARIATIONS,
                                  .font_variations = &o->font_variation_settings};
    case GENERATED_STYLE_ID_FONT_OPTICAL_SIZING:
        return style_enum(font_optical_sizing_name(o->font_optical_sizing));
    case GENERATED_STYLE_ID_ZOOM:
        return style_number(r->zoom);
    case GENERATED_STYLE_ID_VERTICAL_ALIGN:
        return style_enum(vertical_align_name(r->vertical_align));
    case GENERATED_STYLE_ID_BASELINE_SHIFT:
        return style_dimension(dimension_clone(&r->baseline_shift));
    case GENERATED_STYLE_ID_FONT_SMOOTHING:
        return style_enum(font_smoothing_name(o->font_smoothing));
    case GENERATED_STYLE_ID_BORDER_SPACING:
        return style_number(r->border_spacing);
    case GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES:
        return style_number(o->font_variant_ligatures);
    case GENERATED_STYLE_ID_OUTLINE_WIDTH:
        return style_number(r->outline_width);
    case GENERATED_STYLE_ID_OUTLINE_COLOR:
        return style_color_or(r->outline_color, TEXT("currentcolor"));
    case GENERATED_STYLE_ID_OUTLINE_OFFSET:
        return style_number(r->outline_offset);
    case GENERATED_STYLE_ID_TINT_ADJUSTMENT:
        return style_enum(tint_adjustment_name(r->tint_adjustment));
    case GENERATED_STYLE_ID_HIT_SLOP_TOP:
        return style_dimension(dimension_clone(&r->hit_slop_top));
    case GENERATED_STYLE_ID_HIT_SLOP_RIGHT:
        return style_dimension(dimension_clone(&r->hit_slop_right));
    case GENERATED_STYLE_ID_HIT_SLOP_BOTTOM:
        return style_dimension(dimension_clone(&r->hit_slop_bottom));
    case GENERATED_STYLE_ID_HIT_SLOP_LEFT:
        return style_dimension(dimension_clone(&r->hit_slop_left));
    case GENERATED_STYLE_ID_FONT_FEATURE_SETTINGS:
        return (struct row_value){.kind = ROW_VALUE_FONT_FEATURES,
                                  .font_features = &o->font_feature_settings};
    case GENERATED_STYLE_ID_GLASS_TINT:
        return style_color(r->glass_tint);
    case GENERATED_STYLE_ID_TRANSLATE_VELOCITY:
        return (struct row_value){.kind = ROW_VALUE_VEC2, .vec2 = c->translate_velocity};
    case GENERATED_STYLE_ID_SCROLL_TIMELINE_NAME:
        return (struct row_value){.kind = ROW_VALUE_TIMELINE_NAME, .timeline_name = &r->scroll_timeline_name};
    case GENERATED_STYLE_ID_SCROLL_TIMELINE_AXIS:
        return style_enum(timeline_axis_name(r->scroll_timeline_axis));
    case GENERATED_STYLE_ID_VIEW_TIMELINE_NAME:
        return (struct row_value){.kind = ROW_VALUE_TIMELINE_NAME, .timeline_name = &r->view_timeline_name};
    case GENERATED_STYLE_ID_VIEW_TIMELINE_AXIS:
        return style_enum(timeline_axis_name(r->view_timeline_axis));
    case GENERATED_STYLE_ID_VIEW_TIMELINE_INSET:
        return (struct row_value){.kind = ROW_VALUE_VIEW_TIMELINE_INSET,
                                  .view_timeline_inset = &r->view_timeline_inset};
    case GENERATED_STYLE_ID_SCROLL_SNAP_STOP:
        return style_enum(scroll_snap_stop_name(c->scroll_snap_stop));
    case GENERATED_STYLE_ID_SAFE_AREA:
        return style_number(r->safe_area);
    case GENERATED_STYLE_ID_LOCAL_INSET_TOP:
        return style_dimension(dimension_clone(&o->local_inset_top));
    case GENERATED_STYLE_ID_LOCAL_INSET_RIGHT:
        return style_dimension(dimension_clone(&o->local_inset_right));
    case GENERATED_STYLE_ID_LOCAL_INSET_BOTTOM:
        return style_dimension(dimension_clone(&o->local_inset_bottom));
    case GENERATED_STYLE_ID_LOCAL_INSET_LEFT:
        return style_dimension(dimension_clone(&o->local_inset_left));
    case GENERATED_STYLE_ID_IMAGE_RENDERING:
        return style_enum(image_rendering_name(o->image_rendering));
    case GENERATED_STYLE_ID_INSET_BLOCK_START:
        return style_dimension(dimension_clone(&r->inset_block_start));
    case GENERATED_STYLE_ID_INSET_BLOCK_END:
        return style_dimension(dimension_clone(&r->inset_block_end));
    case GENERATED_STYLE_ID_INSET_INLINE_START:
        return style_dimension(dimension_clone(&r->inset_inline_start));
    case GENERATED_STYLE_ID_INSET_INLINE_END:
        return style_dimension(dimension_clone(&r->inset_inline_end));
    case GENERATED_STYLE_ID_CONTENT_VISIBILITY:
        return style_enum(content_visibility_name(r->content_visibility));
    case GENERATED_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT:
        return style_dimension(dimension_clone(&r->contain_intrinsic_height));
    case GENERATED_STYLE_ID_PRESS_CURSOR:
        return style_enum(cursor_name(c->press_cursor));
    case GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT_HIDDEN:
        return style_number(c->scroll_edge_effect_hidden);
    case GENERATED_STYLE_ID_WRITING_MODE:
        return style_enum(writing_mode_name(c->writing_mode));
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
        return style_dimension(dimension_clone(&r->padding_inline_start));
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
        return style_dimension(dimension_clone(&r->padding_inline_end));
    case GENERATED_STYLE_ID_MARGIN_INLINE_START:
        return style_dimension(dimension_clone(&r->margin_inline_start));
    case GENERATED_STYLE_ID_MARGIN_INLINE_END:
        return style_dimension(dimension_clone(&r->margin_inline_end));
    }
    UNREACHABLE("every style row has a read form");
}
