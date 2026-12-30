// engine/core-plan/src/modes.rs
#include "core-plan.h"

// modes.rs:22-29
struct computed_declaration moded_declare(struct u8_list by, struct computed_declaration_list values) {
    return (struct computed_declaration){
        .kind = COMPUTED_DECLARATION_MODED,
        .moded = BOX((struct moded){.by = COPY(by), .values = values}),
    };
}

// modes.rs:33-43
struct computed_declaration moded_dialed(struct u8_list by, struct computed_declaration_list values,
                                         struct dials_dialed_list dials) {
    return (struct computed_declaration){
        .kind = COMPUTED_DECLARATION_MODED,
        .moded = BOX((struct moded){.by = COPY(by), .values = values, .dials = dials}),
    };
}

// modes.rs:56-72
struct modes_axis_list modes_axes(const struct plan *p) {
    struct modes_axis_list axes = {};
    uint32_t end = 0;
    EACH (row, p->axes) {
        struct slice values = plan_str(p, row->values);
        size_t count = slice_split(values, TEXT("|")).count;
        uint32_t width = 0;
        while (((size_t)1 << width) < count)
            width++;
        PUSH(&axes, ((struct modes_axis){
                        .name = plan_str(p, row->name),
                        .values = values,
                        .count = count,
                        .shift = end,
                        .mask = (uint8_t)((((uint32_t)1 << width) - 1) << end),
                    }));
        end += width;
    }
    return axes;
}

// modes.rs:74-76
uint32_t modes_bits(const struct plan *p) {
    uint32_t bits = 0;
    struct modes_axis_list axes = modes_axes(p);
    EACH (axis, axes)
        bits += (uint32_t)__builtin_popcount(axis->mask);
    return bits;
}

// modes.rs:80-89
struct size_list modes_tuples(const struct plan *p) {
    struct size_list tuples = {};
    struct modes_axis_list axes = modes_axes(p);
    uint32_t limit = (uint32_t)1 << modes_bits(p);
    for (uint32_t mode = 0; mode < limit; mode++) {
        size_t tuple = 0;
        bool fits = true;
        EACH (axis, axes) {
            size_t value = ((size_t)mode & axis->mask) >> axis->shift;
            if (value >= axis->count) {
                fits = false;
                break;
            }
            tuple = tuple * axis->count + value;
        }
        PUSH(&tuples, fits ? tuple : 0);
    }
    return tuples;
}

// modes.rs:97-101
struct u8_option modes_set(const struct plan *p, uint8_t mode, struct slice name, struct slice value) {
    struct modes_axis_list axes = modes_axes(p);
    const struct modes_axis *axis = nullptr;
    for (uint32_t i = 0; i < axes.count && !axis; i++)
        if (slice_equal(axes.at[i].name, name))
            axis = &axes.at[i];
    if (!axis)
        return (struct u8_option){};
    struct slice_list parts = slice_split(axis->values, TEXT("|"));
    for (uint32_t at = 0; at < parts.count; at++)
        if (slice_equal(parts.at[at], value))
            return (struct u8_option){
                true, (uint8_t)((mode & (uint8_t)~axis->mask) | (uint8_t)(at << axis->shift))};
    return (struct u8_option){};
}

// One `axis=value` of a pin. The axis must be declared and not pinned yet.
static bool modes_pin_word(const struct plan *p, struct slice word, uint8_t *mask, uint8_t *mode) {
    struct slice name = {}, value = {};
    if (!slice_split_once(word, TEXT("="), &name, &value))
        return false;
    struct modes_axis_list axes = modes_axes(p);
    const struct modes_axis *axis = nullptr;
    for (uint32_t i = 0; i < axes.count && !axis; i++)
        if (slice_equal(axes.at[i].name, name) && (*mask & axes.at[i].mask) == 0)
            axis = &axes.at[i];
    if (!axis)
        return false;
    struct u8_option set = modes_set(p, *mode, name, value);
    if (!set.some)
        return false;
    *mask |= axis->mask;
    *mode = set.value;
    return true;
}

