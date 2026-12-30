// engine/core-plan/src/presentation.rs
#include "shared.h"

static bool presentation_rotation_on_node_with(
    const struct plan *p, const struct nodes_row *node, enum admission_host host,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    bool calls);

// The one SELECT that the rotation checks of this program take.
enum : uint32_t { ROTATION_SELECT = 32787 };

static const struct rotation_checks ROTATION_CHECKS = {presentation_rotation_on_node_with, nullptr};
const struct rotation_checks ROTATION_PHOTO_CHECKS = {presentation_rotation_on_node_with,
                                                      presentation_photo_rotation};

// presentation.rs:51-53
bool presentation_hears_pan(const struct plan *plan) {
    EACH (handler, plan->handlers) {
        if (handler->event == EVENT_KIND_PAN)
            return true;
    }
    return false;
}

// presentation.rs:55-62
bool presentation_owns_drag(const struct plan *plan, const struct nodes_row *node) {
    if (presentation_may_have_gesture(plan, node))
        return true;
    struct bindings_row_list bindings = sites_node_bindings(plan, node);
    EACH (b, bindings) {
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_REORDER_FOR)
            || bindings_row_is_prop(*b, GENERATED_PROP_ID_HEIGHT_DRAG_FOR)
            || bindings_row_is_prop(*b, GENERATED_PROP_ID_TRANSFORM_DRAG_FOR))
            return true;
    }
    return false;
}

// presentation.rs:84-98
struct paint_unit paint_unit_rotation_checks(uint32_t select, bool photo, struct paint_unit self) {
    if (select != ROTATION_SELECT)
        UNREACHABLE("rotation checks for a SELECT that the program does not have");
    self.rotation = photo ? &ROTATION_PHOTO_CHECKS : &ROTATION_CHECKS;
    return self;
}

// presentation.rs:100-103
struct paint_unit paint_unit_with_scale_origin(struct paint_unit self) {
    self.scale_origin = presentation_scale_origin;
    return self;
}

// The rotation bindings of a node that share one style.
static struct bindings_row_list rotation_styled(struct bindings_row_list bindings,
                                                enum generated_style_id style) {
    struct bindings_row_list out = {};
    EACH (b, bindings) {
        if (bindings_row_is_style(*b, style))
            PUSH(&out, *b);
    }
    return out;
}

// Whether a transition of the node sets the planar rotation (bit 128).
static bool rotation_by_transition(const struct plan *p, const struct nodes_row *node,
                                   struct computed_declaration_option (*parse)(const struct plan *,
                                                                               struct bindings_row,
                                                                               const struct plan_value *)) {
    struct bindings_row_list bindings = sites_node_bindings(p, node);
    EACH (b, bindings) {
        if (!bindings_row_is_style(*b, GENERATED_STYLE_ID_TRANSITION))
            continue;
        struct presentation_presentation policy = {};
        if (presentation_presentation_css(&policy, p, *b, parse, true) && (policy.transitions & 128) != 0)
            return true;
    }
    return false;
}

