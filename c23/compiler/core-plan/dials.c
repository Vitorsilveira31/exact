// engine/core-plan/src/dials.rs
#include "core-plan.h"

// dials.rs:64-67
struct wide_option dials_dial_at(const struct dials_dial *self, struct u64_list values) {
    if (self->first >= values.count)
        return (struct wide_option){};
    return (struct wide_option){true, formula_at(&self->second, bits_double(values.at[self->first]))};
}

// dials.rs:71-78
struct u8_list dials_dialed_dials(const struct dials_dialed *self) {
    struct u8_list out = {};
    EACH (pair, self->colours)
        PUSH(&out, pair->second.first);
    EACH (ramp, self->ramps)
        EACH (stop, ramp->stops)
            if (stop->second.kind == DIALS_STOP_DIAL)
                PUSH(&out, stop->second.dial.first);
    return out;
}

// dials.rs:80-82
uint8_t dials_dialed_set(const struct dials_dialed *self) {
    uint8_t set = 0;
    struct u8_list dials = dials_dialed_dials(self);
    EACH (dial, dials)
        set |= dials_dial_set(*dial);
    return set;
}

// dials.rs:84-86
bool dials_dialed_follows(const struct dials_dialed *self, bool (*changed)(void *context, uint8_t),
                          void *context) {
    struct u8_list dials = dials_dialed_dials(self);
    EACH (dial, dials)
        if (changed(context, *dial))
            return true;
    return false;
}

// Gives the colours of a declaration in the order of `colours`, and fills those of the dials that
// follow a value.
struct fill_state {
    const struct dials_dialed *self;
    struct u64_list values;
    size_t next;
    uint8_t place;
};

static void fill_colour(void *context, uint32_t *colour) {
    struct fill_state *state = context;
    const struct u8_dials_dial_pair_list *colours = &state->self->colours;
    if (state->next < colours->count && colours->at[state->next].first == state->place) {
        struct wide_option value = dials_dial_at(&colours->at[state->next].second, state->values);
        state->next++;
        if (value.some)
            *colour = rgba8_packed(wide_srgb8(&value.value));
    }
    state->place++;
}

// dials.rs:89-109
struct computed_declaration dials_dialed_fill(const struct dials_dialed *self,
                                              const struct computed_declaration *declaration,
                                              struct u64_list values) {
    struct computed_declaration filled = computed_declaration_clone(declaration);
    struct fill_state state = {self, values, 0, 0};
    dials_colours(&filled, fill_colour, &state);
    if (filled.kind == COMPUTED_DECLARATION_GRADIENT && filled.gradient) {
        OWN(&filled.gradient, linear_fill_clone(filled.gradient));
        struct linear_fill *fill = filled.gradient;
        EACH (ramp, self->ramps) {
            struct u32_x2_list_option baked = ramp_at(ramp, values);
            struct linear_fill *layer = linear_fill_layer_mut(fill, ramp->layer);
            if (layer && baked.some)
                layer->ramps.at[ramp->dark] = baked.value;
        }
    }
    return filled;
}

// dials.rs:113-123
struct u32_x2_list_option ramp_at(const struct ramp *self, struct u64_list values) {
    struct f32_wide_pair_list stops = {};
    EACH (stop, self->stops) {
        struct wide colour = {};
        if (stop->second.kind == DIALS_STOP_FIXED) {
            colour = stop->second.fixed;
        } else {
            struct wide_option at = dials_dial_at(&stop->second.dial, values);
            if (!at.some)
                return (struct u32_x2_list_option){};
            colour = at.value;
        }
        PUSH(&stops, {bits_float(stop->first), colour});
    }
    return ramp_baked(stops, self->how, MAX_RAMP);
}

