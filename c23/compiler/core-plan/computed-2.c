// engine/core-plan/src/computed.rs
#include "core-plan.h"

static struct value_style_value_option computed_literal_colour(const struct plan *p, struct slice raw);
bool computed_css_wide(struct slice raw, struct slice_list also);
static struct computed_declaration_option computed_parse_shadows_open(
    struct slice raw, bool text, struct value_style_value_option (*read)(void *context, struct slice),
    void *context);
static struct computed_declaration_option computed_parse_scalar(
    const struct plan *p, struct bindings_row b, const struct plan_value *value,
    struct value_style_value_option (*parse_colour)(struct slice));

// The values a scalar declaration reads: the plan, the binding, its value as text (trimmed, and
// trimmed as CSS trims it) and the colour reader of the product.
struct scalar_input {
    const struct plan *p;
    struct bindings_row b;
    const struct plan_value *value;
    struct slice_option text;
    struct slice_option css;
    struct value_style_value_option (*parse_colour)(struct slice);
};

static struct computed_declaration_option some_declaration(struct computed_declaration declaration);
static struct computed_declaration_option some_set(struct value_style_value value);
static struct computed_declaration_option some_clear(void);
static struct computed_declaration_option some_paint(struct paint_op op);
static bool shadow_is_comma(void *context, uint32_t c);
static bool shadow_is_space(void *context, uint32_t c);
static bool computed_accept_value(void *context, struct plan_value value);
static struct value_style_value_option scalar_srgb(struct scalar_input *in, struct slice s);
static struct value_style_value_option scalar_shade(void *context, struct slice s);
static struct u32_x2_option scalar_rgb(struct scalar_input *in, struct slice s);
static struct u32_x2_option scalar_pair(struct scalar_input *in, struct slice s);
static struct f32_option scalar_number(struct scalar_input *in, struct slice_option s);
static struct u32_option scalar_opacity(struct scalar_input *in);
static struct vector_color_option scalar_vector(struct scalar_input *in, struct slice raw, bool current);
static void scalar_colour_field(struct scalar_input *in, struct paint_field field,
                                struct computed_declaration_option *out);
static bool scalar_paint_field(struct scalar_input *in, struct paint_field field,
                               struct computed_declaration_option *out);
static float clamp_float(float n, float low, float high);
static struct u32_x2 f32_x2_bits(struct f32_x2 v);

// computed.rs:629-635
struct computed_declaration_option computed_parse_scalar_open_with(const struct plan *p,
                                                                   struct bindings_row b,
                                                                   const struct plan_value *value) {
    return computed_parse_scalar(p, b, value, computed_open_colour);
}

// computed.rs:637-640
static struct value_style_value_option computed_literal_colour(const struct plan *p, struct slice raw) {
    struct slice_option named = theme_colour(p, raw);
    struct slice resolved = named.some ? named.value : raw;
    return literal_value_in(STYLE_PROP_ID_COLOR,
                            (struct literal_literal){.kind = LITERAL_LITERAL_STR, .str = resolved}, NULL);
}

// computed.rs:642-648
struct u32_x2_option computed_colour_pair(struct value_style_value colour) {
    if (colour.kind == VALUE_STYLE_VALUE_COLOR)
        return (struct u32_x2_option){true, {.at = {colour.color, colour.color}}};
    if (colour.kind == VALUE_STYLE_VALUE_COLOR_PAIR)
        return (struct u32_x2_option){true, colour.color_pair};
    return (struct u32_x2_option){};
}

// computed.rs:651-657
// An empty value or a CSS-wide keyword that resets the property, or one of `also`.
bool computed_css_wide(struct slice raw, struct slice_list also) {
    if (!raw.length || slice_is_ignore_case(raw, "unset") || slice_is_ignore_case(raw, "inherit"))
        return true;
    EACH (kw, also) {
        if (slice_equal_ignore_case(raw, *kw))
            return true;
    }
    return false;
}

// computed.rs:660-662
bool computed_inherits_family(struct bindings_row b, struct slice raw) {
    return b.written && computed_css_wide(slice_trim(raw), (struct slice_list){});
}

