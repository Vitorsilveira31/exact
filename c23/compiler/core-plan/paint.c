// engine/core-plan/src/paint.rs
#include "core-plan.h"

static struct f32_option paint_optional_float(uint32_t bits);
static struct f32_x2_option paint_optional_pair(struct u32_x2 p);

// A pair of corners or sides with one length.
static struct f32_x2 paint_same_pair(float length) {
    return (struct f32_x2){{length, length}};
}

// paint.rs:483: a percentage of a box side, at most the largest finite f32.
static float paint_percent_of(float size, uint32_t bits) {
    double value = (double)size * (double)bits_float(bits) / 100.0;
    return (float)fmin(value, (double)FLT_MAX);
}

// Codes 1 through 4 are the physical sides on a Dialog row. Keep the
// inline sides distinct until the containing block has a direction.
// paint.rs:17-28
struct u32_option paint_popover_side(struct slice word) {
    if (slice_in(word, "top", "block-start"))
        return (struct u32_option){true, 1};
    if (slice_in(word, "bottom", "block-end"))
        return (struct u32_option){true, 2};
    if (slice_is(word, "left"))
        return (struct u32_option){true, 3};
    if (slice_is(word, "right"))
        return (struct u32_option){true, 4};
    if (slice_is(word, "inline-start"))
        return (struct u32_option){true, 5};
    if (slice_is(word, "inline-end"))
        return (struct u32_option){true, 6};
    if (slice_in(word, "center", "none"))
        return (struct u32_option){true, 0};
    return (struct u32_option){};
}

// paint.rs:30-35
uint32_t paint_physical_side(uint32_t side, bool rtl) {
    if (side != 5 && side != 6)
        return side;
    return 3 + ((side == 6) != rtl);
}

// paint.rs:37-39
struct paint_field_option paint_field(struct slice name) {
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    return paint_field_field(name);
#else
    // Without vector metrics, these style names are not fields.
    if (slice_in(name, "r", "stroke_width", "stroke_opacity", "cx", "cy", "x", "y", "rx", "ry",
                 "stroke_dashoffset", "stroke_dasharray"))
        return (struct paint_field_option){};
    return paint_field_field(name);
#endif
}

// paint.rs:66-70
bool paint_rotates(struct bindings_row b) {
    return b.kind == BINDING_KIND_STYLE
           && (b.id == GENERATED_STYLE_ID_ROTATE || b.id == GENERATED_STYLE_ID_ROTATE_AXIS);
}

// paint.rs:72-75
struct f32_option paint_degrees(double n) {
    float angle = (float)n;
    return isfinite(angle) ? (struct f32_option){true, angle} : (struct f32_option){};
}

// paint.rs:77-82
struct f32_x3_f32_pair_option paint_rotation(const struct plan_value *value) {
    if (value->kind == PLAN_VALUE_NUMBER) {
        struct f32_option angle = paint_degrees(value->number);
        if (!angle.some)
            return (struct f32_x3_f32_pair_option){};
        return (struct f32_x3_f32_pair_option){true, {IDENTITY_ROTATION.first, angle.value}};
    }
    if (value->kind != PLAN_VALUE_STR)
        return (struct f32_x3_f32_pair_option){};
    return rotation_parse(value->str);
}

// paint.rs:248-257
struct u32_u32_x3_list_pair paint_inputs_symbol(const struct paint_inputs *self, uint32_t kind) {
    if (kind != 2)
        return (struct u32_u32_x3_list_pair){};
    struct u32_x3_list palette = {};
    if (self->symbol_rendering == SYMBOL_RENDERING_PALETTE && self->symbol_palette.some)
        palette = self->symbol_palette.value;
    return (struct u32_u32_x3_list_pair){self->symbol_rendering, palette};
}

// paint.rs:277-279
bool paint_op_equal(const struct paint_op *self, const struct paint_op *other) {
    return paint_field_equal(self->field, other->field) && paint_value_equal(self->value, other->value);
}

// paint.rs:342-344
static struct f32_option paint_optional_float(uint32_t bits) {
    return (struct f32_option){true, bits_float(bits)};
}