// dials.rs:127-175
bool dials_has_colour(struct paint_field field) {
    switch (field.kind) {
    case PAINT_FIELD_BACKGROUND:
    case PAINT_FIELD_BORDER:
    case PAINT_FIELD_FILL:
    case PAINT_FIELD_STROKE:
    case PAINT_FIELD_TINT:
    case PAINT_FIELD_ACCENT_COLOR:
    case PAINT_FIELD_CARET_COLOR:
    case PAINT_FIELD_GLASS_TINT:
    case PAINT_FIELD_PRESS_BACKGROUND_COLOR:
    case PAINT_FIELD_SYMBOL_PALETTE:
    case PAINT_FIELD_SHADOWS:
    case PAINT_FIELD_GRADIENT:
    case PAINT_FIELD_FOREGROUND_BLUR:
        return true;
    case PAINT_FIELD_OBJECT_FIT:
    case PAINT_FIELD_SYMBOL_RENDERING:
    case PAINT_FIELD_Z_INDEX:
    case PAINT_FIELD_OPACITY:
    case PAINT_FIELD_PRESS_HAPTIC:
    case PAINT_FIELD_POSITION_AREA:
    case PAINT_FIELD_TRANSLATE:
    case PAINT_FIELD_TRANSLATE_PERCENT:
    case PAINT_FIELD_TRANSLATE_Z:
    case PAINT_FIELD_SCALE:
    case PAINT_FIELD_ROTATE:
    case PAINT_FIELD_TRANSITION:
    case PAINT_FIELD_TRANSFORM_ORIGIN:
    case PAINT_FIELD_COLOR_SCHEME:
    case PAINT_FIELD_FONT_SMOOTHING:
    case PAINT_FIELD_SCROLL_EDGE_EFFECT:
    case PAINT_FIELD_SCROLL_EDGE_HIDDEN:
    case PAINT_FIELD_PRESS_OPACITY:
    case PAINT_FIELD_PRESS_OPACITY_TO:
    case PAINT_FIELD_PRESS_SCALE:
    case PAINT_FIELD_ANIMATION:
    case PAINT_FIELD_EXIT_ANIMATION:
    case PAINT_FIELD_ANIMATION_TIMELINE:
    case PAINT_FIELD_ANIMATION_RANGE:
    case PAINT_FIELD_TIMELINE_SCOPE:
    case PAINT_FIELD_SCROLL_TIMELINE_NAME:
    case PAINT_FIELD_SCROLL_TIMELINE_AXIS:
    case PAINT_FIELD_DRAG_TIMELINE:
    case PAINT_FIELD_CURSOR:
    case PAINT_FIELD_STROKE_DASHARRAY:
    case PAINT_FIELD_CORNER:
    case PAINT_FIELD_VECTOR_METRIC:
        return false;
    }
    UNREACHABLE("dials_has_colour: a paint field outside the enum");
}

static void visit_pair(void (*visit)(void *context, uint32_t *), void *context, struct u32_x2 *pair) {
    visit(context, &pair->at[0]);
    visit(context, &pair->at[1]);
}

// dials.rs:179-233
void dials_colours(struct computed_declaration *declaration, void (*visit)(void *context, uint32_t *),
                   void *context) {
    switch (declaration->kind) {
    case COMPUTED_DECLARATION_PAINT: {
        struct paint_op *op = &declaration->paint;
        if (!dials_has_colour(op->field))
            break;
        switch (op->value.kind) {
        case PAINT_VALUE_PAIR:
            visit_pair(visit, context, &op->value.pair);
            break;
        case PAINT_VALUE_ACCENT:
            visit_pair(visit, context, &op->value.accent);
            break;
        case PAINT_VALUE_NONE:
        case PAINT_VALUE_CURRENT:
        case PAINT_VALUE_ORIGIN:
        case PAINT_VALUE_ROTATION:
        case PAINT_VALUE_FIT:
        case PAINT_VALUE_INDEX:
        case PAINT_VALUE_OPACITY:
        case PAINT_VALUE_ROLE:
        case PAINT_VALUE_ACCENT_ROLE:
        case PAINT_VALUE_POINTS:
        case PAINT_VALUE_EM:
        case PAINT_VALUE_REM:
        case PAINT_VALUE_PERCENT:
        case PAINT_VALUE_CONCENTRIC:
            break;
        }
        break;
    }
    case COMPUTED_DECLARATION_PLACEHOLDER_COLOUR:
        visit_pair(visit, context, &declaration->placeholder_colour);
        break;
    case COMPUTED_DECLARATION_PALETTE:
        declaration->palette = u32_x3_list_clone(declaration->palette);
        EACH (colours, declaration->palette) {
            visit(context, &colours->at[0]);
            visit(context, &colours->at[1]);
        }
        break;
    case COMPUTED_DECLARATION_SHADOWS: {
        struct core_plan_shadows_shadow_layer_list *layers = shadow_list_layers_mut(&declaration->shadows);
        EACH (layer, *layers) {
            switch (layer->colour.kind) {
            case SHADOW_COLOUR_CURRENT:
                break;
            case SHADOW_COLOUR_FIXED:
                visit(context, &layer->colour.fixed);
                break;
            case SHADOW_COLOUR_PAIR:
                visit_pair(visit, context, &layer->colour.pair);
                break;
            }
        }
        break;
    }
    case COMPUTED_DECLARATION_SET:
        if (declaration->set.kind == VALUE_STYLE_VALUE_COLOR)
            visit(context, &declaration->set.color);
        else if (declaration->set.kind == VALUE_STYLE_VALUE_COLOR_PAIR)
            visit_pair(visit, context, &declaration->set.color_pair);
        break;
    // A keyframe is folded once, so the compiler refuses a dial's colour in one.
    case COMPUTED_DECLARATION_CLEAR:
    case COMPUTED_DECLARATION_EMPTY_SHADOW:
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    case COMPUTED_DECLARATION_DASHES:
#endif
    case COMPUTED_DECLARATION_GRADIENT:
    case COMPUTED_DECLARATION_EMPTY_ANIM:
    case COMPUTED_DECLARATION_TRANSITION:
    case COMPUTED_DECLARATION_KEYFRAME_ANIMS:
    case COMPUTED_DECLARATION_TIMELINE:
    case COMPUTED_DECLARATION_MODED:
    case COMPUTED_DECLARATION_INVALID:
    case COMPUTED_DECLARATION_MALFORMED_HEIGHT:
        break;
    }
}