// computed.rs:665-675
struct slice_list computed_split_top(struct slice raw, bool (*sep)(void *context, uint32_t), void *context) {
    struct slice_list out = {};
    uint32_t depth = 0, start = 0;
    for (uint32_t i = 0; i < raw.length;) {
        uint32_t at = i, c = next_code_point(raw, &i);
        if (c == '(')
            depth++;
        else if (c == ')')
            depth = depth ? depth - 1 : 0;
        else if (depth == 0 && sep(context, c)) {
            PUSH(&out, slice_range(raw, start, at));
            start = i;
        }
    }
    PUSH(&out, slice_from(raw, start));
    return out;
}

// computed.rs:678-738
// A glyph shadow can use the current ink and has neither spread nor an inset.
static struct computed_declaration_option computed_parse_shadows_open(
    struct slice raw, bool text, struct value_style_value_option (*read)(void *context, struct slice),
    void *context) {
    if (computed_css_wide(raw, LIST_OF(struct slice_list, TEXT("none"))))
        return some_declaration((struct computed_declaration){.kind = COMPUTED_DECLARATION_EMPTY_SHADOW});
    struct core_plan_shadows_shadow_layer_list layers = {};
    struct slice_list parts = computed_split_top(raw, shadow_is_comma, NULL);
    EACH (part, parts) {
        bool inset = false, closed = false;
        float lengths[4] = {};
        uint32_t n = 0;
        struct shadow_colour_option colour = {};
        struct slice_list tokens = computed_split_top(*part, shadow_is_space, NULL);
        EACH (token, tokens) {
            if (!token->length)
                continue;
            struct f32_option px = computed_parse_pixel_length_open(*token);
            if (px.some) {
                if (closed || n >= 4)
                    return (struct computed_declaration_option){};
                lengths[n++] = px.value;
                continue;
            }
            closed = n != 0;
            if (!text && slice_is_ignore_case(*token, "inset") && !inset) {
                inset = true;
            } else if (text && !colour.some && slice_is_ignore_case(*token, "currentcolor")) {
                colour = (struct shadow_colour_option){true, {.kind = SHADOW_COLOUR_CURRENT}};
            } else if (!colour.some) {
                struct value_style_value_option read_colour = read(context, *token);
                if (!read_colour.some)
                    return (struct computed_declaration_option){};
                if (read_colour.value.kind == VALUE_STYLE_VALUE_COLOR)
                    colour = (struct shadow_colour_option){
                        true, {.kind = SHADOW_COLOUR_FIXED, .fixed = read_colour.value.color}};
                else if (read_colour.value.kind == VALUE_STYLE_VALUE_COLOR_PAIR)
                    colour = (struct shadow_colour_option){
                        true, {.kind = SHADOW_COLOUR_PAIR, .pair = read_colour.value.color_pair}};
                else
                    return (struct computed_declaration_option){};
            } else {
                return (struct computed_declaration_option){};
            }
        }
        if (n < 2 || lengths[2] < 0.f || layers.count == 8)
            return (struct computed_declaration_option){};
        if (text) {
            if (n > 3 || layers.count)
                return (struct computed_declaration_option){};
            lengths[2] *= 0.5f;
            if (!colour.some)
                colour = (struct shadow_colour_option){true, {.kind = SHADOW_COLOUR_CURRENT}};
        }
        if (!colour.some)
            return (struct computed_declaration_option){};
        struct core_plan_shadows_shadow_layer layer = {
            .colour = colour.value,
            .geometry = {.at = {float_bits(lengths[0]), float_bits(lengths[1]), float_bits(lengths[2]),
                                float_bits(lengths[3])}},
            .inset = inset,
            .drop = text,
        };
        PUSH(&layers, layer);
    }
    struct shadow_list shadows = text ? shadow_list_text(layers) : shadow_list_new(layers);
    return some_declaration(
        (struct computed_declaration){.kind = COMPUTED_DECLARATION_SHADOWS, .shadows = shadows});
}

