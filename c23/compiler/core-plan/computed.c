// engine/core-plan/src/computed.rs
#include "shared.h"

struct bound_style *style_unit_prepare_height(const struct style_unit *self, const struct plan *p,
                                              struct bindings_row b, struct metrics_column_option column,
                                              bool regional);

// The style reader of one unit and column, as a call with its context.
struct style_reader {
    const struct style_unit *self;
    struct metrics_column_option column;
};

// The open-declaration parser of a dynamic style, as a call with its context.
struct dynamic_parse {
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *);
};

static struct computed_declaration_option style_reader_call(void *context, const struct plan *p,
                                                            struct bindings_row b,
                                                            const struct plan_value *v) {
    const struct style_reader *r = context;
    return style_unit_reader(r->self, r->column, p, b, v);
}

static struct computed_declaration_option dynamic_parse_call(void *context, const struct plan *p,
                                                             struct bindings_row b,
                                                             const struct plan_value *v) {
    return ((const struct dynamic_parse *)context)->parse(p, b, v);
}

static bool keep_value(void *context, struct plan_value value) {
    (void)context;
    (void)value;
    return true;
}

static bool is_comma(void *context, uint32_t c) {
    (void)context;
    return c == ',';
}

// computed.rs:110-115
struct line_heights line_heights_with_theme(struct computed_declaration_option (*reader)(
    const struct plan *, struct bindings_row, const struct plan_value *)) {
    return (struct line_heights){reader, style_unit_prepare_height};
}

// computed.rs:155-166
struct slice_option style_unit_missing_environment(const struct style_unit *self, struct style_prop_id prop,
                                                   struct value_style_value value) {
    switch (value.kind) {
    case VALUE_STYLE_VALUE_REM:
        if (!self->named)
            return (struct slice_option){true, TEXT("style.body-unlinked")};
        break;
    case VALUE_STYLE_VALUE_INSET:
        if (!self->insets)
            return (struct slice_option){true, TEXT("style.inset-unlinked")};
        break;
    case VALUE_STYLE_VALUE_MATH:
    case VALUE_STYLE_VALUE_MATH_PX:
        if (style_prop_id_font_math(prop) && (!self->font_math || !self->insets))
            return (struct slice_option){true, TEXT("style.font-calculation-unlinked")};
        break;
    default:
        break;
    }
    return (struct slice_option){};
}

// computed.rs:168-183
struct bound_style *style_unit_prepare(const struct style_unit *self, const struct plan *p,
                                       struct bindings_row b, bool paint, struct computed_mounted_option at,
                                       struct metrics_column_option column) {
    if (paint ? !self->paint || !self->paint->bind : !self->bind)
        return nullptr;
    if (!paint && b.id == GENERATED_STYLE_ID_LINE_HEIGHT && self->line_height.some)
        return self->line_height.value.prepare(self, p, b, column, false);
    if (paint)
        return self->paint->bind(p, b, self->parse, at);
    return self->bind(p, b, self->parse, at);
}

// computed.rs:185-198
struct computed_declaration_option style_unit_reader(const struct style_unit *self,
                                                     struct metrics_column_option column,
                                                     const struct plan *arg2, struct bindings_row arg3,
                                                     const struct plan_value *arg4) {
    if (bindings_row_is_style(arg3, GENERATED_STYLE_ID_LINE_HEIGHT) && column.some && self->metric) {
        struct computed_declaration_option d = self->metric(arg2, arg3, arg4, column.value);
        if (d.some)
            return d;
    }
    return self->parse(arg2, arg3, arg4);
}

// computed.rs:200-208
struct bound_style *style_unit_region_height(const struct style_unit *self, const struct plan *p,
                                             struct bindings_row b, struct metrics_column_option column) {
    if (!self->baked || !self->line_height.some)
        return nullptr;
    return self->line_height.value.prepare(self, p, b, column, true);
}

// computed.rs:210-256
// True when the plan has a theme row that is a scalar or a length, which only a themed reader resolves.
static bool needs_theme(const struct plan *p) {
    for (uint32_t i = 0; i < p->theme.count; i++) {
        if (p->theme.at[i].kind == 1 || p->theme.at[i].kind == 2)
            return true;
    }
    return false;
}