// The context of the closure that reads the inks in a batch of the theme.
struct inks_read_call {
    const struct plan *p;
    const struct core_plan_links *links;
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *);
};

static struct inks inks_read_batch(void *context) {
    const struct inks_read_call *call = context;
    return inks_read(call->p, call->links, call->parse);
}

// dials.rs:246-255
struct inks *inks_of(const struct plan *p, const struct core_plan_links *links) {
    if (!plan_has_dials(p))
        return nullptr;
    if (!links->styles)
        return BOX((struct inks){});
    struct inks_read_call call = {p, links, links->styles->parse};
    return BOX(theme_in_batch_inks(links, p, inks_read_batch, &call));
}

// dials.rs:257-268
struct inks inks_read(const struct plan *p, const struct core_plan_links *links,
                      struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                                  const struct plan_value *)) {
    struct size_moded_box_pair_list tokens = {};
    struct slice_option_list texts = modes_ink_texts(p);
    for (size_t at = 0; at < texts.count; at++) {
        if (!texts.at[at].some)
            continue;
        struct plan_value text = plan_value_str(texts.at[at].value);
        struct computed_declaration_option parsed = parse(p, INK, &text);
        if (parsed.some && parsed.value.kind == COMPUTED_DECLARATION_MODED)
            PUSH(&tokens, {at, parsed.value.moded});
    }
    return (struct inks){tokens, dials_hovers(p, links)};
}

// dials.rs:271-283
struct u16_list inks_fill(const struct inks *self, struct modes *modes,
                          bool (*changed)(void *context, uint8_t), void *context) {
    struct u16_list tokens = {};
    EACH (ink, self->tokens) {
        struct dials_dialed *dial = FIRST(ink->second->dials);
        if (!dial || !dials_dialed_follows(dial, changed, context))
            continue;
        struct computed_declaration value = dials_dialed_fill(dial, &ink->second->values.at[0], modes->dials);
        if (value.kind != COMPUTED_DECLARATION_SET)
            continue;
        modes->inks.at[ink->first] = value.set;
        PUSH(&tokens, (uint16_t)((ink->first >> modes->bits) + 1));
    }
    return tokens;
}

// The context of the closure that reads the hovers in a batch of the theme.
struct hovers_call {
    const struct plan *p;
    const struct core_plan_links *links;
};

static struct u32_u8_map hovers_batch(void *context) {
    const struct hovers_call *call = context;
    return dials_hovers(call->p, call->links);
}

// dials.rs:287-305
struct u32_u8_map dials_hovers(const struct plan *p, const struct core_plan_links *links) {
#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
    if (!links->styles)
        return (struct u32_u8_map){};
    struct looks_option looks = looks_new(p, links->styles->parse);
    if (!looks.some)
        return (struct u32_u8_map){};
    return hovers_of(p, &looks.value);
#else
    (void)p;
    (void)links;
    return (struct u32_u8_map){};
#endif
}

// dials.rs:308-310
struct u64_list dials_initial(const struct plan *p) {
    struct u64_list out = {};
    EACH (dial, p->dials)
        PUSH(&out, double_bits(dial->initial));
    return out;
}

// The new values of the dials, against the old ones: whether a dial changed.
struct stage_changed {
    struct u64_list *next;
    struct u64_list *before;
};

static bool stage_changed_at(void *context, uint8_t dial) {
    struct stage_changed *changed = context;
    bool in_next = dial < changed->next->count;
    bool in_before = dial < changed->before->count;
    if (in_next != in_before)
        return true;
    return in_next && changed->next->at[dial] != changed->before->at[dial];
}