// computed.rs:740-970
static struct computed_declaration_option computed_parse_scalar(
    const struct plan *p, struct bindings_row b, const struct plan_value *value,
    struct value_style_value_option (*parse_colour)(struct slice)) {
    struct scalar_input in = {.p = p, .b = b, .value = value, .parse_colour = parse_colour};
    struct slice_option raw = plan_value_as_str(value);
    if (raw.some) {
        in.text = (struct slice_option){true, slice_trim(raw.value)};
        in.css = (struct slice_option){true, computed_legacy_trim(raw.value)};
    }
    struct generated_style_id_option id = generated_style_id_from_bit(b.id);
    if (id.some) {
        if (id.value == GENERATED_STYLE_ID_PLACEHOLDER_COLOR) {
            if (!in.text.some)
                return (struct computed_declaration_option){};
            if (computed_css_wide(in.text.value, (struct slice_list){}))
                return some_clear();
            struct u32_x2_option pair = scalar_pair(&in, in.text.value);
            if (!pair.some)
                return (struct computed_declaration_option){};
            return some_declaration((struct computed_declaration){
                .kind = COMPUTED_DECLARATION_PLACEHOLDER_COLOUR, .placeholder_colour = pair.value});
        }
        struct paint_field_option field = paint_field_field(generated_style_id_name(id.value));
        if (field.some) {
            struct computed_declaration_option out = {};
            if (scalar_paint_field(&in, field.value, &out))
                return out;
        }
    }
    struct support_lower_option lower = columns_rule_of(b, NULL);
    if (!lower.some)
        return (struct computed_declaration_option){};
    struct style_prop_id_option style = support_lower_style(lower.value);
    if (!style.some)
        return (struct computed_declaration_option){};
    struct style_prop_id property = style.value;
    // The selected line-height reader distinguishes numeric factors from unitless text.
    if (style_prop_id_equal(property, STYLE_PROP_ID_LINE_HEIGHT) || !computed_open_style_supported(property))
        return (struct computed_declaration_option){};

    struct slice number_text = {};
    bool percentage = in.css.some && slice_strip_suffix(in.css.value, TEXT("%"), &number_text)
                      && !code_binding_closed_values(p, b, computed_accept_value, NULL);
    if (percentage) {
        struct generated_style_id_option style_id = generated_style_id_from_bit(b.id);
        if (!style_id.some)
            return (struct computed_declaration_option){};
        if (generated_style_id_codec(style_id.value) != STYLE_CODEC_DIMENSION
            || generated_style_id_refuses_percent(style_id.value))
            return (struct computed_declaration_option){};
        struct f64_option percent = num_css_f64(number_text);
        if (!percent.some)
            return (struct computed_declaration_option){};
        bool signed_offset = style_prop_id_margin_side(property).some || style_prop_id_offset(property);
        if (percent.value < 0. && !signed_offset)
            return (struct computed_declaration_option){};
        double points = vocab_f64_round(percent.value * 100.);
        if (!(points >= -2147483648.0 && points <= 2147483647.0))
            return (struct computed_declaration_option){};
        return some_set(
            (struct value_style_value){.kind = VALUE_STYLE_VALUE_PERCENT, .percent = (int32_t)points});
    }
    if (style_prop_id_equal(property, STYLE_PROP_ID_COLOR)) {
        if (!in.text.some)
            return (struct computed_declaration_option){};
        if (computed_css_wide(in.text.value, LIST_OF(struct slice_list, TEXT("currentcolor"))))
            return some_clear();
        struct value_style_value_option colour = scalar_srgb(&in, in.text.value);
        if (!colour.some)
            return (struct computed_declaration_option){};
        return some_set(colour.value);
    }
    if (style_prop_id_equal(property, STYLE_PROP_ID_FONT_FAMILY)) {
        struct u16_option index = {};
        struct f64_option n = plan_value_as_number(value);
        if (n.some) {
            if (n.value >= 0. && n.value < p->stacks.count && vocab_f64_fract_is_zero(n.value))
                index = (struct u16_option){true, (uint16_t)n.value};
        } else {
            struct slice_option family_text = plan_value_as_str(value);
            if (!family_text.some)
                return (struct computed_declaration_option){};
            if (computed_inherits_family(b, family_text.value))
                return some_set((struct value_style_value){.kind = VALUE_STYLE_VALUE_AUTO});
            if (computed_css_wide(
                    slice_trim(family_text.value),
                    LIST_OF(struct slice_list, TEXT("initial"), TEXT("revert"), TEXT("revert-layer"))))
                return some_clear();
            index = theme_family(p, family_text.value);
            if (!index.some)
                index = theme_font_family_stack(p, family_text.value);
        }
        if (index.some)
            return some_set(
                (struct value_style_value){.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = index.value});
    }
    struct value_style_value_option baked = baked_scalar(property, value, NULL);
    if (!baked.some)
        return (struct computed_declaration_option){};
    return some_set(baked.value);
}

