// motion/src/parse.rs
#include "motion.h"

static const struct slice_slice_pair EASING_FUNCTIONS_1[] = {
    {TEXT("cubic-bezier"), TEXT("css CSS Easing 1")},
    {TEXT("steps"), TEXT("css CSS Easing 1")},
    {TEXT("linear"), TEXT("css CSS Easing 2")},
    {TEXT("-exact-spring"), TEXT("exact LLP 1002")},
};
const struct slice_slice_pair_list EASING_FUNCTIONS = {(void *)EASING_FUNCTIONS_1, 4, 0};

static const struct slice STEP_POSITIONS_1[] = {
    TEXT("jump-end"), TEXT("end"), TEXT("jump-start"), TEXT("start"), TEXT("jump-none"), TEXT("jump-both"),
};
static const struct slice_list STEP_POSITIONS = {(void *)STEP_POSITIONS_1, 6, 0};

static struct transition_property_option parse_transition_property_ascii_ci(struct slice part);
static struct linear_stop_list_option parse_linear_stops(struct slice inner);
static struct f64_x3_option parse_fixed_numbers_3(struct slice inner);
static struct f64_x4_option parse_fixed_numbers_4(struct slice inner);

static bool parse_bad_shape(struct parse_error *error, struct slice message) {
    *error = (struct parse_error){.kind = PARSE_ERROR_BAD_SHAPE, .bad_shape = message};
    return false;
}

static bool parse_bad_arguments(struct slice text, struct slice function, struct parse_error *error) {
    *error = (struct parse_error){.kind = PARSE_ERROR_BAD_ARGUMENTS, .bad_arguments = {text, function}};
    return false;
}

// parse.rs:57-89
void parse_error_put(struct builder *b, const struct parse_error *self) {
    switch (self->kind) {
    case PARSE_ERROR_EMPTY:
        put(b, TEXT("the value is empty"));
        return;
    case PARSE_ERROR_UNKNOWN_PROPERTY:
        put_format(b, "`{}` is not a property a transition animates", self->unknown_property);
        return;
    case PARSE_ERROR_BAD_TIME:
        put_format(b, "`{}` is not a time: a time is a number with `s` or `ms` (`0.3s`, `300ms`)",
                   self->bad_time);
        return;
    case PARSE_ERROR_BAD_EASING:
        put_format(b,
                   "`{}` is neither a time (a number with `s` or `ms`) nor an easing: linear, ease, ease-in, "
                   "ease-out, ease-in-out, step-start, step-end, cubic-bezier(), steps(), linear() or "
                   "-exact-spring()",
                   self->bad_easing);
        return;
    case PARSE_ERROR_BAD_SHAPE:
        put(b, self->bad_shape);
        return;
    case PARSE_ERROR_BAD_ARGUMENTS: {
        struct slice function = self->bad_arguments.function;
        struct slice takes = TEXT("no numbers, or three: stiffness, damping and mass");
        if (slice_is(function, "cubic-bezier"))
            takes = TEXT("four numbers: x1, y1, x2, y2");
        else if (slice_is(function, "steps"))
            takes = TEXT("a whole number of steps from 1 to 65535, then optionally a position: jump-start, "
                         "jump-end, jump-none, jump-both, start or end");
        else if (slice_is(function, "linear"))
            takes = TEXT("stops separated by commas, each a number and up to two percentages");
        put_format(b, "`{}`: `{}()` takes {}", self->bad_arguments.text, function, takes);
        return;
    }
    case PARSE_ERROR_INVALID:
        transition_error_put(b, self->invalid);
        return;
    case PARSE_ERROR_BAD_VALUE:
        put(b, self->bad_value);
        return;
    case PARSE_ERROR_INVALID_ANIMATION:
        animation_error_put(b, self->invalid_animation);
        return;
    case PARSE_ERROR_SPRING_IN_ANIMATION:
        put_format(b, "`{}`: a spring is a transition's timing function, not an animation's",
                   self->spring_in_animation);
        return;
    }
    UNREACHABLE("a parse error is one of ten kinds");
}