static bool stage_token_listed(void *context, uint16_t token) {
    const struct u16_list *tokens = context;
    for (uint32_t i = 0; i < tokens->count; i++)
        if (tokens->at[i] == token)
            return true;
    return false;
}

// The paint and the hovers that a change of the dials reaches.
struct stage_reads {
    const struct plan *p;
    struct paint_rows *paint;
    const struct inks *inks;
    uint8_t dials;
    struct stage_changed *changed;
};

static bool stage_paint_reads(void *context, uint32_t declaration,
                              const struct properties_properties *properties, uint8_t mode) {
    struct stage_reads *reads = context;
    if (reads->paint
        && paint_rows_follows(reads->paint, reads->p, declaration, properties, mode, stage_changed_at,
                              reads->changed))
        return true;
    uint8_t *read = u32_u8_map_get(reads->inks->hovers, declaration);
    return read && (*read & reads->dials) != 0;
}

// dials.rs:313-348
bool dials_stage(const struct plan *p, struct core_turn *turn, const struct inks *inks,
                 struct paint_rows *paint, struct f64_option (*value)(void *context, uint32_t), void *context,
                 struct core_fault *error) {
    struct u64_list before = u64_list_clone(core_turn_modes(turn)->dials);
    struct u64_list next = {};
    uint32_t count = p->dials.count < before.count ? p->dials.count : before.count;
    for (uint32_t i = 0; i < count; i++) {
        struct f64_option v = value(context, p->dials.at[i].value);
        bool finite = v.some && isfinite(v.value);
        PUSH(&next, finite ? double_bits(v.value) : before.at[i]);
    }
    if (u64_list_equal(next, before))
        return true;
    struct stage_changed changed = {&next, &before};
    struct modes modes = modes_clone(core_turn_modes(turn));
    modes.dials = u64_list_clone(next);
    struct u16_list tokens = inks_fill(inks, &modes, stage_changed_at, &changed);
    uint8_t dials = 0;
    for (size_t dial = 0; dial < next.count && dial <= UINT8_MAX; dial++)
        if (stage_changed_at(&changed, dial))
            dials |= dials_dial_set(dial);
    struct stage_reads reads = {p, paint, inks, dials, &changed};
    return core_turn_set_dials(turn, modes, dials, stage_token_listed, &tokens, stage_paint_reads, &reads,
                               error);
}

// The context of the reader of the declarations that a step can paint anew.
struct readers_context {
    struct u32_list order;
    struct u8_list reads;
};

static struct u32_u8_pair_option readers_call(void *context, uint32_t slot, struct u32_option declaration) {
    struct readers_context *readers = context;
    uint32_t id;
    if (declaration.some) {
        id = declaration.value;
    } else {
        if (slot >= readers->order.count)
            return (struct u32_u8_pair_option){};
        id = readers->order.at[slot];
    }
    if (id >= readers->reads.count)
        return (struct u32_u8_pair_option){};
    uint8_t dials = readers->reads.at[id];
    if (!dials)
        return (struct u32_u8_pair_option){};
    return (struct u32_u8_pair_option){true, {id, dials}};
}

// dials.rs:352-380
struct dial_reader dials_readers(const struct plan *p, const struct core_plan_links *links,
                                 struct paint_rows *paint, struct u32_list order) {
    if (!plan_has_dials(p))
        return (struct dial_reader){};
    struct slice_u8_pair_list names = {};
    EACH (row, p->theme) {
        uint8_t dials = core_plan_modes_dialled(p, row);
        if (dials)
            PUSH(&names, {plan_str(p, row->name), dials});
    }
    struct hovers_call call = {p, links};
    struct u32_u8_map hovers = theme_in_batch_u32_u8_map(links, p, hovers_batch, &call);
    struct u8_list reads = {};
    for (uint32_t id = 0; id < p->nodes.count; id++) {
        uint8_t paints = paint ? dialed_may_follow(p, id, names) : 0;
        uint8_t *hover = u32_u8_map_get(hovers, id);
        PUSH(&reads, (uint8_t)(paints | (hover ? *hover : 0)));
    }
    bool any = false;
    for (uint32_t i = 0; i < reads.count; i++)
        if (reads.at[i]) {
            any = true;
            break;
        }
    if (!any)
        return (struct dial_reader){};
    struct readers_context *readers = BOX((struct readers_context){u32_list_clone(order), reads});
    return (struct dial_reader){readers_call, readers};
}

// dials.rs:402-406
void dials_refill(struct operands *styles, const struct core_session *core) {
    if (!styles)
        return;
    struct paint_rows *paint = styles->paint_mut(styles->self);
    if (paint)
        paint_rows_refill(paint, core_session_modes(core)->dials);
}