static struct computed_declaration_option some_declaration(struct computed_declaration declaration) {
    return (struct computed_declaration_option){true, declaration};
}

static struct computed_declaration_option some_set(struct value_style_value value) {
    return some_declaration((struct computed_declaration){.kind = COMPUTED_DECLARATION_SET, .set = value});
}

static struct computed_declaration_option some_clear(void) {
    return some_declaration((struct computed_declaration){.kind = COMPUTED_DECLARATION_CLEAR});
}

static struct computed_declaration_option some_paint(struct paint_op op) {
    return some_declaration((struct computed_declaration){.kind = COMPUTED_DECLARATION_PAINT, .paint = op});
}

static bool shadow_is_comma(void *context, uint32_t c) {
    (void)context;
    return c == ',';
}

static bool shadow_is_space(void *context, uint32_t c) {
    (void)context;
    return is_ascii_space(c);
}

static bool computed_accept_value(void *context, struct plan_value value) {
    (void)context;
    (void)value;
    return true;
}

static float clamp_float(float n, float low, float high) {
    return n < low ? low : n > high ? high : n;
}

static struct u32_x2 f32_x2_bits(struct f32_x2 v) {
    return (struct u32_x2){.at = {float_bits(v.at[0]), float_bits(v.at[1])}};
}

// The sRGB reading of a colour: `parse_colour?` of the theme's value of the name, or the name.
static struct value_style_value_option scalar_srgb(struct scalar_input *in, struct slice s) {
    if (!in->parse_colour)
        return (struct value_style_value_option){};
    struct slice_option named = theme_colour(in->p, s);
    return in->parse_colour(named.some ? named.value : s);
}

// A choice the generator took for closed can reach a reader linked without sRGB.
static struct value_style_value_option scalar_shade(void *context, struct slice s) {
    struct scalar_input *in = context;
    struct value_style_value_option colour = scalar_srgb(in, s);
    if (colour.some)
        return colour;
    return computed_literal_colour(in->p, s);
}

static struct u32_x2_option scalar_rgb(struct scalar_input *in, struct slice s) {
    struct value_style_value_option colour = scalar_srgb(in, s);
    if (!colour.some)
        return (struct u32_x2_option){};
    return computed_colour_pair(colour.value);
}

static struct u32_x2_option scalar_pair(struct scalar_input *in, struct slice s) {
    struct value_style_value_option colour = computed_literal_colour(in->p, s);
    if (!colour.some)
        return (struct u32_x2_option){};
    return computed_colour_pair(colour.value);
}

// A number value, or the text parsed as one; never infinite or NaN.
static struct f32_option scalar_number(struct scalar_input *in, struct slice_option s) {
    float n;
    if (in->value->kind == PLAN_VALUE_NUMBER)
        n = (float)in->value->number;
    else if (!s.some || !slice_f32(s.value, &n))
        return (struct f32_option){};
    if (!isfinite(n))
        return (struct f32_option){};
    return (struct f32_option){true, n};
}

static struct u32_option scalar_opacity(struct scalar_input *in) {
    struct f32_option n = scalar_number(in, in->text);
    if (!n.some)
        return (struct u32_option){};
    return (struct u32_option){true, float_bits(clamp_float(n.value, 0.f, 1.f))};
}

// A vector colour of a fill or a stroke: `currentcolor`, `none`, or a colour pair.
static struct vector_color_option scalar_vector(struct scalar_input *in, struct slice raw, bool current) {
    if (current)
        return (struct vector_color_option){true, {.kind = VECTOR_COLOR_CURRENT}};
    if (slice_is_ignore_case(raw, "none"))
        return (struct vector_color_option){true, {.kind = VECTOR_COLOR_NONE}};
    // An open background must not change which SVG colours AppKit accepts.
#if !EXACT_CORE_PRODUCT || (EXACT_ANDROID_CANVAS && EXACT_VECTORS)
    struct u32_x2_option pair = in->parse_colour ? scalar_rgb(in, raw) : scalar_pair(in, raw);
#else
    struct u32_x2_option pair = scalar_pair(in, raw);
#endif
    if (!pair.some)
        return (struct vector_color_option){};
    return (struct vector_color_option){true, {.kind = VECTOR_COLOR_PAIR, .pair = pair.value}};
}

