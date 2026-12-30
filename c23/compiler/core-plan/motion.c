// engine/core-plan/src/motion.rs
#include "core-plan.h"

const struct f32_x3_f32_pair IDENTITY_ROTATION = {{{0.0f, 0.0f, 1.0f}}, 0.0f};

static struct anim_easing_option motion_convert_easing(const struct easing *e);

static struct anim_easing_option motion_easing_of(enum anim_easing_kind kind) {
    return (struct anim_easing_option){true, {.kind = kind}};
}

static struct computed_declaration_option motion_empty_anim(bool is_exit) {
    return (struct computed_declaration_option){
        true, {.kind = COMPUTED_DECLARATION_EMPTY_ANIM, .empty_anim = is_exit}};
}

// The four bytes of a colour, most significant first, as `u32::from_be_bytes` reads them.
static uint32_t motion_from_be_bytes(struct u8_x4 bytes) {
    return (uint32_t)bytes.at[0] << 24 | (uint32_t)bytes.at[1] << 16 | (uint32_t)bytes.at[2] << 8
           | bytes.at[3];
}

// motion.rs:6-8
bool motion_press_opacity_active(float v) {
    return isfinite(v) && fabsf(fminf(fmaxf(v, 0.0f), 1.0f) - 1.0f) > 1e-6f;
}

// motion.rs:11-13
bool motion_press_scale_active(float v) {
    return isfinite(v) && v > 0.0f && fabsf(v - 1.0f) > 1e-6f;
}

// motion.rs:78-80
struct anim_list anim_list_new(struct anim_entry_list entries, bool exit) {
    return (struct anim_list){entries, exit};
}

// motion.rs:82-84
struct anim_entry_list anim_list_entries(const struct anim_list *self) {
    return self->entries;
}

// motion.rs:86-88
bool anim_list_is_exit(const struct anim_list *self) {
    return self->exit;
}

// motion.rs:102-107
struct f32_x3_f32_pair rotation_transform(struct rotation self) {
    switch (self.kind) {
    case ROTATION_CLEAR:
        return IDENTITY_ROTATION;
    case ROTATION_AXIS:
        return (struct f32_x3_f32_pair){self.axis.name, self.axis.value};
    }
    UNREACHABLE("rotation kind");
}

// motion.rs:134-145
void motion_timeline_apply(const struct motion_timeline *self, struct timeline_inputs *out) {
    switch (self->kind) {
    case MOTION_TIMELINE_SOURCE:
        out->source = self->source;
        break;
    case MOTION_TIMELINE_HORIZONTAL:
        out->horizontal = self->horizontal;
        break;
    // `none` leaves the element to its scroll timeline.
    case MOTION_TIMELINE_DRAG:
        if (self->drag.first == 0)
            break;
        out->source = self->drag.first;
        out->horizontal = self->drag.second;
        out->drag = true;
        break;
    case MOTION_TIMELINE_SCOPE:
        out->scope = self->scope;
        break;
    case MOTION_TIMELINE_CONSUMER:
        out->consumer = self->consumer;
        break;
    case MOTION_TIMELINE_RANGE: {
        struct u32_x2 edges = self->range.first;
        struct f32_x2_u8_pair pair = {
            .first = {.at = {bits_float(edges.at[0]), bits_float(edges.at[1])}},
            .second = self->range.second,
        };
        out->range = (struct f32_x2_u8_pair_option){true, pair};
        break;
    }
    }
}

