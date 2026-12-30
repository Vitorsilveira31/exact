// engine/core-link/src/style_dials.rs
#include "core-link.h"

// style_dials.rs:15-19
static_assert(MAX_RAMP * sizeof(struct scene_gradient_stop)
              == sizeof(struct gradient_ramp) - offsetof(struct gradient_ramp, stops));

struct dials_mark_at {
    size_t index;
    bool second;
};

struct dials_dial_at {
    const struct plan *plan;
    size_t at;
    struct dials_dial_option found;
};

static struct f64_option dials_default_at(void *context, struct slice name) {
    return plan_dial_default(context, name);
}

static struct slice_option dials_mark_side(void *context, size_t side, struct formula formula,
                                           struct slice name) {
    (void)name;
    const struct dials_mark_at *mark = context;
    return (struct slice_option){true, dials_mark(mark->index, side, mark->second, formula)};
}

static struct slice_option dials_dial_side(void *context, size_t side, struct formula formula,
                                           struct slice name) {
    struct dials_dial_at *at = context;
    if (side == at->at) {
        at->found = (struct dials_dial_option){};
        for (uint32_t row = 0; row < at->plan->dials.count; row++) {
            if (slice_equal(plan_str(at->plan, at->plan->dials.at[row].name), name)) {
                if (row <= UINT8_MAX)
                    at->found = (struct dials_dial_option){true, {(uint8_t)row, formula}};
                break;
            }
        }
    }
    return (struct slice_option){true, TEXT("")};
}

static void dials_colour_push(void *context, uint32_t *colour) {
    PUSH((struct u32_list *)context, *colour);
}

struct dials_vary_text {
    const struct plan *plan;
    size_t tuple;
};

static struct slice dials_vary_text_of(void *context, size_t row) {
    const struct dials_vary_text *text = context;
    return modes_slice(text->plan, &text->plan->theme.at[row], text->tuple);
}

static struct slice dials_ink_raw_text(void *context, size_t row) {
    (void)row;
    return *(const struct slice *)context;
}

struct dials_vary_context {
    const struct plan *plan;
    struct bindings_row binding;
    const struct plan_value *value;
    size_t tuple;
};

static struct background_image_option dials_vary_image(void *context) {
    const struct dials_vary_context *vary = context;
    struct style_props patch = {};
    enum generated_style_id out;
    if (!style_set_binding_style(&patch, vary->binding, vary->value, vary->plan, &out))
        return (struct background_image_option){};
    const struct cold_rows *rows = ordinary_rows_deref(style_props_deref(&patch));
    return (struct background_image_option){true, background_image_clone(&rows->background_image)};
}

// style_dials.rs:22-26
bool dials_any(const struct plan *plan, struct slice_list read) {
    if (!plan_has_dials(plan))
        return false;
    EACH (name, read) {
        struct u16_option token = modes_token(plan, *name);
        if (!token.some)
            continue;
        const struct theme_row *row = &plan->theme.at[token.value - 1];
        struct slice_list slices = modes_slices(plan, row);
        EACH (slice, slices)
            if (dial_follows(*slice))
                return true;
    }
    return false;
}

// style_dials.rs:30-37
struct slice_option dials_read(const struct plan *plan, size_t index, struct slice text,
                               struct theme_batch_read read) {
    if (read.kind == THEME_BATCH_READ_DEFAULT)
        return dial_resolved(text, dials_default_at, (void *)plan);
    struct dials_mark_at mark = {index, read.mark};
    return dial_replaced(text, dials_mark_side, &mark);
}

// style_dials.rs:41-45
struct slice dials_mark(size_t index, size_t side, bool second, struct formula formula) {
    uint32_t id = (uint32_t)((index << 2) | (side << 1) | (size_t)second);
    double r = (double)((id >> 16) & 0xff) / 255.0;
    double g = (double)((id >> 8) & 0xff) / 255.0;
    double b = (double)(id & 0xff) / 255.0;
    return format("color(srgb {} {} {} / {})", r, g, b, formula.a);
}

// style_dials.rs:48-51
struct size_size_pair_option dials_marked(struct u32_x2 arg0) {
    uint32_t first = arg0.at[0], second = arg0.at[1];
    size_t id = first >> 8;
    if ((id & 1) == 0 && second == first + (1u << 8))
        return (struct size_size_pair_option){true, {id >> 2, (id >> 1) & 1}};
    return (struct size_size_pair_option){};
}

// style_dials.rs:54-65
struct dials_dial_option dials_dial(const struct plan *plan, struct slice text, size_t at) {
    struct dials_dial_at context = {plan, at, {}};
    (void)dial_replaced(text, dials_dial_side, &context);
    return context.found;
}