// The colour fields: a background, a border, a tint and the like. Leaves `out` none on a refusal.
static void scalar_colour_field(struct scalar_input *in, struct paint_field field,
                                struct computed_declaration_option *out) {
    if (!in->text.some)
        return;
    struct slice raw = in->text.value;
    if (computed_css_wide(raw, (struct slice_list){})) {
#if EXACT_IOS || EXACT_NO_SCENE_COLOURS
        if (field.kind == PAINT_FIELD_BORDER) {
            *out = some_paint(paint_op_border(field.border, (struct u32_x2){}));
            return;
        }
#endif
        *out = some_clear();
        return;
    }
    bool current = slice_is_ignore_case(raw, "currentcolor");
    bool automatic = slice_is_ignore_case(raw, "auto");
    switch (field.kind) {
    case PAINT_FIELD_BACKGROUND: {
        struct u32_x2_option c = scalar_rgb(in, raw);
        if (c.some)
            *out = some_paint(paint_op_background(c.value));
        return;
    }
    case PAINT_FIELD_PRESS_BACKGROUND_COLOR: {
        struct u32_x2_option c = scalar_rgb(in, raw);
        if (c.some)
            *out = some_paint(paint_op_press_background_color(c.value));
        return;
    }
    case PAINT_FIELD_BORDER: {
        struct u32_x2_option c = scalar_rgb(in, raw);
        if (c.some)
            *out = some_paint(paint_op_border(field.border, c.value));
        return;
    }
    case PAINT_FIELD_ACCENT_COLOR: {
        if (automatic) {
            *out = some_paint(paint_op_accent_color((struct scope_color){.kind = SCOPE_COLOR_AUTO}));
            return;
        }
        struct u32_x2_option c = scalar_pair(in, raw);
        if (c.some)
            *out = some_paint(
                paint_op_accent_color((struct scope_color){.kind = SCOPE_COLOR_PAIR, .pair = c.value}));
        return;
    }
    case PAINT_FIELD_GLASS_TINT: {
        struct u32_x2_option c = scalar_rgb(in, raw);
        if (!c.some)
            c = scalar_pair(in, raw);
        if (c.some)
            *out = some_paint(paint_op_glass_tint(c.value));
        return;
    }
    case PAINT_FIELD_TINT: {
        if (current) {
            *out = some_paint(paint_op_tint((struct tint){.kind = TINT_CURRENT}));
            return;
        }
        struct u32_x2_option c = scalar_pair(in, raw);
        if (c.some)
            *out = some_paint(paint_op_tint((struct tint){.kind = TINT_PAIR, .pair = c.value}));
        return;
    }
    case PAINT_FIELD_CARET_COLOR: {
        if (automatic) {
            *out = some_paint(paint_op_caret_color((struct u32_x2_option){}));
            return;
        }
        struct u32_x2_option c = scalar_rgb(in, raw);
        if (c.some)
            *out = some_paint(paint_op_caret_color((struct u32_x2_option){true, c.value}));
        return;
    }
    case PAINT_FIELD_FILL: {
        struct vector_color_option v = scalar_vector(in, raw, current);
        if (v.some)
            *out = some_paint(paint_op_fill(v.value));
        return;
    }
    case PAINT_FIELD_STROKE: {
        struct vector_color_option v = scalar_vector(in, raw, current);
        if (v.some)
            *out = some_paint(paint_op_stroke(v.value));
        return;
    }
    default:
        UNREACHABLE("computed_parse_scalar: colour field");
    }
}

