// engine/core-link/src/paint_values.rs
#include "core-link.h"

static struct paint_op_option paint_values_parse_row(const struct plan *p, struct paint_field f,
                                                     enum generated_style_id k,
                                                     const struct style_props *patch,
                                                     struct style_roles allow_roles);
static bool paint_values_dims(const struct plan *p, uint8_t role);

// paint_values.rs:19-25
struct f32_option paint_values_foreground_blur_radius(const struct filter_list *filters) {
    if (!filters->value.count)
        return (struct f32_option){true, 0.0f};
    if (filters->value.count == 1 && filters->value.at[0].kind == FILTER_FN_BLUR) {
        float radius = filters->value.at[0].blur;
        if (radius >= 0.0f && radius <= 64.0f)
            return (struct f32_option){true, radius};
    }
    return (struct f32_option){};
}

static float paint_values_clamp01(float n) {
    if (n < 0.0f)
        n = 0.0f;
    if (n > 1.0f)
        n = 1.0f;
    return n;
}

// paint_values.rs:28-40
struct linear_fill_shared_option paint_values_gradient(const struct background_image *image) {
    struct gradient_list layers = background_image_layers(image);
    if (!layers.count)
        return (struct linear_fill_shared_option){true, nullptr};
    struct linear_fill_option fill = paint_values_layer(&layers.at[layers.count - 1]);
    if (!fill.some)
        return (struct linear_fill_shared_option){};
    if (layers.count > 1) {
        struct linear_fill_list above = {};
        for (uint32_t i = layers.count - 1; i > 0; i--) {
            struct linear_fill_option layer = paint_values_layer(&layers.at[i - 1]);
            if (!layer.some)
                return (struct linear_fill_shared_option){};
            PUSH(&above, layer.value);
        }
        struct linear_fill_option below = linear_fill_below(fill.value, above);
        if (!below.some)
            return (struct linear_fill_shared_option){};
        fill = below;
    }
    return (struct linear_fill_shared_option){true, BOX(fill.value)};
}

static bool paint_values_stop_ok(const struct gradient_stop *stop) {
    bool colour = stop->color.kind == COLOR_VALUE_FIXED || stop->color.kind == COLOR_VALUE_LIGHT_DARK
                  || stop->color.kind == COLOR_VALUE_WIDE;
    return stop->unit == STOP_UNIT_PERCENT && stop->at >= 0.0f && stop->at <= 100.0f && colour;
}

static struct u32_x2_list_option paint_values_bake(const struct gradient *g, bool dark, bool has_wide,
                                                   size_t max_stops) {
    struct f32_style_color_pair_list resolved_colours = gradient_resolved(g, dark);
    struct f32_u32_pair_list resolved = {};
    EACH (pair, resolved_colours)
        PUSH(&resolved, {pair->first, pair->second.value});
    struct f32_u32_pair_list ramp = ramp_premultiplied(resolved);
    if (!has_wide && ramp.count > max_stops)
        return (struct u32_x2_list_option){};
    struct f32_list stops = {};
    EACH (stop, g->stops)
        PUSH(&stops, stop->at / 100.0f);
    return ramp_thinned(ramp, stops, max_stops);
}