// motion.rs:149-180
static struct anim_easing_option motion_convert_easing(const struct easing *e) {
    switch (e->kind) {
    case EASING_LINEAR:
        return motion_easing_of(ANIM_EASING_LINEAR);
    case EASING_EASE:
        return motion_easing_of(ANIM_EASING_EASE);
    case EASING_EASE_IN:
        return motion_easing_of(ANIM_EASING_EASE_IN);
    case EASING_EASE_OUT:
        return motion_easing_of(ANIM_EASING_EASE_OUT);
    case EASING_EASE_IN_OUT:
        return motion_easing_of(ANIM_EASING_EASE_IN_OUT);
    case EASING_CUBIC_BEZIER: {
        float pts[4] = {
            (float)e->cubic_bezier.x1,
            (float)e->cubic_bezier.y1,
            (float)e->cubic_bezier.x2,
            (float)e->cubic_bezier.y2,
        };
        bool finite = true;
        for (int i = 0; i < 4; i++)
            finite = finite && isfinite(pts[i]);
        if (!(finite && pts[0] >= 0.0f && pts[0] <= 1.0f && pts[2] >= 0.0f && pts[2] <= 1.0f))
            return (struct anim_easing_option){};
        struct anim_easing easing = {
            .kind = ANIM_EASING_CUBIC_BEZIER,
            .cubic_bezier = {{float_bits(pts[0]), float_bits(pts[1]), float_bits(pts[2]),
                              float_bits(pts[3])}},
        };
        return (struct anim_easing_option){true, easing};
    }
    case EASING_PIECEWISE_LINEAR: {
        if (e->piecewise_linear.count < 2 || e->piecewise_linear.count > MAX_LINEAR_STOPS)
            return (struct anim_easing_option){};
        struct u32_x2_list out = {};
        EACH (stop, e->piecewise_linear) {
            struct f32_option input = motion_finite(stop->input);
            if (!input.some || !(input.value >= 0.0f && input.value <= 1.0f))
                return (struct anim_easing_option){};
            struct f32_option output = motion_finite(stop->output);
            if (!output.some)
                return (struct anim_easing_option){};
            struct u32_x2 pair = {{float_bits(input.value), float_bits(output.value)}};
            PUSH(&out, pair);
        }
        return (struct anim_easing_option){true,
                                           {.kind = ANIM_EASING_PIECEWISE_LINEAR, .piecewise_linear = out}};
    }
    case EASING_STEPS:
        return (struct anim_easing_option){};
    }
    UNREACHABLE("easing kind");
}

// motion.rs:271-274
struct f32_option motion_finite(double value) {
    float v = (float)value;
    if (!isfinite(v))
        return (struct f32_option){};
    return (struct f32_option){true, v};
}

// The animations `text` names, each with the last `keyframes` rule of its name.
// motion.rs:278-292
struct animations_option motion_named_animations(const struct plan *plan, struct slice text) {
    struct animations animations = {};
    struct parse_error error = {};
    if (!animations_parse(text, &animations, &error))
        return (struct animations_option){};
    if (animations.value.count > MAX_ANIMATIONS)
        return (struct animations_option){};
    EACH (animation, animations.value) {
        const struct keyframes_row *row = nullptr;
        EACH_BACK (candidate, plan->keyframes) {
            if (slice_equal(plan_str(plan, candidate->name), animation->name)) {
                row = candidate;
                break;
            }
        }
        if (!row)
            return (struct animations_option){};
        if (!keyframes_parse(plan_str(plan, row->css), &animation->keyframes, &error))
            return (struct animations_option){};
    }
    return (struct animations_option){true, animations};
}