// modes.rs:105-114
struct value_style_value core_plan_modes_pin(const struct plan *p, struct slice text) {
    struct slice_list words = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= text.length; i++) {
        if (i == text.length || text.at[i] == ' ' || text.at[i] == ',') {
            if (i > start)
                PUSH(&words, slice_range(text, start, i));
            start = i + 1;
        }
    }
    uint8_t mask = 0, mode = 0;
    bool pinned = true;
    for (uint32_t w = 0; pinned && w < words.count; w++)
        pinned = modes_pin_word(p, words.at[w], &mask, &mode);
    if (!pinned)
        mask = mode = 0;
    return modes_own_pin(mask, mode);
}

// modes.rs:117-119
bool modes_follows(const struct plan *p, const struct theme_row *row) {
    return row->kind == 0 && (row->slices.len != 0 || modes_dials(p, row));
}

// modes.rs:121-129
bool modes_dials(const struct plan *p, const struct theme_row *row) {
    return plan_has_dials(p) && dial_follows(plan_str(p, row->value));
}

// modes.rs:132-135
struct u16_option modes_token(const struct plan *p, struct slice name) {
    for (uint32_t i = 0; i < p->theme.count; i++) {
        const struct theme_row *row = &p->theme.at[i];
        if (modes_follows(p, row) && slice_equal(plan_str(p, row->name), name))
            return i < UINT16_MAX ? (struct u16_option){true, (uint16_t)(i + 1)} : (struct u16_option){};
    }
    return (struct u16_option){};
}

// modes.rs:138-143
struct slice modes_slice(const struct plan *p, const struct theme_row *row, size_t tuple) {
    if (row->slices.len == 0)
        return plan_str(p, row->value);
    return plan_str(p, p->theme_slices.at[row->slices.start + tuple].value);
}

// modes.rs:146-149
struct slice_list modes_slices(const struct plan *p, const struct theme_row *row) {
    struct slice_list out = {};
    uint32_t count = row->slices.len > 1 ? row->slices.len : 1;
    for (size_t tuple = 0; tuple < count; tuple++)
        PUSH(&out, modes_slice(p, row, tuple));
    return out;
}

// Whether a colour is a role that the platform draws as a tint (the text of a role, or `-exact-` role).
static bool modes_tinted(struct slice text) {
    struct slice name = text;
    slice_strip_prefix(text, TEXT("-exact-"), &name);
    for (uint32_t i = 0; i < GENERATED_COLOR_ROLES.count; i++) {
        const struct color_role *role = &GENERATED_COLOR_ROLES.at[i];
        if (slice_equal_ignore_case(role->name, name)
            && (slice_is(role->ios, "@tint") || slice_is(role->macos, "@tint")))
            return true;
    }
    return false;
}

// modes.rs:161-169
struct slice_option modes_tint(const struct plan *p, const struct theme_row *row) {
    struct slice_list texts = modes_slices(p, row);
    for (uint32_t i = 0; i < texts.count; i++)
        if (modes_tinted(texts.at[i]))
            return (struct slice_option){true, texts.at[i]};
    return (struct slice_option){};
}

// modes.rs:198-203
const struct bindings_row INK = {
    .kind = BINDING_KIND_STYLE,
    .id = GENERATED_STYLE_ID_TEXT_COLOR,
    .expr = {.offset = 0, .len = 0},
    .written = true,
};