// paint.rs:345-347
static struct f32_x2_option paint_optional_pair(struct u32_x2 p) {
    return (struct f32_x2_option){true, {bits_float(p.at[0]), bits_float(p.at[1])}};
}

// paint.rs:350-356
struct paint_op paint_op_new(struct paint_field field, struct paint_value value,
                             void (*apply)(struct paint_inputs *, struct u32_x2, struct u32_x2,
                                           struct basis)) {
    return (struct paint_op){field, value, apply};
}

// paint.rs:285-298 (scalar!): the value's first word is the new field value.
static void paint_apply_opacity(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                struct basis basis) {
    (void)place;
    (void)basis;
    out->opacity = paint_optional_float(value.at[0]);
}

// paint.rs:358
struct paint_op paint_op_opacity(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_OPACITY},
                        (struct paint_value){.kind = PAINT_VALUE_OPACITY, .opacity = bits},
                        paint_apply_opacity);
}

static void paint_apply_translate_z(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                    struct basis basis) {
    (void)place;
    (void)basis;
    out->translate_z = paint_optional_float(value.at[0]);
}

// paint.rs:359
struct paint_op paint_op_translate_z(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_TRANSLATE_Z},
                        (struct paint_value){.kind = PAINT_VALUE_POINTS, .points = bits},
                        paint_apply_translate_z);
}

static void paint_apply_foreground_blur(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                        struct basis basis) {
    (void)place;
    (void)basis;
    out->foreground_blur = paint_optional_float(value.at[0]);
}

// paint.rs:360
struct paint_op paint_op_foreground_blur(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_FOREGROUND_BLUR},
                        (struct paint_value){.kind = PAINT_VALUE_POINTS, .points = bits},
                        paint_apply_foreground_blur);
}

static void paint_apply_press_opacity(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                      struct basis basis) {
    (void)place;
    (void)basis;
    out->press_opacity = paint_optional_float(value.at[0]);
}

// paint.rs:361
struct paint_op paint_op_press_opacity(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_PRESS_OPACITY},
                        (struct paint_value){.kind = PAINT_VALUE_OPACITY, .opacity = bits},
                        paint_apply_press_opacity);
}

static void paint_apply_press_opacity_to(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                         struct basis basis) {
    (void)place;
    (void)basis;
    out->press_opacity_to = paint_optional_float(value.at[0]);
}

// paint.rs:362
struct paint_op paint_op_press_opacity_to(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_PRESS_OPACITY_TO},
                        (struct paint_value){.kind = PAINT_VALUE_OPACITY, .opacity = bits},
                        paint_apply_press_opacity_to);
}

static void paint_apply_press_scale(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                    struct basis basis) {
    (void)place;
    (void)basis;
    out->press_scale = paint_optional_float(value.at[0]);
}

// paint.rs:363
struct paint_op paint_op_press_scale(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_PRESS_SCALE},
                        (struct paint_value){.kind = PAINT_VALUE_POINTS, .points = bits},
                        paint_apply_press_scale);
}

static void paint_apply_layout_duration(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                        struct basis basis) {
    (void)place;
    (void)basis;
    out->layout_duration = paint_optional_float(value.at[0]);
}

// paint.rs:364
struct paint_op paint_op_layout_duration(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_TRANSITION},
                        (struct paint_value){.kind = PAINT_VALUE_POINTS, .points = bits},
                        paint_apply_layout_duration);
}

static void paint_apply_object_fit(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                   struct basis basis) {
    (void)place;
    (void)basis;
    out->object_fit = value.at[0];
}

// paint.rs:365
struct paint_op paint_op_fit(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_OBJECT_FIT},
                        (struct paint_value){.kind = PAINT_VALUE_FIT, .fit = bits}, paint_apply_object_fit);
}

static void paint_apply_symbol_rendering(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                         struct basis basis) {
    (void)place;
    (void)basis;
    out->symbol_rendering = value.at[0];
}

// paint.rs:366
struct paint_op paint_op_symbol_rendering(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_SYMBOL_RENDERING},
                        (struct paint_value){.kind = PAINT_VALUE_FIT, .fit = bits},
                        paint_apply_symbol_rendering);
}