// presentation.rs:144-190
// Literals pair in declaration order. A computed rotation needs the mount's sole operand and a
// type check in that mount's scope.
static bool presentation_rotation_on_node_with(
    const struct plan *p, const struct nodes_row *node, enum admission_host host,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    bool calls) {
    bool planar = host == ADMISSION_HOST_APP_KIT || host == ADMISSION_HOST_ANDROID_CANVAS;
    if (!planar) {
        struct dataset_key_option gesture = presentation_gesture_owner(p, node);
        if (!gesture.some)
            return false;
        planar = gesture.value != DATASET_KEY_ABSENT || rotation_by_transition(p, node, parse);
    }
    struct bindings_row_list bindings = sites_node_bindings(p, node);
    struct bindings_row_list axes = rotation_styled(bindings, GENERATED_STYLE_ID_ROTATE_AXIS);
    struct bindings_row_list angle_list = rotation_styled(bindings, GENERATED_STYLE_ID_ROTATE);
    uint32_t next_axis = 0;
    bool computed = false;
    for (uint32_t index = 0; index < angle_list.count; index++) {
        const struct bindings_row *angle = &angle_list.at[index];
        if (next_axis == axes.count)
            return false;
        struct bindings_row axis = axes.at[next_axis++];
        if (!u8_list_equal(plan_code_at(p, axis.expr), plan_code_at(p, angle->expr)))
            return false;
        struct angles_option domain = presentation_angles(p, *angle, planar);
        if (!domain.some)
            return false;
        bool degrees = domain.value == ANGLES_DEGREES;
        bool literal = computed_literal_value(p, *angle).some;
        computed = computed || !literal;
        if (computed && index != 0)
            return false;
        bool needs_scope =
            degrees || host != ADMISSION_HOST_APP_KIT
            || ((ROTATION_SELECT & LINKS_GUARD_CALLS) != 0 && computed_inline_guard_calls(p, *angle));
        if (computed && needs_scope && !code_scalar_scalar_choice(p, node->arm, *angle, calls, degrees))
            return false;
    }
    return next_axis == axes.count;
}

// presentation.rs:192-200
struct size_option presentation_slop_edge(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_HIT_SLOP_TOP:
        return (struct size_option){true, 0};
    case GENERATED_STYLE_ID_HIT_SLOP_RIGHT:
        return (struct size_option){true, 1};
    case GENERATED_STYLE_ID_HIT_SLOP_BOTTOM:
        return (struct size_option){true, 2};
    case GENERATED_STYLE_ID_HIT_SLOP_LEFT:
        return (struct size_option){true, 3};
    default:
        return (struct size_option){};
    }
}

// presentation.rs:204-218
// These declarations need a plan-wide presentation policy. Each mounted row supplies its rotation
// directly from paint.
bool presentation_resolves_policy(struct bindings_row b) {
    struct generated_style_id_option id = bindings_row_style_id(b);
    if (!id.some)
        return bindings_row_is_prop(b, GENERATED_PROP_ID_HEIGHT_DRAG_FOR)
               || bindings_row_is_prop(b, GENERATED_PROP_ID_TRANSFORM_DRAG_FOR);
    enum generated_style_id style = id.value;
    return presentation_slop_edge(style).some || style == GENERATED_STYLE_ID_CORNER_SHAPE
           || style == GENERATED_STYLE_ID_SCROLL_BEHAVIOR || style == GENERATED_STYLE_ID_TOUCH_ACTION
           || style == GENERATED_STYLE_ID_TRANSITION || style == GENERATED_STYLE_ID_LAYOUT_TRANSITION
           || style == GENERATED_STYLE_ID_TRANSFORM_ORIGIN;
}

// presentation.rs:222-230
// Dynamic paint resolves token names before parsing. In a decoded plan, a token named "1turn" could
// move a container admitted for an identity pose.
struct f32_x3_f32_pair_option presentation_rotation_value(const struct plan *plan,
                                                          const struct plan_value *value) {
    if (value->kind == PLAN_VALUE_STR && theme_any_token(plan, value->str).some)
        return (struct f32_x3_f32_pair_option){};
    return paint_rotation(value);
}

// presentation.rs:233-239
// Signed degrees for a literal rotation on AppKit or the Android canvas.
struct f32_option presentation_planar_rotation(const struct plan *plan, struct bindings_row binding) {
    if (!paint_rotates(binding))
        return (struct f32_option){};
    struct plan_value_option value = computed_literal_value(plan, binding);
    if (!value.some)
        return (struct f32_option){};
    struct f32_x3_f32_pair_option rotation = presentation_rotation_value(plan, &value.value);
    if (!rotation.some)
        return (struct f32_option){};
    return presentation_planar_degrees(rotation.value);
}