// computed.rs:185-261, with the const parameters WRITERS, THEMED and LINKED as flags.
static struct bound_style *prepare_height(const struct style_unit *self, const struct plan *p,
                                          struct bindings_row b, struct metrics_column_option column,
                                          bool regional, bool writers, bool themed, bool linked) {
    struct style_reader *reader = BOX(((struct style_reader){self, column}));
    struct plan_value_bool_pair_list_bool_pair_option choices = line_heights_choices(p, b);
    if (!choices.some)
        return nullptr;
    // Choices that come from a writer need writers.
    if (!writers && !choices.value.second && line_heights_writer_use(p, b).some)
        return nullptr;
    bool closed = choices.value.second;
    struct alternatives forms = {};
    EACH (known, choices.value.first) {
        struct plan_value v = known->first;
        bool initial = known->second;
        struct computed_declaration_option d = style_reader_call(reader, p, b, &v);
        if (!d.some && self->line_height.some && self->line_height.value.open)
            d = self->line_height.value.open(p, b, &v);
        if (!d.some) {
            // Settings may replace a direct default. For later writes the product must distinguish a
            // refused value from a missing link.
            if (!closed && (initial ? !regional : !linked))
                continue;
            return nullptr;
        }
        switch (d.value.kind) {
        case COMPUTED_DECLARATION_SET:
            if (style_unit_missing_environment(self, STYLE_PROP_ID_LINE_HEIGHT, d.value.set).some)
                return nullptr;
            break;
        case COMPUTED_DECLARATION_CLEAR:
            break;
        // A row needs its default and every closed alternative at mount.
        case COMPUTED_DECLARATION_INVALID:
            if (regional && initial)
                return nullptr;
            break;
        case COMPUTED_DECLARATION_MALFORMED_HEIGHT:
            if (closed || (regional && initial))
                return nullptr;
            break;
        default:
            return nullptr;
        }
        if (closed && !alternatives_insert(&forms, v, d.value))
            return nullptr;
    }
    if (closed)
        return BOX(alternatives_as_bound_style(BOX(forms)));
    if (!self->line_height.some || !self->line_height.value.open || (!themed && needs_theme(p))
        || (!self->named && computed_may_return_unit(p, b, TEXT("rem"))))
        return nullptr;
    struct dynamic_style_callback *dynamic = BOX(((struct dynamic_style_callback){
        .binding = b,
        .parse = style_reader_call,
        .parse_context = reader,
        .open_height = self->line_height.value.open,
    }));
    return BOX(dynamic_style_callback_as_bound_style(dynamic));
}

// computed.rs:97-100: the prepare of the fixed heights.
static struct bound_style *prepare_height_fixed(const struct style_unit *self, const struct plan *p,
                                                struct bindings_row b, struct metrics_column_option column,
                                                bool regional) {
    return prepare_height(self, p, b, column, regional, false, false, true);
}

// computed.rs:116-119: the prepare of the themed heights.
static struct bound_style *prepare_height_themed(const struct style_unit *self, const struct plan *p,
                                                 struct bindings_row b, struct metrics_column_option column,
                                                 bool regional) {
    return prepare_height(self, p, b, column, regional, true, true, true);
}

// computed.rs:97-100
const struct line_heights LINE_HEIGHTS_FIXED = {nullptr, prepare_height_fixed};

// computed.rs:116-119
const struct line_heights LINE_HEIGHTS_THEMED = {computed_themed_line_height, prepare_height_themed};

// The prepare of the heights with a theme and a link, as `with_theme` builds it.
struct bound_style *style_unit_prepare_height(const struct style_unit *self, const struct plan *p,
                                              struct bindings_row b, struct metrics_column_option column,
                                              bool regional) {
    return prepare_height(self, p, b, column, regional, true, true, false);
}

// computed.rs:314-318
bool computed_inline_guard_calls(const struct plan *p, struct bindings_row b) {
    return b.kind == BINDING_KIND_STYLE && !code_closed_values(p, b, keep_value, nullptr)
           && code_guarded_values(LINKS_GUARD_CALLS, p, b, keep_value, nullptr);
}