// parse.rs:94-185
bool transitions_parse(struct slice text, struct transitions *out, struct parse_error *error) {
    text = slice_trim(text);
    if (!text.length || slice_equal_ignore_case(text, TEXT("none"))) {
        *out = TRANSITIONS_NONE;
        return true;
    }
    struct slice_list declarations = word_split_top_level(text, ',');
    // The first declaration has a successor exactly when there are several.
    bool multiple_declarations = declarations.count > 1;
    struct transition_list list = {};
    EACH (raw, declarations) {
        struct slice decl = slice_trim(*raw);
        struct slice parts[4] = {};
        uint32_t nparts = 0;
        EACH (word, word_split_top_level(decl, ' ')) {
            if (!word->length)
                continue;
            if (nparts == 4)
                return parse_bad_shape(error,
                                       format("`{}` has more than four parts: a transition is a property, "
                                              "a duration, an easing and a delay",
                                              decl));
            parts[nparts++] = *word;
        }
        if (!nparts)
            return parse_bad_shape(
                error, format("`{}` has an empty entry: each comma separates two transitions", text));
        struct transition_property_option property = {};
        bool disabled = false;
        double duration = 0.0;
        double delay = 0.0;
        bool has_timing = false;
        struct timing_function timing = {};
        uint32_t times = 0;
        for (uint32_t i = 0; i < nparts; i++) {
            struct slice part = parts[i];
            struct f64_option time_value = word_time(part);
            if (time_value.some) {
                if (times == 0)
                    duration = time_value.value;
                else if (times == 1)
                    delay = time_value.value;
                else
                    return parse_bad_shape(error,
                                           format("`{}` has a third time: a transition takes a duration, "
                                                  "then a delay",
                                                  decl));
                times++;
            } else if (word_time_like(part) || num_is_css_number(part)) {
                // A number is never a property or an easing here: a time written without its unit.
                *error = (struct parse_error){.kind = PARSE_ERROR_BAD_TIME, .bad_time = part};
                return false;
            } else if (slice_equal_ignore_case(part, TEXT("none"))) {
                if (multiple_declarations || property.some || disabled)
                    return parse_bad_shape(
                        error, format("`{}` must name `none` as its only transition property", text));
                disabled = true;
            } else {
                struct transition_property_option named = parse_transition_property_ascii_ci(part);
                if (named.some) {
                    if (property.some || disabled)
                        return parse_bad_shape(error,
                                               format("`{}` names two properties: a transition names one "
                                                      "(`all` for every one)",
                                                      decl));
                    property = named;
                    continue;
                }
                struct timing_function value = {};
                struct parse_error easing_failure = {};
                if (parse_easing(part, &value, &easing_failure)) {
                    if (has_timing)
                        return parse_bad_shape(error,
                                               format("`{}` has two easings: a transition takes one", decl));
                    timing = value;
                    has_timing = true;
                } else if (easing_failure.kind == PARSE_ERROR_BAD_EASING && !property.some && !disabled) {
                    *error =
                        (struct parse_error){.kind = PARSE_ERROR_UNKNOWN_PROPERTY, .unknown_property = part};
                    return false;
                } else {
                    *error = easing_failure;
                    return false;
                }
            }
        }
        struct transition t = {
            .property = property.some ? property.value
                                      : (struct transition_property){.kind = TRANSITION_PROPERTY_ALL},
            .duration = duration,
            .delay = delay,
            .timing = has_timing ? timing
                                 : (struct timing_function){.kind = TIMING_FUNCTION_EASING,
                                                            .easing = {.kind = EASING_EASE}},
        };
        struct transition_error validation = {};
        if (!transition_validate(&t, &validation)) {
            *error = (struct parse_error){.kind = PARSE_ERROR_INVALID, .invalid = validation};
            return false;
        }
        if (disabled) {
            *out = TRANSITIONS_NONE;
            return true;
        }
        if (!multiple_declarations) {
            struct transition_list single = {};
            PUSH(&single, t);
            out->value = single;
            return true;
        }
        PUSH(&list, t);
    }
    struct transitions parsed = {.value = list};
    struct transition_error validation = {};
    if (!transitions_validate(&parsed, &validation)) {
        *error = (struct parse_error){.kind = PARSE_ERROR_INVALID, .invalid = validation};
        return false;
    }
    *out = parsed;
    return true;
}