// presentation.rs:242-244
// Affine presenters turn a negative z axis into the opposite angle.
struct f32_option presentation_planar_degrees(struct f32_x3_f32_pair arg0) {
    if (arg0.first.at[0] != 0.0f || arg0.first.at[1] != 0.0f)
        return (struct f32_option){};
    return (struct f32_option){true, arg0.first.at[2] < 0.0f ? -arg0.second : arg0.second};
}

// presentation.rs:254-257
bool css_list_compatible(const struct css_list *self, const struct css_list *other) {
    if (self->value.count != other->value.count)
        return false;
    for (uint32_t i = 0; i < self->value.count; i++) {
        if (self->value.at[i].first != other->value.at[i].first
            || self->value.at[i].second.delay != other->value.at[i].second.delay)
            return false;
    }
    return true;
}

// The bit index of a single set bit: trailing_zeros of a transition bit (1, 2, 4, 8, …).
static uint32_t transition_bit_index(uint32_t bit) {
    uint32_t index = 0;
    while (((bit >> index) & 1) == 0)
        index++;
    return index;
}

// presentation.rs:259-268
void css_list_apply(const struct css_list *self, struct presentation_presentation *policy) {
    for (uint32_t i = 0; i < self->value.count; i++) {
        const struct u32_transition_timing_pair *pair = &self->value.at[i];
        switch (pair->first) {
        case 64:
            policy->background = pair->second;
            break;
        case 128:
            policy->rotate = pair->second;
            break;
        default:
            policy->timing.at[transition_bit_index(pair->first)] = pair->second;
            break;
        }
        policy->transitions |= pair->first;
    }
}

// A later declaration for the same bit replaces the earlier timing.
static void timings_insert(struct u32_transition_timing_pair_list *timings, uint32_t bit,
                           struct transition_timing timing) {
    EACH (pair, *timings) {
        if (pair->first == bit) {
            pair->second = timing;
            return;
        }
    }
    PUSH(timings, ((struct u32_transition_timing_pair){bit, timing}));
}

static int timing_pair_by_bit(const void *a, const void *b) {
    return u32_transition_timing_pair_compare(a, b);
}

// presentation.rs:271-291
struct computed_declaration_option presentation_css_declaration(const struct plan *arg0,
                                                                struct bindings_row arg1,
                                                                const struct plan_value *value) {
    (void)arg0;
    (void)arg1;
    struct computed_declaration_option out = {};
    struct slice_option text = presentation_transition_text(value);
    if (!text.some)
        return out;
    struct transitions rows = {};
    struct parse_error error;
    if (!transitions_parse(text.value, &rows, &error))
        return out;
    struct u32_transition_timing_pair_list timings = {};
    EACH (row, rows.value) {
        if (row->property.kind != TRANSITION_PROPERTY_PROPERTY)
            return out;
        uint32_t bit = 0;
        switch (row->property.property) {
        case PROPERTY_PROPERTY_SCALE:
            bit = 1;
            break;
        case PROPERTY_PROPERTY_OPACITY:
            bit = 2;
            break;
        case PROPERTY_PROPERTY_TRANSLATE:
            bit = 4;
            break;
        case PROPERTY_PROPERTY_HEIGHT:
            bit = 8;
            break;
        case PROPERTY_PROPERTY_BACKGROUND_COLOR:
            bit = 64;
            break;
        case PROPERTY_PROPERTY_ROTATE:
            bit = 128;
            break;
        default:
            // The box of an `svg` leaves these to its drawing. `names_svg` finds them on other boxes.
            if (property_property_is_svg(row->property.property))
                continue;
            return out;
        }
        struct transition_timing_option timing = presentation_presentation_timing(row);
        if (!timing.some)
            return out;
        timings_insert(&timings, bit, timing.value);
    }
    SORT(&timings, timing_pair_by_bit);
    out.some = true;
    out.value.kind = COMPUTED_DECLARATION_TRANSITION;
    out.value.transition.value = timings;
    return out;
}