// style_dials.rs:69-96
struct computed_declaration_dials_dialed_option_pair_option dials_dialed(
    const struct plan *plan, struct computed_declaration_x2 arg1, struct ramp_list ramps,
    struct slice (*text)(void *context, size_t), void *context) {
    struct computed_declaration_x2 decls = arg1;
    struct u32_list places[2] = {};
    for (size_t side = 0; side < 2; side++)
        dials_colours(&decls.at[side], dials_colour_push, &places[side]);
    struct u32_list ours = places[0], theirs = places[1];
    struct u8_dials_dial_pair_list found = {};
    uint32_t pairs = ours.count < theirs.count ? ours.count : theirs.count;
    for (uint32_t at = 0; at < pairs; at++) {
        struct u32_x2 pair = {{ours.at[at], theirs.at[at]}};
        struct size_size_pair_option marked = dials_marked(pair);
        if (marked.some) {
            if (at > UINT8_MAX)
                return (struct computed_declaration_dials_dialed_option_pair_option){};
            struct dials_dial_option dial =
                dials_dial(plan, text(context, marked.value.first), marked.value.second);
            if (!dial.some)
                return (struct computed_declaration_dials_dialed_option_pair_option){};
            PUSH(&found, ((struct u8_dials_dial_pair){(uint8_t)at, dial.value}));
        }
    }
    if (!found.count && !ramps.count)
        return (struct computed_declaration_dials_dialed_option_pair_option){true, {decls.at[0], {}}};
    struct dials_dialed dialed = {.value = 0, .colours = found, .ramps = ramps};
    struct u64_list defaults = {};
    EACH (dial, plan->dials)
        PUSH(&defaults, double_bits(dial->initial));
    struct computed_declaration fill = dials_dialed_fill(&dialed, &decls.at[0], defaults);
    return (struct computed_declaration_dials_dialed_option_pair_option){true, {fill, {true, dialed}}};
}

// style_dials.rs:99-131
struct ramp_list_option dials_ramps(const struct plan *plan, struct background_image_x2 arg1,
                                    struct slice (*text)(void *context, size_t), void *context) {
    struct gradient_list first_layers = background_image_layers(&arg1.at[0]);
    struct gradient_list second_layers = background_image_layers(&arg1.at[1]);
    uint32_t layers = first_layers.count < second_layers.count ? first_layers.count : second_layers.count;
    struct ramp_list ramps = {};
    // The layers are paired from the last, the bottom one, which is layer 0.
    for (uint32_t layer = 0; layer < layers; layer++) {
        uint32_t i = layers - 1 - layer;
        for (int dark_index = 0; dark_index < 2; dark_index++) {
            bool dark = dark_index;
            struct interpolation_f32_wide_pair_list_pair_option ours_mixed =
                gradient_mixed(&first_layers.at[i], dark);
            struct interpolation_f32_wide_pair_list_pair_option theirs_mixed =
                gradient_mixed(&second_layers.at[i], dark);
            if (!ours_mixed.some || !theirs_mixed.some)
                continue;
            struct f32_wide_pair_list ours = ours_mixed.value.second;
            struct f32_wide_pair_list theirs = theirs_mixed.value.second;
            struct u32_dials_stop_pair_list stops = {};
            uint32_t pairs = ours.count < theirs.count ? ours.count : theirs.count;
            for (uint32_t k = 0; k < pairs; k++) {
                const struct f32_wide_pair *o = &ours.at[k];
                const struct f32_wide_pair *t = &theirs.at[k];
                struct u32_x2 pair = {
                    {rgba8_packed(wide_srgb8(&o->second)), rgba8_packed(wide_srgb8(&t->second))}};
                struct size_size_pair_option marked = dials_marked(pair);
                struct dials_stop stop = {.kind = DIALS_STOP_FIXED, .fixed = o->second};
                if (marked.some) {
                    struct dials_dial_option dial =
                        dials_dial(plan, text(context, marked.value.first), marked.value.second);
                    if (!dial.some)
                        return (struct ramp_list_option){};
                    stop = (struct dials_stop){.kind = DIALS_STOP_DIAL, .dial = dial.value};
                }
                PUSH(&stops, ((struct u32_dials_stop_pair){float_bits(o->first), stop}));
            }
            bool follows = false;
            EACH (stop, stops)
                follows |= stop->second.kind == DIALS_STOP_DIAL;
            if (follows) {
                if (layer > UINT8_MAX)
                    return (struct ramp_list_option){};
                PUSH(&ramps, ((struct ramp){.layer = (uint8_t)layer,
                                            .dark = dark,
                                            .how = ours_mixed.value.first,
                                            .stops = stops}));
            }
        }
    }
    return (struct ramp_list_option){true, ramps};
}

