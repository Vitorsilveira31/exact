// motion/src/animation/parse.rs
#include "../motion.h"

static void animation_keyframe_css_properties(const struct animation_keyframe *self,
                                              void (*emit)(void *context, struct slice, struct slice),
                                              void *context);
static void parse_write_value_css(struct builder *out, enum property_property property,
                                  struct motion_property_value v);
static void push_number(struct builder *out, double value, struct slice suffix);
static void keyframe_emit_css(void *context, struct slice name, struct slice value);
static void keyframe_colour_css(const struct animation_keyframe *self, struct builder *out,
                                enum property_property property, struct motion_property_value value);
static void write_axis_css(struct builder *out, double px, double pct);
static bool slot_take(bool *slot);

// `{}` of an `f64` followed by a suffix.
static void push_number(struct builder *out, double value, struct slice suffix) {
    shortest_push_to((struct shortest){value}, out);
    put(out, suffix);
}

// parse.rs:390-408
struct slice keyframes_css(const struct keyframes *self) {
    struct builder out = {};
    for (uint32_t i = 0; i < self->value.count; i++) {
        const struct animation_keyframe *frame = &self->value.at[i];
        push_number(&out, frame->offset * 100.0, TEXT("%{"));
        if (frame->easing.some) {
            put(&out, TEXT("animation-timing-function:"));
            parse_write_easing_css(&out, &frame->easing.value);
            put(&out, TEXT(";"));
        }
        animation_keyframe_css_properties(frame, keyframe_emit_css, &out);
        put(&out, TEXT("}"));
    }
    return built(&out);
}

static void keyframe_emit_css(void *context, struct slice name, struct slice value) {
    struct builder *out = context;
    put(out, name);
    put(out, TEXT(":"));
    put(out, value);
    put(out, TEXT(";"));
}

// parse.rs:414-461
// Emit each CSS property once. A shadow combines two tracks and font-variation-settings combines
// all of its axes.
static void animation_keyframe_css_properties(const struct animation_keyframe *self,
                                              void (*emit)(void *context, struct slice, struct slice),
                                              void *context) {
    bool axes_written = false;
    for (uint32_t i = 0; i < self->values.count; i++) {
        enum property_property p = self->values.at[i].first;
        struct motion_property_value v = self->values.at[i].second;
        struct builder out = {};
        if (p == PROPERTY_PROPERTY_SHADOW_COLOR)
            continue;
        if (p == PROPERTY_PROPERTY_FONT_VARIATION_SETTINGS) {
            if (axes_written)
                continue;
            axes_written = true;
            for (uint32_t j = 0; j < self->values.count; j++) {
                const struct property_property_motion_property_value_pair *pair = &self->values.at[j];
                if (pair->first != p)
                    continue;
                if (out.length)
                    put(&out, TEXT(","));
                parse_write_value_css(&out, p, pair->second);
            }
        } else if (p == PROPERTY_PROPERTY_SCALE && v.x != v.y) {
            push_number(&out, v.x, TEXT(" "));
            shortest_push_to((struct shortest){v.y}, &out);
        } else if (p == PROPERTY_PROPERTY_BOX_SHADOW) {
            struct motion_property_value shade = MOTION_PROPERTY_VALUE_ZERO;
            struct motion_property_value_option found =
                animation_keyframe_get(self, PROPERTY_PROPERTY_SHADOW_COLOR, false);
            if (found.some)
                shade = found.value;
            parse_write_value_css(&out, p, v);
            put(&out, TEXT(" "));
            keyframe_colour_css(self, &out, PROPERTY_PROPERTY_SHADOW_COLOR, shade);
        } else if (property_property_is_color(p)) {
            keyframe_colour_css(self, &out, p, v);
        } else {
            parse_write_value_css(&out, p, v);
        }
        emit(context, property_property_css_name(p), built(&out));
    }
    if (self->transform.some)
        emit(context, TEXT("transform"), transform_list_css(&self->transform.value));
}

// The colour, as `light-dark()` when the keyframe has a dark value for the property.
static void keyframe_colour_css(const struct animation_keyframe *self, struct builder *out,
                                enum property_property property, struct motion_property_value value) {
    for (uint32_t i = 0; i < self->dark.count; i++) {
        const struct property_property_motion_property_value_pair *pair = &self->dark.at[i];
        if (pair->first != property)
            continue;
        put(out, TEXT("light-dark("));
        color_write_css(out, value);
        put(out, TEXT(", "));
        color_write_css(out, pair->second);
        put(out, TEXT(")"));
        return;
    }
    color_write_css(out, value);
}

static void write_axis_css(struct builder *out, double px, double pct) {
    if (pct == 0.0) {
        push_number(out, px, TEXT("px"));
    } else if (px == 0.0) {
        push_number(out, pct, TEXT("%"));
    } else {
        put(out, TEXT("calc("));
        shortest_push_to((struct shortest){px}, out);
        put(out, TEXT("px + "));
        shortest_push_to((struct shortest){pct}, out);
        put(out, TEXT("%)"));
    }
}