// computed.rs:340-369
bool computed_open_style_supported(struct style_prop_id p) {
    return computed_declaration_supports_box_value(p) || style_prop_id_equal(p, STYLE_PROP_ID_COLOR)
           || style_prop_id_equal(p, STYLE_PROP_ID_FONT_SIZE)
           || style_prop_id_equal(p, STYLE_PROP_ID_LINE_HEIGHT)
           || style_prop_id_equal(p, STYLE_PROP_ID_FONT_STYLE)
           || style_prop_id_equal(p, STYLE_PROP_ID_FONT_FAMILY)
           || style_prop_id_equal(p, STYLE_PROP_ID_FONT_VARIANT_NUMERIC)
           || style_prop_id_equal(p, STYLE_PROP_ID_WEIGHT) || style_prop_id_equal(p, STYLE_PROP_ID_TEXT_ALIGN)
           || style_prop_id_equal(p, STYLE_PROP_ID_DIRECTION)
           || style_prop_id_equal(p, STYLE_PROP_ID_POINTER_EVENTS)
           || style_prop_id_equal(p, STYLE_PROP_ID_SCROLLBAR_WIDTH)
           || style_prop_id_equal(p, STYLE_PROP_ID_OVERSCROLL_BEHAVIOR_Y)
           || style_prop_id_equal(p, STYLE_PROP_ID_SCROLL_SNAP_TYPE)
           || style_prop_id_equal(p, STYLE_PROP_ID_SCROLL_SNAP_STOP)
           || style_prop_id_equal(p, STYLE_PROP_ID_SCROLL_SNAP_ALIGN)
           || style_prop_id_equal(p, STYLE_PROP_ID_ASPECT_RATIO)
           || style_prop_id_equal(p, STYLE_PROP_ID_LINE_CLAMP)
           || style_prop_id_equal(p, STYLE_PROP_ID_OVERFLOW_WRAP)
           || style_prop_id_equal(p, STYLE_PROP_ID_HYPHENS)
           || style_prop_id_equal(p, STYLE_PROP_ID_TEXT_WRAP_STYLE)
           || style_prop_id_equal(p, STYLE_PROP_ID_WRITING_MODE)
           || style_prop_id_equal(p, STYLE_PROP_ID_TEXT_BOX_TRIM)
           || style_prop_id_equal(p, STYLE_PROP_ID_TEXT_BOX_EDGE)
           || style_prop_id_equal(p, STYLE_PROP_ID_MODE);
}

// computed.rs:387-403
struct bound_style *computed_dynamic_style(
    const struct plan *p, struct bindings_row b,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    struct style_prop_id property, struct u16_bool_pair_option tracked) {
    bool is_open = !code_guarded_values(LINKS_GUARD_CALLS, p, b, keep_value, nullptr);
    if (!is_open || style_prop_id_equal(property, STYLE_PROP_ID_LINE_HEIGHT)
        || !computed_open_style_supported(property))
        return nullptr;
    struct dynamic_parse *holder = BOX(((struct dynamic_parse){parse}));
    struct dynamic_style_callback *dynamic = BOX(((struct dynamic_style_callback){
        .binding = b,
        .parse = dynamic_parse_call,
        .parse_context = holder,
        .tracked = tracked,
    }));
    return BOX(dynamic_style_callback_as_bound_style(dynamic));
}

// The fixed suffix test of `computed_may_return_unit`: a literal that cannot complete the unit.
static bool may_return_unit_fixed_suffix(const struct plan *plan, uint32_t id, struct slice unit) {
    struct slice suffix = slice_trim_end(plan_str(plan, (struct str_id){id}));
    bool themed = false;
    EACH (row, plan->theme) {
        if (row->kind == 1 && slice_ends(plan_str(plan, row->name), slice_trim_start(suffix))
            && computed_strip_unit(slice_trim(plan_str(plan, row->value)), unit).some) {
            themed = true;
            break;
        }
    }
    return !computed_strip_unit(suffix, unit).some && !computed_strip_unit(unit, suffix).some && !themed;
}

// computed.rs:408-447
bool computed_may_return_unit(const struct plan *plan, struct bindings_row binding, struct slice unit) {
    struct u8_list code = plan_code_at(plan, binding.expr);
    bool possible = true, fixed_suffix = false;
    // A sizing keyword must end in -content. A unit can also occur inside a function.
    bool check_arms = slice_is(unit, "") || slice_is(unit, "-content");
    EACH (step, bytecode_instructions(code)) {
        if (!step->ok)
            return true;
        const struct bytecode_instruction *ins = &step->value;
        uint32_t arg = (uint32_t)ins->args.at[0];
        bool next;
        switch (ins->op) {
        case OPCODE_RETURN:
            return possible;
        // Rule out the suffix both where an arm skips the next arm and at return.
        case OPCODE_JUMP_IF_FALSE:
            if (!check_arms)
                return true;
            next = true;
            break;
        case OPCODE_JUMP:
            if (!check_arms || possible)
                return true;
            next = true;
            break;
        case OPCODE_JUMP_IF_NONE:
        case OPCODE_MAP:
        case OPCODE_FILTER:
            return true;
        case OPCODE_NUMBER:
        case OPCODE_ADD:
        case OPCODE_SUB:
        case OPCODE_MUL:
        case OPCODE_DIV:
        case OPCODE_REM:
        case OPCODE_NEG:
        case OPCODE_LOAD_INDEX:
            next = false;
            break;
        case OPCODE_LOAD_SLOT:
            next = plan_type(plan, plan_slot(plan, arg)->ty)->kind != TYPE_KIND_NUMBER;
            break;
        case OPCODE_LOAD_DERIVE:
            next = plan_type(plan, plan->derives.at[arg].ty)->kind != TYPE_KIND_NUMBER;
            break;
        case OPCODE_CONCAT:
            next = !fixed_suffix;
            break;
        case OPCODE_DROP_LOCAL:
            next = possible;
            break;
        default:
            next = true;
            break;
        }
        fixed_suffix = ins->op == OPCODE_STR && may_return_unit_fixed_suffix(plan, arg, unit);
        possible = next && !(check_arms && fixed_suffix);
    }
    return true;
}