static void paint_apply_press_haptic(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                     struct basis basis) {
    (void)place;
    (void)basis;
    out->press_haptic = value.at[0];
}

// paint.rs:367
struct paint_op paint_op_press_haptic(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_PRESS_HAPTIC},
                        (struct paint_value){.kind = PAINT_VALUE_FIT, .fit = bits}, paint_apply_press_haptic);
}

#if !EXACT_CORE_PRODUCT || EXACT_POPOVER_SIDE || EXACT_CORE_DYNAMIC
static void paint_apply_popover_side(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                     struct basis basis) {
    (void)place;
    (void)basis;
    out->popover_side = value.at[0];
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_POPOVER_SIDE || EXACT_CORE_DYNAMIC
// paint.rs:369
struct paint_op paint_op_popover_side(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_POSITION_AREA},
                        (struct paint_value){.kind = PAINT_VALUE_FIT, .fit = bits}, paint_apply_popover_side);
}
#endif

static void paint_apply_scroll_edge_effect(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                           struct basis basis) {
    (void)place;
    (void)basis;
    out->scroll_edge_effect = (uint16_t)value.at[0];
}

// paint.rs:370
struct paint_op paint_op_scroll_edge_effect(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_SCROLL_EDGE_EFFECT},
                        (struct paint_value){.kind = PAINT_VALUE_FIT, .fit = bits},
                        paint_apply_scroll_edge_effect);
}

static void paint_apply_scroll_edge_hidden(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                           struct basis basis) {
    (void)place;
    (void)basis;
    out->scroll_edge_hidden = (uint8_t)value.at[0];
}

// paint.rs:371
struct paint_op paint_op_scroll_edge_hidden(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_SCROLL_EDGE_HIDDEN},
                        (struct paint_value){.kind = PAINT_VALUE_FIT, .fit = bits},
                        paint_apply_scroll_edge_hidden);
}

static void paint_apply_cursor(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                               struct basis basis) {
    (void)place;
    (void)basis;
    struct cursor_option cursor = cursor_from_wire((uint8_t)value.at[0]);
    out->cursor = cursor.some ? cursor.value : CURSOR_AUTO;
}

// paint.rs:372-375
struct paint_op paint_op_cursor(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_CURSOR},
                        (struct paint_value){.kind = PAINT_VALUE_FIT, .fit = bits}, paint_apply_cursor);
}

static void paint_apply_color_scheme(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                     struct basis basis) {
    (void)place;
    (void)basis;
    out->color_scheme = (struct u8_option){true, (uint8_t)value.at[0]};
}

// paint.rs:376
struct paint_op paint_op_color_scheme(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_COLOR_SCHEME},
                        (struct paint_value){.kind = PAINT_VALUE_FIT, .fit = bits}, paint_apply_color_scheme);
}

#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
static void paint_apply_font_smoothing(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                       struct basis basis) {
    (void)place;
    (void)basis;
    out->font_smoothing = value.at[0];
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
// paint.rs:378
struct paint_op paint_op_font_smoothing(uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_FONT_SMOOTHING},
                        (struct paint_value){.kind = PAINT_VALUE_FIT, .fit = bits},
                        paint_apply_font_smoothing);
}
#endif

static void paint_apply_z_index(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                struct basis basis) {
    (void)place;
    (void)basis;
    out->z_index = value.at[1] != 0 ? (struct i32_option){true, (int32_t)value.at[0]} : (struct i32_option){};
}

// paint.rs:380-386
struct paint_op paint_op_z_index(struct i32_option value) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_Z_INDEX},
                        (struct paint_value){.kind = PAINT_VALUE_INDEX, .index = value}, paint_apply_z_index);
}

// paint.rs:389-395
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
static void paint_apply_vector_metric(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                      struct basis basis) {
    (void)basis;
    out->vector_metrics.at[place.at[0]] = bits_float(value.at[0]);
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
// paint.rs:389-395
struct paint_op paint_op_vector_metric(uint8_t index, uint32_t bits) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_VECTOR_METRIC, .vector_metric = index},
                        (struct paint_value){.kind = PAINT_VALUE_POINTS, .points = bits},
                        paint_apply_vector_metric);
}
#endif