// parse.rs:188-190
bool parse_time(struct slice s, double *out, struct parse_error *error) {
    struct f64_option time_value = word_time(s);
    if (!time_value.some) {
        *error = (struct parse_error){.kind = PARSE_ERROR_BAD_TIME, .bad_time = s};
        return false;
    }
    *out = time_value.value;
    return true;
}

// parse.rs:202-278
bool parse_easing(struct slice s, struct timing_function *out, struct parse_error *error) {
    struct slice_option keyword = word_keyword(s, EASING_KEYWORDS);
    if (keyword.some) {
        struct easing keyword_easing = {};
        if (slice_is(keyword.value, "linear"))
            keyword_easing.kind = EASING_LINEAR;
        else if (slice_is(keyword.value, "ease"))
            keyword_easing.kind = EASING_EASE;
        else if (slice_is(keyword.value, "ease-in"))
            keyword_easing.kind = EASING_EASE_IN;
        else if (slice_is(keyword.value, "ease-out"))
            keyword_easing.kind = EASING_EASE_OUT;
        else if (slice_is(keyword.value, "ease-in-out"))
            keyword_easing.kind = EASING_EASE_IN_OUT;
        else {
            // `step-start`, or `step-end` as the one keyword left.
            keyword_easing.kind = EASING_STEPS;
            keyword_easing.steps.count = 1;
            keyword_easing.steps.position =
                slice_is(keyword.value, "step-start") ? STEP_POSITION_JUMP_START : STEP_POSITION_JUMP_END;
        }
        *out = (struct timing_function){.kind = TIMING_FUNCTION_EASING, .easing = keyword_easing};
        return true;
    }
    struct slice_slice_pair_option call = parse_call(s);
    if (!call.some) {
        *error = (struct parse_error){.kind = PARSE_ERROR_BAD_EASING, .bad_easing = s};
        return false;
    }
    struct slice function = call.value.first;
    struct slice inner = call.value.second;
    struct easing easing = {};
    if (slice_is(function, "cubic-bezier")) {
        struct f64_x4_option numbers = parse_fixed_numbers_4(inner);
        if (!numbers.some)
            return parse_bad_arguments(s, function, error);
        easing.kind = EASING_CUBIC_BEZIER;
        easing.cubic_bezier.x1 = numbers.value.at[0];
        easing.cubic_bezier.y1 = numbers.value.at[1];
        easing.cubic_bezier.x2 = numbers.value.at[2];
        easing.cubic_bezier.y2 = numbers.value.at[3];
    } else if (slice_is(function, "steps")) {
        // A count and at most one position (CSS Easing 1 §3.1).
        if (!slice_trim(inner).length)
            return parse_bad_arguments(s, function, error);
        struct slice_list pieces = word_split_top_level(inner, ',');
        if (!pieces.count)
            return parse_bad_arguments(s, function, error);
        struct slice first = slice_trim(pieces.at[0]);
        bool has_second = pieces.count > 1;
        struct slice second = has_second ? slice_trim(pieces.at[1]) : (struct slice){};
        if (pieces.count > 2)
            return parse_bad_arguments(s, function, error);
        uint16_t count = 0;
        if (!slice_u16(first, &count))
            return parse_bad_arguments(s, function, error);
        enum step_position position = STEP_POSITION_JUMP_END;
        if (has_second) {
            struct slice_option position_keyword = word_keyword(second, STEP_POSITIONS);
            if (!position_keyword.some)
                return parse_bad_arguments(s, function, error);
            if (slice_in(position_keyword.value, "jump-start", "start"))
                position = STEP_POSITION_JUMP_START;
            else if (slice_is(position_keyword.value, "jump-none"))
                position = STEP_POSITION_JUMP_NONE;
            else if (slice_is(position_keyword.value, "jump-both"))
                position = STEP_POSITION_JUMP_BOTH;
        }
        easing.kind = EASING_STEPS;
        easing.steps.count = count;
        easing.steps.position = position;
    } else if (slice_is(function, "linear")) {
        struct linear_stop_list_option stops = parse_linear_stops(inner);
        if (!stops.some)
            return parse_bad_arguments(s, function, error);
        easing.kind = EASING_PIECEWISE_LINEAR;
        easing.piecewise_linear = stops.value;
    } else {
        // `-exact-spring()`, with its parameters or with the defaults.
        struct spring_config config = spring_config_default();
        if (slice_trim(inner).length) {
            struct f64_x3_option numbers = parse_fixed_numbers_3(inner);
            if (!numbers.some)
                return parse_bad_arguments(s, function, error);
            config = (struct spring_config){numbers.value.at[0], numbers.value.at[1], numbers.value.at[2]};
        }
        *out = (struct timing_function){.kind = TIMING_FUNCTION_SPRING, .spring = config};
        return true;
    }
    *out = (struct timing_function){.kind = TIMING_FUNCTION_EASING, .easing = easing};
    return true;
}