// parse.rs:471-537
static void parse_write_value_css(struct builder *out, enum property_property property,
                                  struct motion_property_value v) {
    switch (property) {
    case PROPERTY_PROPERTY_TRANSLATE:
        write_axis_css(out, v.x, v.z);
        put(out, TEXT(" "));
        write_axis_css(out, v.y, v.w);
        break;
    case PROPERTY_PROPERTY_ROTATE:
        push_number(out, v.x, TEXT("deg"));
        break;
    case PROPERTY_PROPERTY_R:
    case PROPERTY_PROPERTY_HEIGHT:
    case PROPERTY_PROPERTY_CX:
    case PROPERTY_PROPERTY_CY:
    case PROPERTY_PROPERTY_X:
    case PROPERTY_PROPERTY_Y:
    case PROPERTY_PROPERTY_RX:
    case PROPERTY_PROPERTY_RY:
        push_number(out, v.x, TEXT("px"));
        break;
    case PROPERTY_PROPERTY_SCALE:
    case PROPERTY_PROPERTY_OPACITY:
    case PROPERTY_PROPERTY_STROKE_DASHOFFSET:
    case PROPERTY_PROPERTY_FONT_WEIGHT:
        push_number(out, v.x, TEXT(""));
        break;
    case PROPERTY_PROPERTY_FONT_STRETCH:
        push_number(out, v.x, TEXT("%"));
        break;
    case PROPERTY_PROPERTY_FONT_VARIATION_SETTINGS: {
        put(out, TEXT("\""));
        uint32_t tag = motion_property_value_axis_tag(v);
        for (int shift = 24; shift >= 0; shift -= 8)
            put_code_point(out, (tag >> shift) & 0xff);
        put(out, TEXT("\" "));
        shortest_push_to((struct shortest){v.x}, out);
        break;
    }
    // Offset and blur; the colour is `box-shadow`'s other half.
    case PROPERTY_PROPERTY_BOX_SHADOW:
        push_number(out, v.x, TEXT("px "));
        push_number(out, v.y, TEXT("px "));
        push_number(out, v.z, TEXT("px"));
        break;
    case PROPERTY_PROPERTY_LAYOUT:
        push_number(out, v.x, TEXT("px "));
        push_number(out, v.y, TEXT("px "));
        push_number(out, v.z, TEXT("px "));
        push_number(out, v.w, TEXT("px"));
        break;
    default:
        color_write_css(out, v);
        break;
    }
}

// parse.rs:540-544
struct slice parse_easing_css(const struct easing *e) {
    struct builder out = {};
    parse_write_easing_css(&out, e);
    return built(&out);
}

// parse.rs:546-577
void parse_write_easing_css(struct builder *out, const struct easing *e) {
    switch (e->kind) {
    case EASING_LINEAR:
        put(out, TEXT("linear"));
        break;
    case EASING_EASE:
        put(out, TEXT("ease"));
        break;
    case EASING_EASE_IN:
        put(out, TEXT("ease-in"));
        break;
    case EASING_EASE_OUT:
        put(out, TEXT("ease-out"));
        break;
    case EASING_EASE_IN_OUT:
        put(out, TEXT("ease-in-out"));
        break;
    case EASING_CUBIC_BEZIER:
        put(out, TEXT("cubic-bezier("));
        shortest_push_to((struct shortest){e->cubic_bezier.x1}, out);
        put(out, TEXT(", "));
        shortest_push_to((struct shortest){e->cubic_bezier.y1}, out);
        put(out, TEXT(", "));
        shortest_push_to((struct shortest){e->cubic_bezier.x2}, out);
        put(out, TEXT(", "));
        shortest_push_to((struct shortest){e->cubic_bezier.y2}, out);
        put(out, TEXT(")"));
        break;
    case EASING_STEPS:
        put(out, TEXT("steps("));
        u32_push_to(e->steps.count, out);
        put(out, TEXT(", "));
        put(out, step_position_name(e->steps.position));
        put(out, TEXT(")"));
        break;
    case EASING_PIECEWISE_LINEAR:
        put(out, TEXT("linear("));
        for (uint32_t i = 0; i < e->piecewise_linear.count; i++) {
            if (i > 0)
                put(out, TEXT(", "));
            const struct linear_stop *s = &e->piecewise_linear.at[i];
            shortest_push_to((struct shortest){s->output}, out);
            put(out, TEXT(" "));
            push_number(out, s->input * 100.0, TEXT("%"));
        }
        put(out, TEXT(")"));
        break;
    }
}

// parse.rs:579-593
void parse_write_css_ident(struct builder *out, struct slice name) {
    if (!name.length || !parse_is_name(name)) {
        put(out, TEXT("\""));
        for (uint32_t i = 0; i < name.length;) {
            uint32_t ch = next_code_point(name, &i);
            if (ch == '"')
                put(out, TEXT("\\\""));
            else
                put_code_point(out, ch);
        }
        put(out, TEXT("\""));
    } else {
        put(out, name);
    }
}