// The paint fields of a scalar declaration. Returns false for a field that this function does not
// read, so that the caller goes on with the property. Otherwise `out` holds the result.
static bool scalar_paint_field(struct scalar_input *in, struct paint_field field,
                               struct computed_declaration_option *out) {
    *out = (struct computed_declaration_option){};
    switch (field.kind) {
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    case PAINT_FIELD_VECTOR_METRIC: {
        struct slice_option t = in->text;
        struct slice rest;
        if (t.some && slice_strip_suffix(t.value, TEXT("px"), &rest))
            t.value = rest;
        struct f32_option n = scalar_number(in, t);
        if (!n.some)
            return true;
        float v = n.value;
        if (field.vector_metric == 0 || field.vector_metric == 1)
            v = fmaxf(v, 0.f);
        else if (field.vector_metric == 2)
            v = clamp_float(v, 0.f, 1.f);
        *out = some_paint(paint_op_vector_metric(field.vector_metric, float_bits(v)));
        return true;
    }
    case PAINT_FIELD_STROKE_DASHARRAY: {
        struct slice_option list = {};
        if (in->value->kind == PLAN_VALUE_NUMBER) {
            struct builder number_builder = {};
            shortest_put(&number_builder, (struct shortest){in->value->number});
            list = computed_dashes(built(&number_builder));
        } else {
            struct slice_option t = plan_value_as_str(in->value);
            if (!t.some)
                return true;
            list = computed_dashes(t.value);
        }
        if (list.some)
            *out = some_declaration(
                (struct computed_declaration){.kind = COMPUTED_DECLARATION_DASHES, .dashes = list.value});
        else
            *out = some_clear();
        return true;
    }
#endif
    case PAINT_FIELD_Z_INDEX: {
        struct i32_option index = {};
        bool number = in->value->kind == PLAN_VALUE_NUMBER;
        double n = number ? in->value->number : 0.;
        if (number && n >= -2147483648.0 && n <= 2147483647.0 && vocab_f64_fract_is_zero(n)) {
            index = (struct i32_option){true, (int32_t)n};
        } else {
            if (!in->text.some)
                return true;
            if (!slice_is_ignore_case(in->text.value, "auto")) {
                int32_t parsed;
                if (!slice_i32(in->text.value, &parsed))
                    return true;
                index = (struct i32_option){true, parsed};
            }
        }
        *out = some_paint(paint_op_z_index(index));
        return true;
    }
    case PAINT_FIELD_CORNER: {
        uint8_t i = field.corner;
        struct slice_option rem =
            in->css.some ? computed_strip_unit(in->css.value, TEXT("rem")) : (struct slice_option){};
        if (rem.some) {
            struct f64_option length = num_css_f64(rem.value);
            if (!length.some)
                return true;
            struct paint_op_option op = paint_op_rem(i, (float)length.value);
            if (op.some)
                *out = some_paint(op.value);
            return true;
        }
        struct slice_option t = {};
        struct slice rest;
        if (in->text.some && slice_strip_suffix(in->text.value, TEXT("px"), &rest))
            t = (struct slice_option){true, rest};
        struct f32_option n = scalar_number(in, t);
        if (n.some && n.value >= 0.f)
            *out = some_paint(paint_op_points(i, float_bits(n.value)));
        return true;
    }
    case PAINT_FIELD_OPACITY: {
        struct u32_option o = scalar_opacity(in);
        if (o.some)
            *out = some_paint(paint_op_opacity(o.value));
        return true;
    }
    case PAINT_FIELD_PRESS_OPACITY: {
        struct u32_option o = scalar_opacity(in);
        if (o.some)
            *out = some_paint(paint_op_press_opacity(o.value));
        return true;
    }
    case PAINT_FIELD_PRESS_OPACITY_TO: {
        struct u32_option o = scalar_opacity(in);
        if (o.some)
            *out = some_paint(paint_op_press_opacity_to(o.value));
        return true;
    }
    case PAINT_FIELD_SCALE: {
        struct f32_x2 pair = {};
        if (in->value->kind == PLAN_VALUE_NUMBER) {
            struct f32_option n = scalar_number(in, (struct slice_option){});
            if (!n.some)
                return true;
            pair = (struct f32_x2){.at = {n.value, n.value}};
        } else {
            if (!in->text.some)
                return true;
            struct f32_x2_option parsed = scale_parse(in->text.value);
            if (!parsed.some)
                return true;
            pair = parsed.value;
        }
        *out = some_paint(paint_op_scale(f32_x2_bits(pair)));
        return true;
    }
    case PAINT_FIELD_PRESS_SCALE: {
        struct f32_option n = scalar_number(in, in->text);
        if (n.some)
            *out = some_paint(paint_op_press_scale(float_bits(n.value)));
        return true;
    }
    case PAINT_FIELD_TRANSLATE:
    case PAINT_FIELD_TRANSLATE_PERCENT:
    case PAINT_FIELD_TRANSLATE_Z: {
        if (!in->css.some)
            return true;
        struct slice raw = in->css.value;
        if (slice_is_ignore_case(raw, "none")) {
            *out = some_clear();
            return true;
        }
        struct f32_x2_f32_x2_f32_triple_option parts = computed_parse_translate_parts_open(raw);
        if (!parts.some)
            return true;
        if (field.kind == PAINT_FIELD_TRANSLATE)
            *out = some_paint(paint_op_translate(f32_x2_bits(parts.value.first)));
        else if (field.kind == PAINT_FIELD_TRANSLATE_PERCENT)
            *out = some_paint(paint_op_translate_percent(f32_x2_bits(parts.value.second)));
        else
            *out = some_paint(paint_op_translate_z(float_bits(parts.value.third)));
        return true;
    }
    case PAINT_FIELD_SHADOWS: {
        if (!in->text.some)
            return true;
        *out = computed_parse_shadows_open(
            in->text.value, bindings_row_is_style(in->b, GENERATED_STYLE_ID_TEXT_SHADOW), scalar_shade, in);
        return true;
    }
    case PAINT_FIELD_COLOR_SCHEME: {
        if (!in->text.some)
            return true;
        struct slice raw = in->text.value;
        if (computed_css_wide(raw, LIST_OF(struct slice_list, TEXT("normal")))) {
            *out = some_clear();
            return true;
        }
        EACH (scheme, COLOR_SCHEME_ALL) {
            if (slice_equal_ignore_case(raw, color_scheme_name(*scheme))) {
                *out = some_paint(paint_op_color_scheme(*scheme));
                return true;
            }
        }
        return true;
    }
#if !EXACT_CORE_PRODUCT || EXACT_HOST_APPKIT
    case PAINT_FIELD_CURSOR: {
        if (!in->text.some)
            return true;
        struct slice raw = in->text.value;
        if (computed_css_wide(raw, LIST_OF(struct slice_list, TEXT("initial")))) {
            *out = some_clear();
            return true;
        }
        EACH (cursor, CURSOR_ALL) {
            if (slice_equal_ignore_case(raw, cursor_name(*cursor))) {
                *out = some_paint(paint_op_cursor(*cursor));
                return true;
            }
        }
        return true;
    }
#endif
    case PAINT_FIELD_SCROLL_EDGE_EFFECT:
    case PAINT_FIELD_SCROLL_EDGE_HIDDEN: {
        if (!in->text.some)
            return true;
        struct slice raw = in->text.value;
        if (!raw.length || slice_is_ignore_case(raw, "unset")) {
            *out = some_clear();
            return true;
        }
        if (field.kind == PAINT_FIELD_SCROLL_EDGE_HIDDEN) {
            struct u8_option edges = safe_area_edges_bits(raw);
            if (edges.some)
                *out = some_paint(paint_op_scroll_edge_hidden(edges.value));
        } else {
            struct u16_option effect = scroll_edge_effect_parse_style(raw);
            if (effect.some)
                *out = some_paint(paint_op_scroll_edge_effect(effect.value));
        }
        return true;
    }
    case PAINT_FIELD_BACKGROUND:
    case PAINT_FIELD_PRESS_BACKGROUND_COLOR:
    case PAINT_FIELD_BORDER:
    case PAINT_FIELD_ACCENT_COLOR:
    case PAINT_FIELD_GLASS_TINT:
    case PAINT_FIELD_TINT:
    case PAINT_FIELD_CARET_COLOR:
    case PAINT_FIELD_FILL:
    case PAINT_FIELD_STROKE:
        scalar_colour_field(in, field, out);
        return true;
    default:
        return false;
    }
}