// modes.rs:207-226
struct modes modes_open(const struct plan *p,
                        struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                                    const struct plan_value *),
                        uint8_t window) {
    struct value_style_value_list inks = {};
    bool any_follows = false;
    for (uint32_t i = 0; !any_follows && i < p->theme.count; i++)
        any_follows = modes_follows(p, &p->theme.at[i]);
    if (parse && any_follows) {
        struct slice_option_list texts = modes_ink_texts(p);
        for (uint32_t i = 0; i < texts.count; i++) {
            struct value_style_value ink = {.kind = VALUE_STYLE_VALUE_AUTO};
            struct slice_option text = texts.at[i];
            if (text.some) {
                struct plan_value value = plan_value_str(text.value);
                struct computed_declaration_option declared = parse(p, INK, &value);
                if (declared.some) {
                    struct computed_declaration_list in_modes =
                        computed_declaration_in_modes(&declared.value);
                    if (in_modes.count == 0)
                        UNREACHABLE("a declaration has a value in each mode");
                    if (in_modes.at[0].kind == COMPUTED_DECLARATION_SET)
                        ink = in_modes.at[0].set;
                }
            }
            PUSH(&inks, ink);
        }
    }
    struct modes modes = modes_new(window, modes_bits(p), inks);
    if (plan_has_dials(p)) {
        modes.dials = dials_initial(p);
        struct u8_list dialled = {};
        for (uint32_t i = 0; i < p->theme.count; i++)
            PUSH(&dialled, core_plan_modes_dialled(p, &p->theme.at[i]));
        modes.dialled = dialled;
    }
    return modes;
}

struct modes_dialled_context {
    const struct plan *plan;
    uint8_t dials;
};

// The dial of each formula that a colour follows, by its name in the plan.
static struct slice_option modes_dialled_side(void *context, size_t, struct formula, struct slice name) {
    struct modes_dialled_context *c = context;
    for (uint32_t i = 0; i < c->plan->dials.count; i++) {
        if (slice_equal(plan_str(c->plan, c->plan->dials.at[i].name), name)) {
            if (i <= UINT8_MAX)
                c->dials |= dials_dial_set((uint8_t)i);
            break;
        }
    }
    return (struct slice_option){};
}

// modes.rs:230-241
uint8_t core_plan_modes_dialled(const struct plan *p, const struct theme_row *row) {
    struct modes_dialled_context context = {p, 0};
    if (row->kind == 0) {
        struct slice_list texts = modes_slices(p, row);
        for (uint32_t i = 0; i < texts.count; i++)
            dial_replaced(texts.at[i], modes_dialled_side, &context);
    }
    return context.dials;
}

// modes.rs:245-250
struct slice_option_list modes_ink_texts(const struct plan *p) {
    struct slice_option_list texts = {};
    struct size_list tuples = modes_tuples(p);
    for (uint32_t i = 0; i < p->theme.count; i++) {
        const struct theme_row *row = &p->theme.at[i];
        bool follows_row = modes_follows(p, row);
        for (uint32_t t = 0; t < tuples.count; t++)
            PUSH(&texts, follows_row ? (struct slice_option){true, modes_slice(p, row, tuples.at[t])}
                                     : (struct slice_option){});
    }
    return texts;
}

// modes.rs:254-288
bool modes_stage(const struct plan *p, struct core_turn *turn,
                 struct slice_plan_value_list_pair_list *commands, struct slice_list *journal,
                 struct core_fault *error) {
    uint8_t before = core_turn_modes(turn)->window;
    uint8_t window = before;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < commands->count; i++) {
        struct slice_plan_value_list_pair command = commands->at[i];
        if (!slice_is(command.first, "setMode")) {
            commands->at[kept++] = command;
            continue;
        }
        if (command.second.count != 2)
            continue;
        struct slice_option axis = plan_value_as_str(&command.second.at[0]);
        struct slice_option value = plan_value_as_str(&command.second.at[1]);
        struct u8_option mode = {};
        if (axis.some && value.some)
            mode = modes_set(p, window, axis.value, value.value);
        if (mode.some)
            window = mode.value;
        else
            PUSH(journal, format("setMode requires a declared axis and value: {}, {}",
                                 axis.some ? axis.value : TEXT(""), value.some ? value.value : TEXT("")));
    }
    commands->count = kept;
    if (window == before)
        return true;
    struct modes modes = modes_clone(core_turn_modes(turn));
    modes.window = window;
    return core_turn_set_modes(turn, modes, error);
}