// paint.rs:300-310 (pair!)
static void paint_apply_background(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                   struct basis basis) {
    (void)place;
    (void)basis;
    out->background = value;
}

// paint.rs:397
struct paint_op paint_op_background(struct u32_x2 pair) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_BACKGROUND},
                        (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = pair}, paint_apply_background);
}

static void paint_apply_glass_tint(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                   struct basis basis) {
    (void)place;
    (void)basis;
    out->glass_tint = (struct u32_x2_option){true, value};
}

// paint.rs:398
struct paint_op paint_op_glass_tint(struct u32_x2 pair) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_GLASS_TINT},
                        (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = pair}, paint_apply_glass_tint);
}

static void paint_apply_press_background_color(struct paint_inputs *out, struct u32_x2 value,
                                               struct u32_x2 place, struct basis basis) {
    (void)place;
    (void)basis;
    out->press_background_color = (struct u32_x2_option){true, value};
}

// paint.rs:399
struct paint_op paint_op_press_background_color(struct u32_x2 pair) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_PRESS_BACKGROUND_COLOR},
                        (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = pair},
                        paint_apply_press_background_color);
}

static void paint_apply_translate(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                  struct basis basis) {
    (void)place;
    (void)basis;
    out->translate = paint_optional_pair(value);
}

// paint.rs:400
struct paint_op paint_op_translate(struct u32_x2 pair) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_TRANSLATE},
                        (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = pair}, paint_apply_translate);
}

static void paint_apply_translate_percent(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                          struct basis basis) {
    (void)place;
    (void)basis;
    out->translate_percent = paint_optional_pair(value);
}

// paint.rs:401
struct paint_op paint_op_translate_percent(struct u32_x2 pair) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_TRANSLATE_PERCENT},
                        (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = pair},
                        paint_apply_translate_percent);
}

static void paint_apply_scale(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                              struct basis basis) {
    (void)place;
    (void)basis;
    out->scale = paint_optional_pair(value);
}

// paint.rs:402
struct paint_op paint_op_scale(struct u32_x2 pair) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_SCALE},
                        (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = pair}, paint_apply_scale);
}

// paint.rs:320-340 (paint_color!)
static void paint_apply_fill_none(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                  struct basis basis) {
    (void)value;
    (void)place;
    (void)basis;
    out->fill = (struct vector_color_option){true, {.kind = VECTOR_COLOR_NONE}};
}

static void paint_apply_fill_current(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                     struct basis basis) {
    (void)value;
    (void)place;
    (void)basis;
    out->fill = (struct vector_color_option){true, {.kind = VECTOR_COLOR_CURRENT}};
}

static void paint_apply_fill_pair(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                  struct basis basis) {
    (void)place;
    (void)basis;
    out->fill = (struct vector_color_option){true, {.kind = VECTOR_COLOR_PAIR, .pair = value}};
}

static void paint_apply_fill_role(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                  struct basis basis) {
    (void)place;
    (void)basis;
    out->fill = (struct vector_color_option){true, {.kind = VECTOR_COLOR_ROLE, .role = (uint8_t)value.at[0]}};
}

// paint.rs:403
struct paint_op paint_op_fill(struct vector_color color) {
    struct paint_value value = {.kind = PAINT_VALUE_NONE};
    void (*apply)(struct paint_inputs *, struct u32_x2, struct u32_x2, struct basis) = paint_apply_fill_none;
    switch (color.kind) {
    case VECTOR_COLOR_NONE:
        break;
    case VECTOR_COLOR_CURRENT:
        value = (struct paint_value){.kind = PAINT_VALUE_CURRENT};
        apply = paint_apply_fill_current;
        break;
    case VECTOR_COLOR_PAIR:
        value = (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = color.pair};
        apply = paint_apply_fill_pair;
        break;
    case VECTOR_COLOR_ROLE:
        value = (struct paint_value){.kind = PAINT_VALUE_ROLE, .role = color.role};
        apply = paint_apply_fill_role;
        break;
    }
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_FILL}, value, apply);
}