// paint_values.rs:44-86
struct linear_fill_option paint_values_layer(const struct gradient *g) {
    struct f32_x2 axis = {{0.0f, 0.0f}};
    bool corner = false;
    switch (g->kind.kind) {
    case GRADIENT_KIND_LINEAR: {
        struct f32_x2_bool_pair direction = gradient_direction_axis(g->kind.linear);
        axis = direction.first;
        corner = direction.second;
        break;
    }
    case GRADIENT_KIND_RADIAL:
        break;
    default:
        return (struct linear_fill_option){};
    }
    if (g->repeating || !isfinite(axis.at[0]) || !isfinite(axis.at[1]))
        return (struct linear_fill_option){};
    for (uint32_t i = 0; i < g->stops.count; i++)
        if (!paint_values_stop_ok(&g->stops.at[i]))
            return (struct linear_fill_option){};
    const size_t max_stops = sizeof(struct scene_gradient_stop_x16) / sizeof(struct scene_gradient_stop);
    if (g->stops.count > max_stops)
        return (struct linear_fill_option){};
    bool has_wide = false;
    for (uint32_t i = 0; i < g->stops.count; i++)
        has_wide = has_wide || g->stops.at[i].color.kind == COLOR_VALUE_WIDE;
    struct u32_x2_list_option light = paint_values_bake(g, false, has_wide, max_stops);
    if (!light.some)
        return (struct linear_fill_option){};
    struct u32_x2_list_option dark = paint_values_bake(g, true, has_wide, max_stops);
    if (!dark.some)
        return (struct linear_fill_option){};
    struct u32_x2_list_x2 ramps = {{light.value, dark.value}};
    if (g->kind.kind == GRADIENT_KIND_RADIAL) {
        struct radial shape = {g->kind.radial.circle, g->kind.radial.size, g->kind.radial.at};
        return linear_fill_radial(shape, ramps);
    }
    struct u32_x2 bits = {{float_bits(axis.at[0]), float_bits(axis.at[1])}};
    return (struct linear_fill_option){true, linear_fill_linear(bits, corner, ramps)};
}

// The 1-based position of the first comma-separated name of the plan's strings that `name` matches:
// the whole piece once trimmed, or its first word when `by_word`.
static struct u32_option paint_values_position(const struct plan *p, struct slice name, bool by_word) {
    uint32_t position = 0;
    EACH (strings, p->strings) {
        struct slice_list pieces = slice_split(*strings, TEXT(","));
        EACH (piece, pieces) {
            position++;
            if (by_word) {
                struct slice_list words = slice_split_ascii_whitespace(*piece);
                if (words.count && slice_equal(words.at[0], name))
                    return (struct u32_option){true, position};
            } else if (slice_equal(slice_trim(*piece), name)) {
                return (struct u32_option){true, position};
            }
        }
    }
    return (struct u32_option){};
}

// The id of an optional timeline name: zero for none. False when the plan does not hold the name.
static bool paint_values_name_id(const struct plan *p, struct slice_option name, uint32_t *id) {
    *id = 0;
    if (!name.some)
        return true;
    struct u32_option found = paint_values_position(p, name.value, false);
    if (found.some)
        *id = found.value;
    return found.some;
}

static const struct rare_rows *paint_values_rare(const struct style_props *patch) {
    return rare_deref(&style_props_deref(patch)->rare);
}

static const struct cold_rows *paint_values_cold(const struct style_props *patch) {
    return cold_deref(&style_props_deref(patch)->cold);
}