// parse.rs:280-294
static struct transition_property_option parse_transition_property_ascii_ci(struct slice part) {
    if (part.length > 32)
        return (struct transition_property_option){};
    for (uint32_t i = 0; i < part.length; i++)
        if ((unsigned char)part.at[i] >= 0x80)
            return (struct transition_property_option){};
    bool uppercase = false;
    for (uint32_t i = 0; i < part.length; i++)
        uppercase |= part.at[i] >= 'A' && part.at[i] <= 'Z';
    if (!uppercase)
        return transition_property_from_name(part);
    char lower[32];
    for (uint32_t i = 0; i < part.length; i++)
        lower[i] = part.at[i] >= 'A' && part.at[i] <= 'Z' ? part.at[i] + ('a' - 'A') : part.at[i];
    return transition_property_from_name((struct slice){lower, part.length});
}

// parse.rs:298-377
// `linear()`'s stops, `None` when an argument is not one, or when fewer than two are written (a
// stop with two positions is still one).
static struct linear_stop_list_option parse_linear_stops(struct slice inner) {
    if (!slice_trim(inner).length)
        return (struct linear_stop_list_option){};
    struct slice_list raws = word_split_top_level(inner, ',');
    struct linear_stop_list stops = {};
    EACH (raw, raws) {
        // CSS white space is ASCII's: a no-break space separates nothing.
        struct slice fields[3] = {};
        uint32_t field_count = 0;
        for (uint32_t i = 0; i < raw->length;) {
            while (i < raw->length && is_ascii_space((unsigned char)raw->at[i]))
                i++;
            if (i == raw->length)
                break;
            uint32_t start = i;
            while (i < raw->length && !is_ascii_space((unsigned char)raw->at[i]))
                i++;
            if (field_count < 3)
                fields[field_count] = slice_range(*raw, start, i);
            field_count++;
        }
        // More than three fields refuse, and so does none.
        if (!field_count || field_count > 3)
            return (struct linear_stop_list_option){};
        // `<number> && <percentage>{0,2}` (CSS Easing 2 §2.1): the number comes before the positions or
        // after them, not between two of them.
        double output = 0.0;
        bool has_p1 = false;
        bool has_p2 = false;
        struct slice p1 = {};
        struct slice p2 = {};
        struct f64_option first_number = word_number(fields[0]);
        if (first_number.some) {
            output = first_number.value;
            has_p1 = field_count > 1;
            p1 = fields[1];
            has_p2 = field_count > 2;
            p2 = fields[2];
        } else if (field_count == 1) {
            return (struct linear_stop_list_option){};
        } else {
            struct f64_option last_number = word_number(fields[field_count - 1]);
            if (!last_number.some)
                return (struct linear_stop_list_option){};
            output = last_number.value;
            has_p1 = true;
            p1 = fields[0];
            has_p2 = field_count == 3;
            p2 = fields[1];
        }
        if (!has_p1) {
            PUSH(&stops, ((struct linear_stop){.input = NAN, .output = output}));
            continue;
        }
        for (uint32_t k = 0; k < (has_p2 ? 2u : 1u); k++) {
            struct slice field = k ? p2 : p1;
            struct slice digits = {};
            if (!slice_strip_suffix(field, TEXT("%"), &digits))
                return (struct linear_stop_list_option){};
            struct f64_option percentage = word_number(digits);
            if (!percentage.some)
                return (struct linear_stop_list_option){};
            PUSH(&stops, ((struct linear_stop){.input = percentage.value / 100.0, .output = output}));
        }
    }
    if (raws.count < 2 || !stops.count)
        return (struct linear_stop_list_option){};