static void paint_apply_stroke_none(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                    struct basis basis) {
    (void)value;
    (void)place;
    (void)basis;
    out->stroke = (struct vector_color_option){true, {.kind = VECTOR_COLOR_NONE}};
}

static void paint_apply_stroke_current(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                       struct basis basis) {
    (void)value;
    (void)place;
    (void)basis;
    out->stroke = (struct vector_color_option){true, {.kind = VECTOR_COLOR_CURRENT}};
}

static void paint_apply_stroke_pair(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                    struct basis basis) {
    (void)place;
    (void)basis;
    out->stroke = (struct vector_color_option){true, {.kind = VECTOR_COLOR_PAIR, .pair = value}};
}

static void paint_apply_stroke_role(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                    struct basis basis) {
    (void)place;
    (void)basis;
    out->stroke =
        (struct vector_color_option){true, {.kind = VECTOR_COLOR_ROLE, .role = (uint8_t)value.at[0]}};
}

// paint.rs:404
struct paint_op paint_op_stroke(struct vector_color color) {
    struct paint_value value = {.kind = PAINT_VALUE_NONE};
    void (*apply)(struct paint_inputs *, struct u32_x2, struct u32_x2, struct basis) =
        paint_apply_stroke_none;
    switch (color.kind) {
    case VECTOR_COLOR_NONE:
        break;
    case VECTOR_COLOR_CURRENT:
        value = (struct paint_value){.kind = PAINT_VALUE_CURRENT};
        apply = paint_apply_stroke_current;
        break;
    case VECTOR_COLOR_PAIR:
        value = (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = color.pair};
        apply = paint_apply_stroke_pair;
        break;
    case VECTOR_COLOR_ROLE:
        value = (struct paint_value){.kind = PAINT_VALUE_ROLE, .role = color.role};
        apply = paint_apply_stroke_role;
        break;
    }
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_STROKE}, value, apply);
}

static void paint_apply_tint_current(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                     struct basis basis) {
    (void)value;
    (void)place;
    (void)basis;
    out->tint = (struct tint_option){true, {.kind = TINT_CURRENT}};
}

static void paint_apply_tint_pair(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                  struct basis basis) {
    (void)place;
    (void)basis;
    out->tint = (struct tint_option){true, {.kind = TINT_PAIR, .pair = value}};
}

static void paint_apply_tint_role(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                  struct basis basis) {
    (void)place;
    (void)basis;
    out->tint = (struct tint_option){true, {.kind = TINT_ROLE, .role = (uint8_t)value.at[0]}};
}

// paint.rs:405
struct paint_op paint_op_tint(struct tint color) {
    struct paint_value value = {.kind = PAINT_VALUE_CURRENT};
    void (*apply)(struct paint_inputs *, struct u32_x2, struct u32_x2, struct basis) =
        paint_apply_tint_current;
    switch (color.kind) {
    case TINT_CURRENT:
        break;
    case TINT_PAIR:
        value = (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = color.pair};
        apply = paint_apply_tint_pair;
        break;
    case TINT_ROLE:
        value = (struct paint_value){.kind = PAINT_VALUE_ROLE, .role = color.role};
        apply = paint_apply_tint_role;
        break;
    }
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_TINT}, value, apply);
}

static void paint_apply_border(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                               struct basis basis) {
    (void)basis;
    out->borders.at[place.at[0]] = (struct u32_x2_option){true, value};
}

// paint.rs:407-413
struct paint_op paint_op_border(uint8_t side, struct u32_x2 pair) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_BORDER, .border = side},
                        (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = pair}, paint_apply_border);
}

static void paint_apply_accent_background(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                          struct basis basis) {
    (void)place;
    (void)basis;
    out->background = value;
#if EXACT_NATIVE
    out->accent |= 1;
#endif
}

// A literal link keeps the pair of a role the platform draws in the accent,
// so a host can still follow the tint of the view it paints.
// paint.rs:416-428
struct paint_op paint_op_accent_background(struct u32_x2 pair) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_BACKGROUND},
                        (struct paint_value){.kind = PAINT_VALUE_ACCENT, .accent = pair},
                        paint_apply_accent_background);
}