// style_dials.rs:134-155
struct computed_declaration_dials_dialed_option_pair_option dials_vary(
    const struct plan *plan, struct bindings_row binding, const struct plan_value *value, size_t tuple,
    struct computed_declaration_option (*parse)(void *context), void *context) {
    struct dials_vary_context vary = {plan, binding, value, tuple};
    struct dials_vary_text text = {plan, tuple};
    struct ramp_list ramps = {};
    if (bindings_row_is_style(binding, GENERATED_STYLE_ID_BACKGROUND_IMAGE)) {
        struct background_image_option image_false = theme_batch_at_background_image_option(
            plan, tuple, (struct theme_batch_read){THEME_BATCH_READ_MARK, .mark = false}, dials_vary_image,
            &vary);
        if (!image_false.some)
            return (struct computed_declaration_dials_dialed_option_pair_option){};
        struct background_image_option image_true = theme_batch_at_background_image_option(
            plan, tuple, (struct theme_batch_read){THEME_BATCH_READ_MARK, .mark = true}, dials_vary_image,
            &vary);
        if (!image_true.some)
            return (struct computed_declaration_dials_dialed_option_pair_option){};
        struct background_image_x2 images = {{image_false.value, image_true.value}};
        struct ramp_list_option found = dials_ramps(plan, images, dials_vary_text_of, &text);
        if (!found.some)
            return (struct computed_declaration_dials_dialed_option_pair_option){};
        ramps = found.value;
    }
    struct computed_declaration_option at_false = theme_batch_at_computed_declaration_option(
        plan, tuple, (struct theme_batch_read){THEME_BATCH_READ_MARK, .mark = false}, parse, context);
    if (!at_false.some)
        return (struct computed_declaration_dials_dialed_option_pair_option){};
    struct computed_declaration_option at_true = theme_batch_at_computed_declaration_option(
        plan, tuple, (struct theme_batch_read){THEME_BATCH_READ_MARK, .mark = true}, parse, context);
    if (!at_true.some)
        return (struct computed_declaration_dials_dialed_option_pair_option){};
    struct computed_declaration_x2 declarations = {{at_false.value, at_true.value}};
    return dials_dialed(plan, declarations, ramps, dials_vary_text_of, &text);
}

// The mark of one answer, at the side `second` of a colour that follows a dial.
static struct computed_declaration_option dials_ink_at(const struct plan *plan, struct bindings_row binding,
                                                       struct slice raw, bool second,
                                                       struct style_roles allow_roles) {
    struct dials_mark_at mark = {0, second};
    struct slice_option text = dial_replaced(raw, dials_mark_side, &mark);
    if (!text.some)
        return (struct computed_declaration_option){};
    struct plan_value value = {.kind = PLAN_VALUE_STR, .str = text.value};
    return style_set(plan, binding, &value, allow_roles);
}

// style_dials.rs:159-175
struct computed_declaration_option dials_ink(const struct plan *plan, struct bindings_row binding,
                                             const struct plan_value *value, struct style_roles allow_roles) {
    struct slice_option raw = plan_value_as_str(value);
    if (!raw.some || !bindings_row_is_style(binding, GENERATED_STYLE_ID_TEXT_COLOR))
        return (struct computed_declaration_option){};
    struct computed_declaration_option at_false = dials_ink_at(plan, binding, raw.value, false, allow_roles);
    if (!at_false.some)
        return (struct computed_declaration_option){};
    struct computed_declaration_option at_true = dials_ink_at(plan, binding, raw.value, true, allow_roles);
    if (!at_true.some)
        return (struct computed_declaration_option){};
    struct computed_declaration_x2 answers = {{at_false.value, at_true.value}};
    struct computed_declaration_dials_dialed_option_pair_option dialed =
        dials_dialed(plan, answers, (struct ramp_list){}, dials_ink_raw_text, &raw.value);
    if (!dialed.some || !dialed.value.second.some)
        return (struct computed_declaration_option){};
    struct u8_list by = LIST_OF(struct u8_list, 0);
    struct computed_declaration_list values = LIST_OF(struct computed_declaration_list, dialed.value.first);
    struct dials_dialed_list dials = LIST_OF(struct dials_dialed_list, dialed.value.second.value);
    return (struct computed_declaration_option){true, moded_dialed(by, values, dials)};
}