// Takes a part: true when it was free, and it is taken from now on.
static bool slot_take(bool *slot) {
    bool was_free = !*slot;
    *slot = true;
    return was_free;
}

// parse.rs:635-656
struct parse_role_option parse_slots_take(struct parse_slots *self, struct slice word) {
    enum parse_role role;
    if (word_time(word).some)
        role = PARSE_ROLE_TIME;
    else if (word_time_like(word))
        return (struct parse_role_option){};
    else if (!self->eased && parse_is_easing(word))
        role = PARSE_ROLE_EASING;
    else if (!self->counted && parse_count(word).some)
        role = PARSE_ROLE_COUNT;
    else if (!self->directed && parse_direction(word).some)
        role = PARSE_ROLE_DIRECTION;
    else if (!self->filled && parse_fill(word).some)
        role = PARSE_ROLE_FILL;
    else if (!self->stated && parse_play_state(word).some)
        role = PARSE_ROLE_PLAY;
    else if (!self->named && parse_is_name(word))
        role = PARSE_ROLE_NAME;
    else
        return (struct parse_role_option){};
    if (!parse_slots_fill(self, role))
        return (struct parse_role_option){};
    return (struct parse_role_option){true, role};
}

// parse.rs:660-674
bool parse_slots_fill(struct parse_slots *self, enum parse_role role) {
    switch (role) {
    case PARSE_ROLE_TIME:
        if (self->times < UINT8_MAX)
            self->times++;
        return self->times <= 2;
    case PARSE_ROLE_EASING:
        return slot_take(&self->eased);
    case PARSE_ROLE_COUNT:
        return slot_take(&self->counted);
    case PARSE_ROLE_DIRECTION:
        return slot_take(&self->directed);
    case PARSE_ROLE_FILL:
        return slot_take(&self->filled);
    case PARSE_ROLE_PLAY:
        return slot_take(&self->stated);
    case PARSE_ROLE_NAME:
        return slot_take(&self->named);
    }
    UNREACHABLE("every parse role has a slot");
}

// parse.rs:680-685
bool parse_is_easing(struct slice part) {
    return word_is_easing(part)
           || (part.length >= 7 && slice_equal_ignore_case(slice_to(part, 7), TEXT("spring(")));
}

// parse.rs:689-694
struct slice parse_held_name(struct slice part) {
    if (slice_equal_ignore_case(part, TEXT("none")))
        return TEXT("none");
    return slice_trim_of(part, TEXT("\"'"));
}

// parse.rs:698-717
struct slice parse_left_over(struct slice part, struct slice decl, struct slice name) {
    const char *again;
    if (parse_is_easing(part))
        again = "an easing";
    else if (parse_count(part).some)
        again = "an iteration count";
    else if (parse_direction(part).some)
        again = "a direction";
    else if (parse_fill(part).some)
        again = "a fill mode";
    else if (parse_play_state(part).some)
        again = "a play state";
    else if (parse_is_name(part))
        return format("`{}` has a second name, `{}`, beside `{}`: an animation has one", decl, part, name);
    else
        return format(
            "`{}` in `{}` is no part of an animation: a time, an easing, an iteration count, a "
            "direction, a fill mode, a play state or a name, which is an identifier other than "
            "`initial`, `inherit`, `unset`, `revert`, `revert-layer` and `default`, or a quoted string",
            part, decl);
    return format("`{}` gives {} twice, `{}` the second time: an animation takes one", decl, again, part);
}

// parse.rs:719-732
bool parse_easing_only(struct slice part, struct easing *out, struct parse_error *error) {
    struct timing_function timing;
    struct parse_error refusal;
    if (!parse_easing(part, &timing, &refusal)) {
        if (refusal.kind == PARSE_ERROR_BAD_EASING)
            *error = (struct parse_error){
                PARSE_ERROR_BAD_VALUE,
                .bad_value = format("`{}` is not an easing: linear, ease, ease-in, ease-out, ease-in-out, "
                                    "step-start, step-end, cubic-bezier(), steps() or linear()",
                                    part)};
        else
            *error = refusal;
        return false;
    }
    if (timing.kind == TIMING_FUNCTION_SPRING) {
        *error = (struct parse_error){PARSE_ERROR_SPRING_IN_ANIMATION, .spring_in_animation = part};
        return false;
    }
    *out = timing.easing;
    return true;
}

// parse.rs:734-739
struct f64_option parse_count(struct slice part) {
    if (slice_equal_ignore_case(part, TEXT("infinite")))
        return (struct f64_option){true, INFINITY};
    struct f64_option n = word_number(part);
    if (n.some && n.value >= 0.0)
        return n;
    return (struct f64_option){};
}