// paint_values.rs:282-351
struct motion_timeline_option paint_values_timeline(const struct plan *p, struct bindings_row binding,
                                                    const struct plan_value *value) {
    timeline_link();
    struct style_props patch = {};
    enum generated_style_id id;
    if (!style_set_binding_style(&patch, binding, value, p, &id))
        return (struct motion_timeline_option){};
    const struct rare_rows *rare = paint_values_rare(&patch);
    struct motion_timeline timeline = {};
    switch (id) {
    case GENERATED_STYLE_ID_ANIMATION_TIMELINE: {
        const struct animation_timeline *t = &rare->animation_timeline;
        if (animation_timeline_anonymous(t).some || animation_timeline_clock(t).some)
            return (struct motion_timeline_option){};
        uint32_t consumer = 0;
        if (!paint_values_name_id(p, animation_timeline_name(t), &consumer))
            return (struct motion_timeline_option){};
        timeline = (struct motion_timeline){.kind = MOTION_TIMELINE_CONSUMER, .consumer = consumer};
        break;
    }
    case GENERATED_STYLE_ID_SCROLL_TIMELINE_NAME: {
        uint32_t source = 0;
        if (!paint_values_name_id(p, rare->scroll_timeline_name.value, &source))
            return (struct motion_timeline_option){};
        timeline = (struct motion_timeline){.kind = MOTION_TIMELINE_SOURCE, .source = source};
        break;
    }
    case GENERATED_STYLE_ID_SCROLL_TIMELINE_AXIS:
        timeline = (struct motion_timeline){.kind = MOTION_TIMELINE_HORIZONTAL,
                                            .horizontal = scroll_reads_x(rare->scroll_timeline_axis)};
        break;
    case GENERATED_STYLE_ID_DRAG_TIMELINE: {
        const struct drag_timeline *t = &rare->drag_timeline;
        uint32_t drag_id = 0;
        if (t->name.some) {
            struct u32_option found = paint_values_position(p, t->name.value, false);
            if (!found.some)
                found = paint_values_position(p, t->name.value, true);
            if (!found.some)
                return (struct motion_timeline_option){};
            drag_id = found.value;
        }
        timeline = (struct motion_timeline){.kind = MOTION_TIMELINE_DRAG,
                                            .drag = {drag_id, t->axis == STYLE_TIMELINE_AXIS_X}};
        break;
    }
    case GENERATED_STYLE_ID_TIMELINE_SCOPE: {
        const struct timeline_scope *scope = &rare->timeline_scope;
        struct u32_list ids = {};
        switch (scope->kind) {
        case TIMELINE_SCOPE_NONE:
            break;
        case TIMELINE_SCOPE_ALL:
            PUSH(&ids, 0);
            break;
        case TIMELINE_SCOPE_NAMES: {
            struct slice_list names = slice_split(scope->names, TEXT(", "));
            EACH (name, names) {
                struct u32_option key = paint_values_position(p, *name, false);
                if (!key.some)
                    return (struct motion_timeline_option){};
                PUSH(&ids, key.value);
            }
            break;
        }
        }
        timeline = (struct motion_timeline){.kind = MOTION_TIMELINE_SCOPE, .scope = ids};
        break;
    }
    case GENERATED_STYLE_ID_ANIMATION_RANGE: {
        struct range_edge_x2 ends = {{RANGE_EDGE_START, RANGE_EDGE_END}};
        struct range_edge_x2_option range = paint_values_cold(&patch)->animation_range.value;
        if (range.some)
            ends = range.value;
        uint8_t percent = 0;
        struct u32_x2 values = {};
        for (uint32_t i = 0; i < 2; i++) {
            const struct range_offset *offset = &ends.at[i].offset;
            if (offset->kind == RANGE_OFFSET_PERCENT) {
                percent |= (uint8_t)(1u << i);
                values.at[i] = float_bits(offset->percent);
            } else {
                values.at[i] = float_bits(offset->px);
            }
        }
        timeline = (struct motion_timeline){.kind = MOTION_TIMELINE_RANGE, .range = {values, percent}};
        break;
    }
    default:
        return (struct motion_timeline_option){};
    }
    return (struct motion_timeline_option){true, timeline};
}

// paint_values.rs:353-359
struct computed_declaration_option paint_values_parse_keyframe_anim(const struct plan *plan,
                                                                    enum generated_style_id id,
                                                                    const struct plan_value *value) {
    return motion_parse_keyframe_animation(plan, id == GENERATED_STYLE_ID_EXIT_ANIMATION, value);
}

static struct paint_op_option paint_values_some(struct paint_op op) {
    return (struct paint_op_option){true, op};
}

static struct u32_x2_option paint_values_pair(const struct plan *p, struct color_value colour) {
    if (colour.kind == COLOR_VALUE_ROLE)
        return style_resolve_role_pair(p, colour.role);
    return style_literal_pair(colour);
}

static struct u32_x2 paint_values_point(float x, float y) {
    return (struct u32_x2){{float_bits(x), float_bits(y)}};
}

static struct u32_option paint_values_opacity(float n) {
    if (!isfinite(n))
        return (struct u32_option){};
    return (struct u32_option){true, float_bits(paint_values_clamp01(n))};
}

// One axis of a transform origin: points, or a percentage that sets its bit in `percent`.
static struct u32_option paint_values_origin(const struct dimension *value, uint8_t bit, uint8_t *percent) {
    switch (value->kind) {
    case DIMENSION_POINTS:
        return (struct u32_option){true, float_bits(value->points)};
    case DIMENSION_PERCENT:
        *percent |= bit;
        return (struct u32_option){true, float_bits(value->percent)};
    default:
        return (struct u32_option){};
    }
}