// computed.rs:451-454
struct slice_option computed_strip_unit(struct slice token, struct slice expected) {
    if (token.length < expected.length)
        return (struct slice_option){};
    uint32_t at = token.length - expected.length;
    // The split must fall between two characters.
    if (at < token.length && (token.at[at] & 0xC0) == 0x80)
        return (struct slice_option){};
    if (!slice_equal_ignore_case(slice_from(token, at), expected))
        return (struct slice_option){};
    return (struct slice_option){true, slice_to(token, at)};
}

#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
// computed.rs:459-481
struct slice_option computed_dashes(struct slice css) {
    // As many as the compiler takes in a literal.
    enum { DASHES_MAX = 64 };
    struct builder list = {};
    uint32_t count = 0;
    float period = 0;
    EACH (group, slice_split(css, TEXT(","))) {
        struct slice_list words = slice_split_ascii_whitespace(*group);
        // A comma stands between two numbers.
        if (!words.count)
            return (struct slice_option){};
        EACH (word, words) {
            struct slice_option px = computed_strip_unit(*word, TEXT("px"));
            struct slice number = px.some ? px.value : *word;
            struct f32_option n = num_css_f32(number);
            if (!n.some || !(n.value >= 0))
                return (struct slice_option){};
            period += n.value;
            put(&list, count == 0 ? TEXT("") : TEXT(" "));
            put(&list, number);
            count++;
        }
    }
    if (period <= 0 || !isfinite(period) || count > DASHES_MAX)
        return (struct slice_option){};
    struct slice text = built(&list);
    if (count % 2 == 1)
        text = format("{} {}", text, text);
    return (struct slice_option){true, text};
}
#endif

// computed.rs:530-551
struct f32_option computed_parse_pixel_length_open(struct slice token) {
    struct slice_option px = computed_strip_unit(token, TEXT("px"));
    struct slice number = px.some ? px.value : token;
    if (px.some && number.length <= 7) {
        bool negative = slice_starts(number, TEXT("-"));
        struct slice digits = negative ? slice_from(number, 1) : number;
        bool all_digits = digits.length > 0;
        uint32_t magnitude = 0;
        for (uint32_t i = 0; i < digits.length && all_digits; i++) {
            if (!is_ascii_digit(digits.at[i]))
                all_digits = false;
            else
                magnitude = magnitude * 10 + (digits.at[i] - '0');
        }
        if (all_digits) {
            float n = (float)magnitude;
            return (struct f32_option){true, negative ? -n : n};
        }
    }
    struct f64_option value = num_css_f64(number);
    if (!value.some)
        return (struct f32_option){};
    // The text before the exponent, `number.split(['e', 'E']).next()`.
    uint32_t mantissa_end = 0;
    while (mantissa_end < number.length && number.at[mantissa_end] != 'e' && number.at[mantissa_end] != 'E')
        mantissa_end++;
    bool digit = false;
    for (uint32_t i = 0; i < mantissa_end; i++)
        digit |= is_ascii_digit(number.at[i]) && number.at[i] != '0';
    if (fabs(value.value) > (double)FLT_MAX || (!px.some && digit))
        return (struct f32_option){};
    return (struct f32_option){true, (float)value.value};
}

// One axis of a translate: its length, or its percentage when the token ends in `%`.
static bool computed_translate_axis(struct slice token, struct f32_x2 *out) {
    struct slice number;
    if (slice_strip_suffix(token, TEXT("%"), &number)) {
        struct f64_option v = num_css_f64(number);
        if (!v.some || !(fabs(v.value) <= (double)FLT_MAX))
            return false;
        *out = (struct f32_x2){{0.0f, (float)v.value}};
        return true;
    }
    struct f32_option length = computed_parse_pixel_length_open(token);
    if (!length.some)
        return false;
    *out = (struct f32_x2){{length.value, 0.0f}};
    return true;
}