// motion.rs:295-417
struct computed_declaration_option motion_parse_keyframe_animation(const struct plan *plan, bool is_exit,
                                                                   const struct plan_value *value) {
    if (value->kind == PLAN_VALUE_OPTION && !value->option)
        return motion_empty_anim(is_exit);
    struct slice_option value_text = plan_value_as_str(value);
    if (!value_text.some)
        return (struct computed_declaration_option){};
    struct slice text = slice_trim(value_text.value);
    if (slice_equal_ignore_case(text, TEXT("")) || slice_equal_ignore_case(text, TEXT("none"))
        || slice_equal_ignore_case(text, TEXT("unset")) || slice_equal_ignore_case(text, TEXT("initial")))
        return motion_empty_anim(is_exit);
    struct animations_option parsed = motion_named_animations(plan, text);
    if (!parsed.some)
        return (struct computed_declaration_option){};
    struct animations animations = parsed.value;
    if (!animations.value.count)
        return motion_empty_anim(is_exit);
    struct anim_entry_list entries = {};
    EACH (anim, animations.value) {
        if (anim->name.length > UINT16_MAX)
            return (struct computed_declaration_option){};
        if (anim->keyframes.value.count > MAX_KEYFRAMES)
            return (struct computed_declaration_option){};
        if (is_exit && (anim->paused || !isfinite(animation_end_time(anim))))
            return (struct computed_declaration_option){};
        uint8_t direction = anim->direction;
        uint8_t fill_mode = anim->fill;
        if (direction > 3 || fill_mode > 3)
            return (struct computed_declaration_option){};
        struct f32_option duration = motion_finite(anim->duration * 1000.0);
        if (!duration.some)
            return (struct computed_declaration_option){};
        struct f32_option delay = motion_finite(anim->delay * 1000.0);
        if (!delay.some)
            return (struct computed_declaration_option){};
        bool infinite = anim->iterations == INFINITY;
        float iterations = 0.0f;
        if (!infinite) {
            struct f32_option count = motion_finite(anim->iterations);
            if (!count.some)
                return (struct computed_declaration_option){};
            iterations = count.value;
        }
        // Reject negative values even when they round to negative zero.
        if (anim->duration < 0.0 || anim->iterations < 0.0)
            return (struct computed_declaration_option){};
        struct anim_easing_option easing = motion_convert_easing(&anim->easing);
        if (!easing.some)
            return (struct computed_declaration_option){};
        struct anim_stop_list stops = {};
        float prev_offset = 0.0f;
        EACH (frame, anim->keyframes.value) {
            float offset = (float)frame->offset;
            if (!(offset >= prev_offset && offset <= 1.0f) || frame->transform.some)
                return (struct computed_declaration_option){};
            prev_offset = offset;
            struct anim_easing_option stop_easing = {};
            if (frame->easing.some) {
                stop_easing = motion_convert_easing(&frame->easing.value);
                if (!stop_easing.some)
                    return (struct computed_declaration_option){};
            }
            struct anim_stop stop = {.offset = float_bits(offset), .easing = stop_easing};
            EACH (pair, frame->values) {
                const struct motion_property_value *val = &pair->second;
                switch (pair->first) {
                case PROPERTY_PROPERTY_OPACITY: {
                    struct f32_option opacity = motion_finite(val->x);
                    if (!opacity.some)
                        return (struct computed_declaration_option){};
                    stop.opacity =
                        (struct u32_option){true, float_bits(fminf(fmaxf(opacity.value, 0.0f), 1.0f))};
                    break;
                }
                case PROPERTY_PROPERTY_TRANSLATE: {
                    double parts[4] = {val->x, val->y, val->z, val->w};
                    struct u32_x4 coords = {};
                    for (uint32_t i = 0; i < 4; i++) {
                        struct f32_option part = motion_finite(parts[i]);
                        if (!part.some)
                            return (struct computed_declaration_option){};
                        coords.at[i] = float_bits(part.value);
                    }
                    stop.translate = (struct u32_x4_option){true, coords};
                    break;
                }
                case PROPERTY_PROPERTY_SCALE: {
                    struct f32_option x = motion_finite(val->x);
                    if (!x.some)
                        return (struct computed_declaration_option){};
                    struct f32_option y = motion_finite(val->y);
                    if (!y.some)
                        return (struct computed_declaration_option){};
                    stop.scale = (struct u32_x2_option){true, {{float_bits(x.value), float_bits(y.value)}}};
                    break;
                }
                case PROPERTY_PROPERTY_ROTATE: {
                    struct f32_option angle = motion_finite(val->x);
                    if (!angle.some)
                        return (struct computed_declaration_option){};
                    stop.rotate = (struct u32_option){true, float_bits(angle.value)};
                    break;
                }
                case PROPERTY_PROPERTY_BACKGROUND_COLOR: {
                    uint32_t light = motion_from_be_bytes(motion_property_value_to_rgba8(*val));
                    uint32_t dark = light;
                    EACH (dark_pair, frame->dark) {
                        if (dark_pair->first == PROPERTY_PROPERTY_BACKGROUND_COLOR) {
                            dark = motion_from_be_bytes(motion_property_value_to_rgba8(dark_pair->second));
                            break;
                        }
                    }
                    stop.background = (struct u32_x2_option){true, {{light, dark}}};
                    break;
                }
                default:
                    return (struct computed_declaration_option){};
                }
            }
            PUSH(&stops, stop);
        }
        struct anim_entry entry = {
            .name = anim->name,
            .duration_ms = float_bits(duration.value),
            .delay_ms = float_bits(delay.value),
            .iterations = float_bits(iterations),
            .infinite = infinite,
            .paused = anim->paused,
            .direction = direction,
            .fill_mode = fill_mode,
            .easing = easing.value,
            .stops = stops,
        };
        PUSH(&entries, entry);
    }
    return (struct computed_declaration_option){
        true,
        {.kind = COMPUTED_DECLARATION_KEYFRAME_ANIMS, .keyframe_anims = anim_list_new(entries, is_exit)},
    };
}