static bool presentation_is_svg_property(void *context, enum property_property property) {
    (void)context;
    return property_property_is_svg(property);
}

// presentation.rs:294-296
// Whether a list that the binding can choose names a value of a drawing.
bool presentation_names_svg(const struct plan *plan, struct bindings_row binding) {
    return presentation_names(plan, binding, presentation_is_svg_property, nullptr);
}

struct presentation_names_state {
    bool (*wanted)(void *context, enum property_property);
    void *context;
    bool named;
};

static bool presentation_names_add(void *raw, struct plan_value value) {
    struct presentation_names_state *state = raw;
    struct slice_option text = presentation_transition_text(&value);
    if (!text.some)
        return false;
    struct transitions list = {};
    struct parse_error error;
    if (!transitions_parse(text.value, &list, &error))
        return false;
    EACH (row, list.value) {
        if (row->property.kind == TRANSITION_PROPERTY_PROPERTY
            && state->wanted(state->context, row->property.property)) {
            state->named = true;
            break;
        }
    }
    return true;
}

// presentation.rs:305-316
bool presentation_names(const struct plan *plan, struct bindings_row binding,
                        bool (*wanted)(void *context, enum property_property), void *context) {
    struct presentation_names_state state = {wanted, context, false};
    code_binding_closed_values(plan, binding, presentation_names_add, &state);
    return state.named;
}

// presentation.rs:319-321
bool presentation_presentation_styled(struct presentation_presentation self) {
    return self.continuous || self.touch != 0 || self.transitions != 0 || self.target;
}

// presentation.rs:323-338
struct transition_timing_option presentation_presentation_timing(const struct transition *row) {
    struct native_timing_option native = transition_native(row);
    if (!native.some)
        return (struct transition_timing_option){};
    struct native_timing t = native.value;
    return (struct transition_timing_option){
        true,
        {t.curve, t.duration, t.delay, t.stiffness, t.damping, t.mass, t.points.at[0], t.points.at[1],
         t.points.at[2], t.points.at[3]},
    };
}

// presentation.rs:340-348
bool presentation_presentation_layout_transition(struct presentation_presentation *self, struct slice text) {
    struct transitions rows = {};
    struct parse_error error;
    if (!transitions_parse(text, &rows, &error))
        return false;
    self->transitions &= ~16u;
    const struct transition *row = transitions_matching(&rows, PROPERTY_PROPERTY_LAYOUT);
    if (row) {
        struct transition_timing_option timing = presentation_presentation_timing(row);
        if (!timing.some)
            return false;
        self->layout = timing.value;
        self->transitions |= 16;
    }
    return true;
}

struct presentation_css_state {
    const struct plan *plan;
    struct bindings_row b;
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *);
    bool choices;
    bool has_first;
    struct css_list first;
};

static bool presentation_css_add(void *raw, struct plan_value value) {
    struct presentation_css_state *state = raw;
    struct slice_option text = presentation_transition_text(&value);
    if (!text.some)
        return false;
    if (slice_is(text.value, "none"))
        return true;
    struct computed_declaration_option parsed = state->parse(state->plan, state->b, &value);
    if (!parsed.some || parsed.value.kind != COMPUTED_DECLARATION_TRANSITION)
        return false;
    struct css_list list = parsed.value.transition;
    if (!state->has_first) {
        state->first = list;
        state->has_first = true;
        return true;
    }
    return css_list_compatible(&state->first, &list)
           && (state->choices || css_list_equal(&state->first, &list));
}

// presentation.rs:350-372
bool presentation_presentation_css(struct presentation_presentation *self, const struct plan *plan,
                                   struct bindings_row b,
                                   struct computed_declaration_option (*parse)(const struct plan *,
                                                                               struct bindings_row,
                                                                               const struct plan_value *),
                                   bool choices) {
    struct presentation_css_state state = {plan, b, parse, choices, false, {}};
    if (!code_binding_closed_values(plan, b, presentation_css_add, &state))
        return false;
    self->transitions &= 16;
    if (state.has_first)
        css_list_apply(&state.first, self);
    return true;
}