// Whether a text names a role, a theme entry or a reference the host resolves, which leaves the value
// to the generic path. A corner's `concentric()` is not one of them.
static bool paint_values_reserved(struct paint_field f, struct slice text) {
    if (f.kind == PAINT_FIELD_CORNER && relative_concentric(text).some)
        return false;
    struct slice lower = slice_ascii_lower(slice_trim(text));
    bool named = slice_contains(lower, TEXT("-exact-")) || slice_contains(lower, TEXT("color(--"))
                 || theme_names(lower);
    return named && !roles_role(lower).some;
}

// paint_values.rs:408-555
struct paint_op_option paint_values_parse(const struct plan *p, struct bindings_row b,
                                          enum generated_style_id k, struct paint_field f,
                                          const struct plan_value *v, struct style_roles allow_roles) {
    // The vector catalogue bakes these literals, so the scene carries neither.
    // Admission limits a percentage to a gradient, and a reference to a host that draws one.
    struct slice_option text = plan_value_as_str(v);
    struct slice_option direct = bindings_row_direct_text(b, p);
    struct slice_option baked = {};
    if (direct.some && text.some && slice_equal(text.value, direct.value))
        baked = direct;
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    if (f.kind == PAINT_FIELD_VECTOR_METRIC && baked.some) {
        uint8_t i = f.vector_metric;
        if (i == 0 || i == 3 || i == 4) {
            struct slice rest = {};
            float number = 0.0f;
            if (slice_strip_suffix(slice_trim(baked.value), TEXT("%"), &rest) && slice_f32(rest, &number)
                && isfinite(number))
                return paint_values_some(paint_op_vector_metric(i, 0));
        }
    }
    // The catalogue also reads the units of a literal `stroke-dashoffset`, and names one it cannot.
    if (f.kind == PAINT_FIELD_VECTOR_METRIC && baked.some && f.vector_metric == 9)
        return paint_values_some(paint_op_vector_metric(9, 0));
#endif
    if (f.kind == PAINT_FIELD_VECTOR_METRIC) {
        struct computed_declaration_option declared = computed_parse_scalar_open(p, b, v);
        if (!declared.some || declared.value.kind != COMPUTED_DECLARATION_PAINT)
            return (struct paint_op_option){};
        return paint_values_some(declared.value.paint);
    }
    struct style_props patch = {};
    struct plan_value_option resolved = {};
    if (text.some && !style_roles_keeps_name(allow_roles, p, text.value))
        resolved = theme_paint_value(p, k, text.value);
    const struct plan_value *value = resolved.some ? &resolved.value : v;
    struct slice_option resolved_text = plan_value_as_str(value);
    if (resolved_text.some && paint_values_reserved(f, resolved_text.value))
        return (struct paint_op_option){};
    enum generated_style_id set;
    if (!style_set_binding_style(&patch, b, value, p, &set))
        return (struct paint_op_option){};
    struct relative_unit_f32_pair_option sized = relative_get(&patch.relative, k);
    if (sized.some) {
        float n = sized.value.second;
        if (f.kind != PAINT_FIELD_CORNER || !isfinite(n) || n < 0.0f)
            return (struct paint_op_option){};
        uint8_t i = f.corner;
        switch (sized.value.first.kind) {
        case RELATIVE_UNIT_EM:
            return paint_values_some(paint_op_em(i, float_bits(n)));
        case RELATIVE_UNIT_REM:
            return paint_op_rem(i, n);
        case RELATIVE_UNIT_CONCENTRIC:
            return paint_values_some(paint_op_concentric(i, float_bits(n)));
        default:
            return (struct paint_op_option){};
        }
    }
    if (!style_mask_has(patch.mask, k))
        return (struct paint_op_option){};
    const struct cold_rows *cold = paint_values_cold(&patch);
    switch (f.kind) {
    case PAINT_FIELD_TINT: {
        struct tint tint = {.kind = TINT_CURRENT};
        if (cold->tint_color.some) {
            struct color_value colour = cold->tint_color.value;
            if (colour.kind == COLOR_VALUE_ROLE && style_roles_keeps(allow_roles, p, colour.role)) {
                tint = (struct tint){.kind = TINT_ROLE, .role = (uint8_t)(colour.role + 1)};
            } else {
                struct u32_x2_option pair = {};
                if (colour.kind == COLOR_VALUE_PLATFORM && allow_roles.kind != STYLE_ROLES_SCENE) {
                    const struct platform_color *platform = roles_platform(colour.platform);
                    if (!platform)
                        return (struct paint_op_option){};
                    pair = style_literal_pair(platform->fallback);
                } else {
                    pair = paint_values_pair(p, colour);
                }
                if (!pair.some)
                    return (struct paint_op_option){};
                tint = (struct tint){.kind = TINT_PAIR, .pair = pair.value};
            }
        }
        return paint_values_some(paint_op_tint(tint));
    }
    case PAINT_FIELD_FILL:
    case PAINT_FIELD_STROKE: {
        struct row_value row = style_props_get(&patch, k);
        if (row.kind != ROW_VALUE_PAINT)
            return (struct paint_op_option){};
        const struct paint *svg = row.paint;
        struct vector_color colour = {.kind = VECTOR_COLOR_NONE};
        switch (svg->kind) {
        case PAINT_NONE:
            break;
        case PAINT_CURRENT_COLOR:
            colour.kind = VECTOR_COLOR_CURRENT;
            break;
        case PAINT_COLOR:
            if (svg->color.kind == COLOR_VALUE_ROLE && style_roles_keeps(allow_roles, p, svg->color.role)) {
                colour =
                    (struct vector_color){.kind = VECTOR_COLOR_ROLE, .role = (uint8_t)(svg->color.role + 1)};
            } else {
                struct u32_x2_option pair = paint_values_pair(p, svg->color);
                if (!pair.some)
                    return (struct paint_op_option){};
                colour = (struct vector_color){.kind = VECTOR_COLOR_PAIR, .pair = pair.value};
            }
            break;
        case PAINT_URL:
            if (!baked.some)
                return (struct paint_op_option){};
            break;
        }
        return paint_values_some(f.kind == PAINT_FIELD_FILL ? paint_op_fill(colour)
                                                            : paint_op_stroke(colour));
    }
    case PAINT_FIELD_ACCENT_COLOR: {
        struct color_value_option accent = style_props_deref(&patch)->accent_color;
        struct scope_color scope = {.kind = SCOPE_COLOR_AUTO};
        if (accent.some && accent.value.kind == COLOR_VALUE_ROLE && roles_is_tint_role(accent.value.role)) {
            scope = (struct scope_color){.kind = SCOPE_COLOR_INHERIT};
        } else if (accent.some) {
            struct u32_x2_option pair = style_literal_pair(color_value_fallback(accent.value));
            if (!pair.some)
                return (struct paint_op_option){};
            scope = (struct scope_color){.kind = SCOPE_COLOR_PAIR, .pair = pair.value};
        }
        return paint_values_some(paint_op_accent_color(scope));
    }
    case PAINT_FIELD_CARET_COLOR: {
        struct color_value_option caret = style_props_deref(&patch)->caret_color;
        struct u32_x2_option pair = {};
        if (caret.some) {
            if (caret.value.kind == COLOR_VALUE_ROLE)
                pair = style_resolve_role_pair(p, caret.value.role);
            else
                pair = style_literal_pair(color_value_fallback(caret.value));
            if (!pair.some)
                return (struct paint_op_option){};
        }
        return paint_values_some(paint_op_caret_color(pair));
    }
    case PAINT_FIELD_GLASS_TINT: {
        struct u32_x2_option pair =
            style_literal_pair(color_value_fallback(paint_values_rare(&patch)->glass_tint));
        if (!pair.some)
            return (struct paint_op_option){};
        return paint_values_some(paint_op_glass_tint(pair.value));
    }
    case PAINT_FIELD_SCROLL_EDGE_EFFECT:
        return paint_values_some(paint_op_scroll_edge_effect(cold->scroll_edge_effect));
    case PAINT_FIELD_SCROLL_EDGE_HIDDEN:
        return paint_values_some(paint_op_scroll_edge_hidden(cold->scroll_edge_effect_hidden));
    case PAINT_FIELD_CURSOR:
        return paint_values_some(paint_op_cursor((uint32_t)style_props_deref(&patch)->cursor));
    case PAINT_FIELD_TRANSLATE:
        return paint_values_some(
            paint_op_translate(paint_values_point(cold->translate.x, cold->translate.y)));
    case PAINT_FIELD_TRANSLATE_PERCENT:
        return paint_values_some(paint_op_translate_percent(
            paint_values_point(cold->translate_percent.x, cold->translate_percent.y)));
    case PAINT_FIELD_TRANSLATE_Z:
        return paint_values_some(paint_op_translate_z(float_bits(cold->translate_z)));
    case PAINT_FIELD_TRANSFORM_ORIGIN: {
        uint8_t percent = 0;
        struct u32_option x = paint_values_origin(&cold->transform_origin.x, 1, &percent);
        if (!x.some)
            return (struct paint_op_option){};
        struct u32_option y = paint_values_origin(&cold->transform_origin.y, 2, &percent);
        if (!y.some)
            return (struct paint_op_option){};
        return paint_values_some(paint_op_transform_origin((struct u32_x2){{x.value, y.value}}, percent));
    }
    case PAINT_FIELD_SCALE:
        return paint_values_some(paint_op_scale(paint_values_point(cold->scale.x, cold->scale.y)));
    case PAINT_FIELD_PRESS_OPACITY: {
        struct u32_option bits = paint_values_opacity(cold->press_opacity);
        if (!bits.some)
            return (struct paint_op_option){};
        return paint_values_some(paint_op_press_opacity(bits.value));
    }
    case PAINT_FIELD_PRESS_OPACITY_TO: {
        struct u32_option bits = paint_values_opacity(cold->press_opacity_to);
        if (!bits.some)
            return (struct paint_op_option){};
        return paint_values_some(paint_op_press_opacity_to(bits.value));
    }
    case PAINT_FIELD_PRESS_SCALE:
        if (!isfinite(cold->press_scale))
            return (struct paint_op_option){};
        return paint_values_some(paint_op_press_scale(float_bits(cold->press_scale)));
    default:
        return paint_values_parse_row(p, f, k, &patch, allow_roles);
    }
}