static void paint_apply_accent_border(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                      struct basis basis) {
    (void)basis;
    out->borders.at[place.at[0]] = (struct u32_x2_option){true, value};
#if EXACT_NATIVE
    out->accent |= (uint8_t)(2u << place.at[0]);
#endif
}

// paint.rs:429-441
struct paint_op paint_op_accent_border(uint8_t side, struct u32_x2 pair) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_BORDER, .border = side},
                        (struct paint_value){.kind = PAINT_VALUE_ACCENT, .accent = pair},
                        paint_apply_accent_border);
}

static void paint_apply_border_current(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                       struct basis basis) {
    (void)value;
    (void)basis;
    out->borders.at[place.at[0]] = (struct u32_x2_option){};
    out->roles.at[place.at[0] + 1] = 0;
}

// paint.rs:442-451
struct paint_op paint_op_border_current(uint8_t side) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_BORDER, .border = side},
                        (struct paint_value){.kind = PAINT_VALUE_CURRENT}, paint_apply_border_current);
}

static void paint_apply_role(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                             struct basis basis) {
    (void)basis;
    out->roles.at[place.at[0]] = (uint8_t)value.at[0];
}

// paint.rs:452-456
struct paint_op paint_op_role(struct paint_field field, uint8_t role) {
    return paint_op_new(field, (struct paint_value){.kind = PAINT_VALUE_ROLE, .role = role},
                        paint_apply_role);
}

static void paint_apply_accent_role(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                    struct basis basis) {
    (void)basis;
    out->roles.at[place.at[0]] = (uint8_t)value.at[0];
#if EXACT_NATIVE
    out->accent |= (uint8_t)(1u << place.at[0]);
#endif
}

// paint.rs:457-466
struct paint_op paint_op_accent_role(struct paint_field field, uint8_t role) {
    return paint_op_new(field, (struct paint_value){.kind = PAINT_VALUE_ACCENT_ROLE, .accent_role = role},
                        paint_apply_accent_role);
}

static void paint_apply_points(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                               struct basis basis) {
    (void)basis;
    out->corners.at[place.at[0]] = paint_same_pair(bits_float(value.at[0]));
    out->corners_written = true;
}

// paint.rs:467-470 (corner!)
struct paint_op paint_op_points(uint8_t i, uint32_t n) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_CORNER, .corner = i},
                        (struct paint_value){.kind = PAINT_VALUE_POINTS, .points = n}, paint_apply_points);
}

static void paint_apply_concentric(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                   struct basis basis) {
    (void)basis;
    out->corners.at[place.at[0]] = paint_same_pair(bits_float(value.at[0]));
    out->corners_written = true;
    concentric_concentric_follow(&out->concentric, (uint8_t)place.at[0]);
}

// paint.rs:471-475
struct paint_op paint_op_concentric(uint8_t i, uint32_t n) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_CORNER, .corner = i},
                        (struct paint_value){.kind = PAINT_VALUE_CONCENTRIC, .concentric = n},
                        paint_apply_concentric);
}

static void paint_apply_em(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                           struct basis basis) {
    float font = 16.0f;
    if (basis.row->layout.some)
        font = text_presentation_size(basis.row->layout.value.text, basis.row->layout.value.font_size);
    out->corners.at[place.at[0]] = paint_same_pair(font * bits_float(value.at[0]));
    out->corners_written = true;
}

// paint.rs:476-480
struct paint_op paint_op_em(uint8_t i, uint32_t n) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_CORNER, .corner = i},
                        (struct paint_value){.kind = PAINT_VALUE_EM, .em = n}, paint_apply_em);
}

static void paint_apply_percent(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                struct basis basis) {
    out->corners.at[place.at[0]] = (struct f32_x2){
        {paint_percent_of(basis.size.at[0], value.at[0]), paint_percent_of(basis.size.at[1], value.at[0])}};
    out->corners_written = true;
}