    // CSS Easing 2's fixup: default the endpoints, clamp authored positions to the greatest preceding
    // position, then evenly distribute each run of omitted positions between its authored neighbours.
    if (isnan(stops.at[0].input))
        stops.at[0].input = 0.0;
    uint32_t last = stops.count - 1;
    if (isnan(stops.at[last].input))
        stops.at[last].input = 1.0;
    double greatest = -INFINITY;
    for (uint32_t i = 0; i < stops.count; i++) {
        if (isnan(stops.at[i].input))
            continue;
        if (stops.at[i].input < greatest)
            stops.at[i].input = greatest;
        greatest = stops.at[i].input;
    }
    uint32_t start = 0;
    while (start + 1 < stops.count) {
        if (!isnan(stops.at[start + 1].input)) {
            start++;
            continue;
        }
        uint32_t end = start + 2;
        while (end < stops.count && isnan(stops.at[end].input))
            end++;
        if (end == stops.count)
            UNREACHABLE("the last linear stop has a position");
        double from = stops.at[start].input;
        double to = stops.at[end].input;
        double width = (double)(end - start);
        for (uint32_t i = start + 1; i < end; i++)
            stops.at[i].input = from + (to - from) * (double)(i - start) / width;
        start = end;
    }
    return (struct linear_stop_list_option){true, stops};
}

// parse.rs:381-385
struct slice_slice_pair_option parse_call(struct slice s) {
    struct slice_option function = word_easing_call(s);
    if (!function.some)
        return (struct slice_slice_pair_option){};
    struct slice inner = {};
    if (!slice_strip_suffix(slice_range(s, function.value.length + 1, s.length), TEXT(")"), &inner))
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {function.value, inner}};
}

// Every number of `inner`, `count` of them, or false when there are not exactly that many or one is not
// a number.
static bool parse_numbers(struct slice inner, double *out, uint32_t count) {
    if (!slice_trim(inner).length)
        return false;
    struct slice_list args = word_split_top_level(inner, ',');
    if (args.count != count)
        return false;
    for (uint32_t i = 0; i < count; i++) {
        struct f64_option number = word_number(slice_trim(args.at[i]));
        if (!number.some)
            return false;
        out[i] = number.value;
    }
    return true;
}

// parse.rs:387-401
static struct f64_x3_option parse_fixed_numbers_3(struct slice inner) {
    struct f64_x3 out = {};
    if (!parse_numbers(inner, out.at, 3))
        return (struct f64_x3_option){};
    return (struct f64_x3_option){true, out};
}

// parse.rs:387-401
static struct f64_x4_option parse_fixed_numbers_4(struct slice inner) {
    struct f64_x4 out = {};
    if (!parse_numbers(inner, out.at, 4))
        return (struct f64_x4_option){};
    return (struct f64_x4_option){true, out};
}