// A colour of a field that takes a colour: roles keep their name where the field supports roles.
static struct paint_op_option paint_values_colour_field(const struct plan *p, struct paint_field f,
                                                        struct color_value colour,
                                                        struct style_roles allow_roles) {
    bool supports_roles = f.kind == PAINT_FIELD_BACKGROUND || f.kind == PAINT_FIELD_BORDER;
    if (colour.kind == COLOR_VALUE_PLATFORM && (allow_roles.kind != STYLE_ROLES_SCENE || !supports_roles)) {
        const struct platform_color *platform = roles_platform(colour.platform);
        if (!platform)
            return (struct paint_op_option){};
        colour = platform->fallback;
    }
    if (colour.kind == COLOR_VALUE_ROLE && supports_roles && style_roles_keeps(allow_roles, p, colour.role)) {
        bool marked = allow_roles.kind != STYLE_ROLES_SCENE && paint_values_dims(p, colour.role);
        uint8_t role = (uint8_t)(colour.role + 1);
        return paint_values_some(marked ? paint_op_accent_role(f, role) : paint_op_role(f, role));
    }
    struct u32_x2 pair = {};
    if (colour.kind == COLOR_VALUE_ROLE) {
        struct u32_x2_option resolved = style_resolve_role_pair(p, colour.role);
        if (!resolved.some)
            return (struct paint_op_option){};
        if (supports_roles && paint_values_dims(p, colour.role)) {
            switch (f.kind) {
            case PAINT_FIELD_BACKGROUND:
                return paint_values_some(paint_op_accent_background(resolved.value));
            case PAINT_FIELD_BORDER:
                return paint_values_some(paint_op_accent_border(f.border, resolved.value));
            default:
                return (struct paint_op_option){};
            }
        }
        pair = resolved.value;
    } else {
        struct u32_x2_option literal = style_literal_pair(colour);
        if (!literal.some)
            return (struct paint_op_option){};
        pair = literal.value;
    }
    switch (f.kind) {
    case PAINT_FIELD_BACKGROUND:
        return paint_values_some(paint_op_background(pair));
    case PAINT_FIELD_PRESS_BACKGROUND_COLOR:
        return paint_values_some(paint_op_press_background_color(pair));
    case PAINT_FIELD_BORDER:
        return paint_values_some(paint_op_border(f.border, pair));
    default:
        return (struct paint_op_option){};
    }
}