// paint.rs:481-486
struct paint_op paint_op_percent(uint8_t i, uint32_t n) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_CORNER, .corner = i},
                        (struct paint_value){.kind = PAINT_VALUE_PERCENT, .percent = n}, paint_apply_percent);
}

static void paint_apply_rem(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                            struct basis basis) {
    float points = body_font_points(core_session_body_font(basis.core));
    out->corners.at[place.at[0]] = paint_same_pair(points * bits_float(value.at[0]));
    out->corners_written = true;
}

// paint.rs:487-500
struct paint_op_option paint_op_rem(uint8_t i, float n) {
    bool valid = n >= 0.0f && isfinite(n * FONT_SIZE_END);
    if (!valid)
        return (struct paint_op_option){};
    struct paint_op op =
        paint_op_new((struct paint_field){.kind = PAINT_FIELD_CORNER, .corner = i},
                     (struct paint_value){.kind = PAINT_VALUE_REM, .rem = float_bits(n)}, paint_apply_rem);
    return (struct paint_op_option){true, op};
}

static void paint_apply_clear_rotation(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                       struct basis basis) {
    (void)value;
    (void)place;
    (void)basis;
    out->rotation = (struct rotation_option){true, {.kind = ROTATION_CLEAR}};
}

// paint.rs:501-505
struct paint_op paint_op_clear_rotation(void) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_ROTATE},
                        (struct paint_value){.kind = PAINT_VALUE_NONE}, paint_apply_clear_rotation);
}

static void paint_apply_rotation(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                 struct basis basis) {
    (void)basis;
    struct rotation axis = {
        .kind = ROTATION_AXIS,
        .axis = {.name = {{bits_float(value.at[0]), bits_float(value.at[1]), bits_float(place.at[0])}},
                 .value = bits_float(place.at[1])}};
    out->rotation = (struct rotation_option){true, axis};
}

// paint.rs:506-517
struct paint_op paint_op_rotation(struct u32_x3 axis, uint32_t degrees) {
    return paint_op_new(
        (struct paint_field){.kind = PAINT_FIELD_ROTATE},
        (struct paint_value){.kind = PAINT_VALUE_ROTATION, .rotation = {.first = axis, .second = degrees}},
        paint_apply_rotation);
}

static void paint_apply_transform_origin(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                         struct basis basis) {
    struct f32_x2 origin;
    for (uint32_t i = 0; i < 2; i++) {
        float size = basis.size.at[i];
        float point = bits_float(value.at[i]);
        if (place.at[0] & (1u << i))
            point = point * 0.01f * size;
        origin.at[i] = point - 0.5f * size;
    }
    out->scale_origin = (struct f32_x2_option){true, origin};
}

// paint.rs:518-535
struct paint_op paint_op_transform_origin(struct u32_x2 bits, uint8_t percent) {
    return paint_op_new(
        (struct paint_field){.kind = PAINT_FIELD_TRANSFORM_ORIGIN},
        (struct paint_value){.kind = PAINT_VALUE_ORIGIN, .origin = {.first = bits, .second = percent}},
        paint_apply_transform_origin);
}

static void paint_apply_skip_transition(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                        struct basis basis) {
    (void)place;
    (void)basis;
    out->skip_transition.at[value.at[0] != 0] = true;
}

// paint.rs:536-542
struct paint_op paint_op_skip_transition(bool layout) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_TRANSITION},
                        (struct paint_value){.kind = PAINT_VALUE_FIT, .fit = layout},
                        paint_apply_skip_transition);
}

static void paint_apply_accent_color_role(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                          struct basis basis) {
    (void)place;
    (void)basis;
    out->accent_color =
        (struct scope_color_option){true, {.kind = SCOPE_COLOR_ROLE, .role = (uint8_t)value.at[0]}};
}

static void paint_apply_accent_color_auto(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                          struct basis basis) {
    (void)value;
    (void)place;
    (void)basis;
    out->accent_color = (struct scope_color_option){true, {.kind = SCOPE_COLOR_AUTO}};
}