// computed.rs:553-566
struct f32_x2_f32_x2_f32_triple_option computed_parse_translate_parts_open(struct slice text) {
    struct slice_list parts = legacy_words(text);
    uint32_t next = 0;
    struct f32_x2 x = {}, y = {};
    if (next >= parts.count || !computed_translate_axis(parts.at[next++], &x))
        return (struct f32_x2_f32_x2_f32_triple_option){};
    if (next < parts.count && !computed_translate_axis(parts.at[next++], &y))
        return (struct f32_x2_f32_x2_f32_triple_option){};
    float z = 0;
    if (next < parts.count) {
        struct f32_option depth = computed_parse_pixel_length_open(parts.at[next++]);
        if (!depth.some)
            return (struct f32_x2_f32_x2_f32_triple_option){};
        z = depth.value;
    }
    if (next != parts.count)
        return (struct f32_x2_f32_x2_f32_triple_option){};
    struct f32_x2 lengths = {{x.at[0], y.at[0]}};
    struct f32_x2 percents = {{x.at[1], y.at[1]}};
    return (struct f32_x2_f32_x2_f32_triple_option){true, {lengths, percents, z}};
}

// computed.rs:581-592
struct u32_option computed_srgb(struct slice s) {
    s = slice_trim(s);
    struct legacy_rgba8 c;
    if (slice_contains(s, TEXT("("))) {
        struct slice inner, name, body;
        if (!slice_strip_suffix(slice_ascii_lower(s), TEXT(")"), &inner)
            || !slice_split_once(inner, TEXT("("), &name, &body))
            return (struct u32_option){};
        struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option function =
            legacy_function(name, body);
        if (!function.some)
            return (struct u32_option){};
        c = function.value.first;
    } else {
        struct rgba8_option simple = legacy_simple(s);
        if (!simple.some)
            return (struct u32_option){};
        c = (struct legacy_rgba8){simple.value.r, simple.value.g, simple.value.b, simple.value.a};
    }
    uint8_t alpha = legacy_channel(c.a * 255.);
    return (struct u32_option){true, (uint32_t)c.r << 24 | (uint32_t)c.g << 16 | (uint32_t)c.b << 8 | alpha};
}

// computed.rs:594-602
struct value_style_value_option computed_open_colour(struct slice s) {
    struct slice pair;
    if (!slice_strip_prefix(s, TEXT("light-dark("), &pair)) {
        struct u32_option colour = computed_srgb(s);
        if (!colour.some)
            return (struct value_style_value_option){};
        return (struct value_style_value_option){true,
                                                 {.kind = VALUE_STYLE_VALUE_COLOR, .color = colour.value}};
    }
    struct slice body;
    if (!slice_strip_suffix(pair, TEXT(")"), &body))
        return (struct value_style_value_option){};
    struct slice_list halves = computed_split_top(body, is_comma, nullptr);
    if (halves.count != 2)
        return (struct value_style_value_option){};
    struct u32_option light = computed_srgb(halves.at[0]);
    struct u32_option dark = computed_srgb(halves.at[1]);
    if (!light.some || !dark.some)
        return (struct value_style_value_option){};
    return (struct value_style_value_option){
        true, {.kind = VALUE_STYLE_VALUE_COLOR_PAIR, .color_pair = {{light.value, dark.value}}}};
}

// computed.rs:605-607
struct u32_x2_option computed_colour_text(struct slice text) {
    struct value_style_value_option colour = computed_open_colour(slice_trim(text));
    if (!colour.some)
        return (struct u32_x2_option){};
    return computed_colour_pair(colour.value);
}

// computed.rs:610-612
struct computed_declaration_option computed_parse_scalar_open(const struct plan *p, struct bindings_row b,
                                                              const struct plan_value *value) {
    return computed_parse_scalar_open_with_numbers(p, b, value);
}

// computed.rs:615-626
struct computed_declaration_option computed_parse_scalar_open_with_numbers(const struct plan *p,
                                                                           struct bindings_row b,
                                                                           const struct plan_value *value) {
    struct plan_value number;
    const struct plan_value *arg = value;
    if (value->kind == PLAN_VALUE_STR && theme_takes_number(b.id)) {
        struct f64_option fixed = theme_fixed_number(p, value->str);
        if (fixed.some) {
            number = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = fixed.value};
            arg = &number;
        }
    }
    return computed_parse_scalar_open_with(p, b, arg);
}