// paint_values.rs:557-638
static struct paint_op_option paint_values_parse_row(const struct plan *p, struct paint_field f,
                                                     enum generated_style_id k,
                                                     const struct style_props *patch,
                                                     struct style_roles allow_roles) {
    struct row_value row = style_props_get(patch, k);
    const struct ordinary_rows *ordinary = style_props_deref(patch);
    const struct cold_rows *cold = paint_values_cold(patch);
#if !EXACT_CORE_PRODUCT || EXACT_POPOVER_SIDE || EXACT_CORE_DYNAMIC
    if (f.kind == PAINT_FIELD_POSITION_AREA && row.kind == ROW_VALUE_ENUM) {
        struct slice_list words = slice_split_ascii_whitespace(row.enum_);
        if (!words.count)
            return (struct paint_op_option){};
        struct u32_option side = paint_popover_side(words.at[0]);
        if (!side.some)
            return (struct paint_op_option){};
        return paint_values_some(paint_op_popover_side(side.value));
    }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
    if (f.kind == PAINT_FIELD_FONT_SMOOTHING && row.kind == ROW_VALUE_ENUM)
        return paint_values_some(paint_op_font_smoothing((uint32_t)ordinary->font_smoothing + 1));
#endif
    if (f.kind == PAINT_FIELD_PRESS_HAPTIC && row.kind == ROW_VALUE_ENUM && slice_is(row.enum_, "none"))
        return paint_values_some(paint_op_press_haptic(0));
    if (f.kind == PAINT_FIELD_PRESS_HAPTIC && row.kind == ROW_VALUE_ENUM) {
        for (uint32_t i = 0; i < HAPTIC_KINDS.count; i++)
            if (slice_equal(HAPTIC_KINDS.at[i], row.enum_))
                return paint_values_some(paint_op_press_haptic(i + 1));
        return (struct paint_op_option){};
    }
    if (f.kind == PAINT_FIELD_Z_INDEX)
        return paint_values_some(paint_op_z_index(cold->z_index));
    if (f.kind == PAINT_FIELD_OPACITY)
        return paint_values_some(paint_op_opacity(float_bits(paint_values_clamp01(ordinary->opacity))));
    if (f.kind == PAINT_FIELD_SYMBOL_RENDERING && row.kind == ROW_VALUE_ENUM)
        return paint_values_some(paint_op_symbol_rendering((uint32_t)ordinary->symbol_rendering));
    if (f.kind == PAINT_FIELD_OBJECT_FIT && row.kind == ROW_VALUE_ENUM)
        return paint_values_some(paint_op_fit((uint32_t)cold->object_fit + 1));
    if (f.kind == PAINT_FIELD_CORNER && row.kind == ROW_VALUE_DIMENSION) {
        const struct dimension *d = &row.dimension;
        uint8_t i = f.corner;
        if (d->kind == DIMENSION_POINTS && isfinite(d->points) && d->points >= 0.0f)
            return paint_values_some(paint_op_points(i, float_bits(d->points)));
        if (d->kind == DIMENSION_PERCENT && isfinite(d->percent) && d->percent >= 0.0f)
            return paint_values_some(paint_op_percent(i, float_bits(d->percent)));
        return (struct paint_op_option){};
    }
    if (f.kind == PAINT_FIELD_BORDER && row.kind == ROW_VALUE_ENUM && slice_is(row.enum_, "currentcolor"))
        return paint_values_some(paint_op_border_current(f.border));
    if (row.kind == ROW_VALUE_COLOR_VALUE)
        return paint_values_colour_field(p, f, row.color_value, allow_roles);
    return (struct paint_op_option){};
}

// paint_values.rs:641-646
// Whether UIKit draws a role in the tint and a presentation of the plan can dim it.
static bool paint_values_dims(const struct plan *p, uint8_t role) {
    return roles_follows_accent(role, false)
           && (queries_dialog_commands_required(p) || queries_needs_dialogs(p) || queries_route_sheets(p));
}