static void paint_apply_accent_color_inherit(struct paint_inputs *out, struct u32_x2 value,
                                             struct u32_x2 place, struct basis basis) {
    (void)value;
    (void)place;
    (void)basis;
    out->accent_color = (struct scope_color_option){true, {.kind = SCOPE_COLOR_INHERIT}};
}

static void paint_apply_accent_color_pair(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                          struct basis basis) {
    (void)place;
    (void)basis;
    out->accent_color = (struct scope_color_option){true, {.kind = SCOPE_COLOR_PAIR, .pair = value}};
}

// paint.rs:543-559
struct paint_op paint_op_accent_color(struct scope_color accent) {
    struct paint_value value = {.kind = PAINT_VALUE_CURRENT};
    void (*apply)(struct paint_inputs *, struct u32_x2, struct u32_x2, struct basis) =
        paint_apply_accent_color_inherit;
    switch (accent.kind) {
    case SCOPE_COLOR_ROLE:
        value = (struct paint_value){.kind = PAINT_VALUE_ROLE, .role = accent.role};
        apply = paint_apply_accent_color_role;
        break;
    case SCOPE_COLOR_AUTO:
        value = (struct paint_value){.kind = PAINT_VALUE_NONE};
        apply = paint_apply_accent_color_auto;
        break;
    case SCOPE_COLOR_INHERIT:
        break;
    case SCOPE_COLOR_PAIR:
        value = (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = accent.pair};
        apply = paint_apply_accent_color_pair;
        break;
    }
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_ACCENT_COLOR}, value, apply);
}

static void paint_apply_caret_role(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                   struct basis basis) {
    (void)place;
    (void)basis;
    out->caret_color =
        (struct scope_color_option){true, {.kind = SCOPE_COLOR_ROLE, .role = (uint8_t)value.at[0]}};
}

// paint.rs:560-568
struct paint_op paint_op_caret_role(uint8_t role) {
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_CARET_COLOR},
                        (struct paint_value){.kind = PAINT_VALUE_ROLE, .role = role}, paint_apply_caret_role);
}

static void paint_apply_caret_color_pair(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                         struct basis basis) {
    (void)place;
    (void)basis;
    out->caret_color = (struct scope_color_option){true, {.kind = SCOPE_COLOR_PAIR, .pair = value}};
}

static void paint_apply_caret_color_auto(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 place,
                                         struct basis basis) {
    (void)value;
    (void)place;
    (void)basis;
    out->caret_color = (struct scope_color_option){true, {.kind = SCOPE_COLOR_AUTO}};
}

// paint.rs:569-579
struct paint_op paint_op_caret_color(struct u32_x2_option pair) {
    if (pair.some)
        return paint_op_new((struct paint_field){.kind = PAINT_FIELD_CARET_COLOR},
                            (struct paint_value){.kind = PAINT_VALUE_PAIR, .pair = pair.value},
                            paint_apply_caret_color_pair);
    return paint_op_new((struct paint_field){.kind = PAINT_FIELD_CARET_COLOR},
                        (struct paint_value){.kind = PAINT_VALUE_NONE}, paint_apply_caret_color_auto);
}

// paint.rs:632-640
struct paint_field_option paint_translate_kind(uint16_t ordinal) {
    if (ordinal == GENERATED_STYLE_ID_TRANSLATE)
        return (struct paint_field_option){true, {.kind = PAINT_FIELD_TRANSLATE}};
    if (ordinal == GENERATED_STYLE_ID_TRANSLATE_PERCENT)
        return (struct paint_field_option){true, {.kind = PAINT_FIELD_TRANSLATE_PERCENT}};
    if (ordinal == GENERATED_STYLE_ID_TRANSLATE_Z)
        return (struct paint_field_option){true, {.kind = PAINT_FIELD_TRANSLATE_Z}};
    return (struct paint_field_option){};
}

// A computed value that a node keeps in its own properties. The others share
// one interned operation per value.
// paint.rs:644-650
struct paint_field_option paint_inline_kind(uint16_t ordinal) {
    if (ordinal == GENERATED_STYLE_ID_SCALE)
        return (struct paint_field_option){true, {.kind = PAINT_FIELD_SCALE}};
    return paint_translate_kind(ordinal);
}