struct presentation_layout_state {
    bool has_first;
    uint32_t bits;
    struct transition_timing layout;
};

static bool presentation_layout_add(void *raw, struct plan_value value) {
    struct presentation_layout_state *state = raw;
    struct slice_option text = presentation_transition_text(&value);
    if (!text.some)
        return false;
    if (slice_is(text.value, "none"))
        return true;
    struct presentation_presentation arm = {};
    if (!presentation_presentation_layout_transition(&arm, text.value))
        return false;
    if (state->has_first) {
        arm.layout.duration = state->layout.duration;
        if (arm.transitions != state->bits || !transition_timing_equal(&arm.layout, &state->layout))
            return false;
    } else {
        state->has_first = true;
        state->bits = arm.transitions;
        state->layout = arm.layout;
    }
    return true;
}

// presentation.rs:374-449
bool presentation_presentation_style(struct presentation_presentation *self, const struct plan *plan,
                                     struct bindings_row b,
                                     struct computed_declaration_option (*parse)(const struct plan *,
                                                                                 struct bindings_row,
                                                                                 const struct plan_value *)) {
    struct generated_style_id_option style = generated_style_id_from_bit(b.id);
    if (!style.some)
        return false;
    enum generated_style_id id = style.value;
    struct size_option edge = presentation_slop_edge(id);
    if (edge.some) {
        struct plan_value_option literal = computed_literal_value(plan, b);
        if (!literal.some)
            return false;
        float length = 0;
        if (literal.value.kind == PLAN_VALUE_NUMBER) {
            length = (float)literal.value.number;
        } else {
            if (literal.value.kind != PLAN_VALUE_STR)
                return false;
            struct f32_option parsed = computed_parse_pixel_length_open(literal.value.str);
            if (!parsed.some)
                return false;
            length = parsed.value;
        }
        if (!isfinite(length))
            return false;
        self->slop.at[edge.value] = fmaxf(length, 0.0f);
        return true;
    }
    if (id == GENERATED_STYLE_ID_TRANSITION) {
        if (!parse)
            return false;
        return presentation_presentation_css(self, plan, b, parse, true);
    }
    struct slice_option literal = bindings_row_direct_text(b, plan);
    if (id == GENERATED_STYLE_ID_LAYOUT_TRANSITION) {
        if (literal.some)
            return presentation_presentation_layout_transition(self, literal.value);
        struct presentation_layout_state state = {};
        if (!code_closed_values(plan, b, presentation_layout_add, &state))
            return false;
        self->layout = state.layout;
        self->transitions = (self->transitions & ~16u) | state.bits;
        return true;
    }
    if (!literal.some)
        return false;
    struct slice text = literal.value;
    switch (id) {
    case GENERATED_STYLE_ID_SCROLL_BEHAVIOR:
        if (slice_is(text, "smooth"))
            self->smooth_scroll = true;
        else if (slice_is(text, "auto"))
            self->smooth_scroll = false;
        else
            return false;
        break;
    case GENERATED_STYLE_ID_TOUCH_ACTION:
        if (slice_is(text, "auto"))
            self->touch = 0;
        else if (slice_is(text, "none"))
            self->touch = 1;
        else if (slice_is(text, "pan-x"))
            self->touch = 2;
        else if (slice_is(text, "pan-y"))
            self->touch = 3;
        // Pans take the bits in between.
        else if (slice_is(text, "manipulation"))
            self->touch = 32;
        else
            return false;
        break;
    case GENERATED_STYLE_ID_CORNER_SHAPE:
        if (slice_is(text, "squircle") || slice_is(text, "-exact-continuous"))
            self->continuous = true;
        else if (slice_is(text, "round"))
            self->continuous = false;
        else
            return false;
        break;
    default:
        return false;
    }
    return true;
}
