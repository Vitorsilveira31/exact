// motion/src/animation/parse.rs
#include "../motion.h"

static bool parse_variation_axes(struct slice value, struct parse_error (*malformed)(void *context),
                                 void *context, struct u32_f64_pair_list *out, struct parse_error *error);

// parse.rs:741-749
struct animation_direction_option parse_direction(struct slice part) {
    struct slice_option keyword = word_keyword(
        part, TEXTS(TEXT("normal"), TEXT("reverse"), TEXT("alternate"), TEXT("alternate-reverse")));
    if (!keyword.some)
        return (struct animation_direction_option){};
    if (slice_is(keyword.value, "normal"))
        return (struct animation_direction_option){true, ANIMATION_DIRECTION_NORMAL};
    if (slice_is(keyword.value, "reverse"))
        return (struct animation_direction_option){true, ANIMATION_DIRECTION_REVERSE};
    if (slice_is(keyword.value, "alternate"))
        return (struct animation_direction_option){true, ANIMATION_DIRECTION_ALTERNATE};
    return (struct animation_direction_option){true, ANIMATION_DIRECTION_ALTERNATE_REVERSE};
}

// parse.rs:751-759
struct fill_mode_option parse_fill(struct slice part) {
    struct slice_option keyword =
        word_keyword(part, TEXTS(TEXT("none"), TEXT("forwards"), TEXT("backwards"), TEXT("both")));
    if (!keyword.some)
        return (struct fill_mode_option){};
    if (slice_is(keyword.value, "none"))
        return (struct fill_mode_option){true, FILL_MODE_NONE};
    if (slice_is(keyword.value, "forwards"))
        return (struct fill_mode_option){true, FILL_MODE_FORWARDS};
    if (slice_is(keyword.value, "backwards"))
        return (struct fill_mode_option){true, FILL_MODE_BACKWARDS};
    return (struct fill_mode_option){true, FILL_MODE_BOTH};
}

// `running` or `paused`, in any case: whether it is paused.
// parse.rs:762-764
struct bool_option parse_play_state(struct slice part) {
    struct slice_option state = word_keyword(part, TEXTS(TEXT("running"), TEXT("paused")));
    if (!state.some)
        return (struct bool_option){};
    return (struct bool_option){true, slice_is(state.value, "paused")};
}

// A CSS `<custom-ident>` (or a quoted string): not a CSS-wide keyword nor
// `default`, which CSS also reserves (CSS Values 4 §4.2).
// parse.rs:768-798
bool parse_is_name(struct slice part) {
    if (part.length >= 2
        && ((slice_starts(part, TEXT("\"")) && slice_ends(part, TEXT("\"")))
            || (slice_starts(part, TEXT("'")) && slice_ends(part, TEXT("'")))))
        return true;
    if (!part.length)
        return false;
    unsigned char first = part.at[0];
    bool starts = is_ascii_letter(first) || first == '_'
                  || (first == '-' && part.length > 1 && !is_ascii_digit(part.at[1]));
    if (!starts)
        return false;
    for (uint32_t i = 0; i < part.length; i++) {
        unsigned char c = part.at[i];
        if (!is_ascii_alphanumeric(c) && c != '-' && c != '_')
            return false;
    }
    return !word_keyword(part, TEXTS(TEXT("initial"), TEXT("inherit"), TEXT("unset"), TEXT("revert"),
                                     TEXT("revert-layer"), TEXT("default")))
                .some;
}

// parse.rs:800-803
struct f64_option parse_length(struct slice value) {
    struct slice_option stripped = word_strip_unit(value, TEXT("px"));
    return word_number(stripped.some ? stripped.value : value);
}

// parse.rs:812-818
struct property_property_motion_property_value_motion_property_value_option_triple_list
parsed_values_as_slice(const struct parsed_values *self) {
    switch (self->kind) {
    case PARSED_VALUES_ONE:
        return (struct property_property_motion_property_value_motion_property_value_option_triple_list){
            (void *)self->one.at, 1, 0};
    case PARSED_VALUES_TWO:
        return (struct property_property_motion_property_value_motion_property_value_option_triple_list){
            (void *)self->two.at, 2, 0};
    case PARSED_VALUES_MANY:
        return self->many;
    }
    UNREACHABLE("parsed values kind");
}

// The refusal of a value that a property does not take. Its text names the whole value as written.
struct bad_value_context {
    enum property_property property;
    struct slice value;
};

static struct parse_error bad_value_error(void *context) {
    struct bad_value_context *bad = context;
    return (struct parse_error){
        .kind = PARSE_ERROR_BAD_VALUE,
        .bad_value =
            format("`{}` is not a value `{}` takes", bad->value, property_property_name(bad->property)),
    };
}

static bool refuse_value(struct bad_value_context *bad, struct parse_error *error) {
    *error = bad_value_error(bad);
    return false;
}

// A colour, or `light-dark(light, dark)` whose dark value is `night`.
static bool parse_colour(struct slice text, struct bad_value_context *bad,
                         struct motion_property_value *light, struct motion_property_value_option *night,
                         struct parse_error *error) {
    text = slice_trim(text);
    if (slice_starts(text, TEXT("light-dark(")) && slice_ends(text, TEXT(")"))) {
        struct slice_list parts = word_split_top_level(slice_range(text, 11, text.length - 1), ',');
        if (parts.count != 2)
            return refuse_value(bad, error);
        struct motion_property_value_option lit = motion_color_parse(parts.at[0]);
        if (!lit.some)
            return refuse_value(bad, error);
        struct motion_property_value_option dark = motion_color_parse(parts.at[1]);
        if (!dark.some)
            return refuse_value(bad, error);
        *light = lit.value;
        *night = dark;
        return true;
    }
    struct motion_property_value_option colour = motion_color_parse(text);
    if (!colour.some)
        return refuse_value(bad, error);
    *light = colour.value;
    *night = (struct motion_property_value_option){};
    return true;
}

// One declaration's values: usually one property's, a `light-dark()` colour's dark value beside it
// (LLP 1062 D9), and `box-shadow`'s two halves, its geometry and its colour.
// parse.rs:824-905
bool parse_keyframe_values(enum property_property property, struct slice value, struct parsed_values *out,
                           struct parse_error *error) {
    struct bad_value_context bad = {property, value};
    if (property_property_is_color(property)) {
        struct motion_property_value light = {};
        struct motion_property_value_option night = {};
        TRY(parse_colour(value, &bad, &light, &night, error));
        out->kind = PARSED_VALUES_ONE;
        out->one.at[0] = (struct property_property_motion_property_value_motion_property_value_option_triple){
            property, light, night};
        return true;
    }
    if (property == PROPERTY_PROPERTY_FONT_VARIATION_SETTINGS) {
        struct u32_f64_pair_list axes = {};
        TRY(parse_variation_axes(slice_trim(value), bad_value_error, &bad, &axes, error));
        out->kind = PARSED_VALUES_MANY;
        out->many =
            (struct property_property_motion_property_value_motion_property_value_option_triple_list){};
        EACH (axis, axes)
            PUSH(&out->many, {property, motion_property_value_axis(axis->first, axis->second), {}});
        return true;
    }
    // `none` is CSS's transparent, zero-length shadow, which a shadow interpolates from and to.
    if (property == PROPERTY_PROPERTY_BOX_SHADOW
        && slice_equal_ignore_case(slice_trim(value), TEXT("none"))) {
        out->kind = PARSED_VALUES_TWO;
        out->two.at[0] = (struct property_property_motion_property_value_motion_property_value_option_triple){
            PROPERTY_PROPERTY_BOX_SHADOW, MOTION_PROPERTY_VALUE_ZERO, {}};
        out->two.at[1] = (struct property_property_motion_property_value_motion_property_value_option_triple){
            PROPERTY_PROPERTY_SHADOW_COLOR, MOTION_PROPERTY_VALUE_ZERO, {}};
        return true;
    }
    if (property == PROPERTY_PROPERTY_BOX_SHADOW) {
        // `<x> <y> [<blur>] <colour>`, one outer shadow, the colour last.
        struct slice parts[4] = {};
        uint32_t nparts = 0;
        struct slice_list split = word_split_top_level(slice_trim(value), ' ');
        EACH (p, split) {
            if (!p->length)
                continue;
            if (nparts == 4)
                return refuse_value(&bad, error);
            parts[nparts++] = *p;
        }
        if (nparts != 3 && nparts != 4)
            return refuse_value(&bad, error);
        struct f64_option x = parse_length(parts[0]);
        struct f64_option y = parse_length(parts[1]);
        if (!x.some || !y.some)
            return refuse_value(&bad, error);
        double blur = 0.0;
        if (nparts == 4) {
            struct f64_option radius = parse_length(parts[2]);
            if (!radius.some || radius.value < 0.0)
                return refuse_value(&bad, error);
            blur = radius.value;
        }
        struct motion_property_value light = {};
        struct motion_property_value_option night = {};
        TRY(parse_colour(parts[nparts - 1], &bad, &light, &night, error));
        out->kind = PARSED_VALUES_TWO;
        out->two.at[0] = (struct property_property_motion_property_value_motion_property_value_option_triple){
            PROPERTY_PROPERTY_BOX_SHADOW, motion_property_value_four(x.value, y.value, blur, 0.0), {}};
        out->two.at[1] = (struct property_property_motion_property_value_motion_property_value_option_triple){
            PROPERTY_PROPERTY_SHADOW_COLOR, light, night};
        return true;
    }
    struct motion_property_value parsed = {};
    TRY(parse_keyframe_value(property, value, &parsed, error));
    out->kind = PARSED_VALUES_ONE;
    out->one.at[0] = (struct property_property_motion_property_value_motion_property_value_option_triple){
        property, parsed, {}};
    return true;
}

// A number, or a percentage of one (divided by a hundred).
static struct f64_option parse_number_or_percent(struct slice text) {
    if (!slice_ends(text, TEXT("%")))
        return word_number(text);
    struct f64_option number = word_number(slice_range(text, 0, text.length - 1));
    if (number.some)
        number.value /= 100.0;
    return number;
}

// One `translate` component: a length in `x`, or a percentage of the box in `percent`.
static bool parse_translate_axis(struct slice part, double *x, double *percent) {
    if (slice_ends(part, TEXT("%"))) {
        struct f64_option number = word_number(slice_range(part, 0, part.length - 1));
        if (!number.some || !isfinite(number.value))
            return false;
        *x = 0.0;
        *percent = number.value;
        return true;
    }
    struct f64_option length = parse_length(part);
    if (!length.some)
        return false;
    *x = length.value;
    *percent = 0.0;
    return true;
}

// parse.rs:907-1004
bool parse_keyframe_value(enum property_property property, struct slice value,
                          struct motion_property_value *out, struct parse_error *error) {
    struct bad_value_context bad = {property, value};
    switch (property) {
    // A length or a percentage of the box per axis:
    // lengths in x and y, percentages in z and w.
    case PROPERTY_PROPERTY_TRANSLATE: {
        struct slice_list parts = slice_split_whitespace(value);
        if (parts.count == 0 || parts.count > 2)
            return refuse_value(&bad, error);
        double x = 0.0, px = 0.0, y = 0.0, py = 0.0;
        if (!parse_translate_axis(parts.at[0], &x, &px))
            return refuse_value(&bad, error);
        if (parts.count == 2 && !parse_translate_axis(parts.at[1], &y, &py))
            return refuse_value(&bad, error);
        *out = motion_property_value_four(x, y, px, py);
        return true;
    }
    case PROPERTY_PROPERTY_ROTATE: {
        struct slice_option stripped = word_strip_unit(value, TEXT("deg"));
        struct f64_option degrees = word_number(stripped.some ? stripped.value : value);
        if (!degrees.some)
            return refuse_value(&bad, error);
        *out = motion_property_value_scalar(degrees.value);
        return true;
    }
    case PROPERTY_PROPERTY_SCALE: {
        struct slice_list parts = slice_split_ascii_whitespace(value);
        if (parts.count == 0 || parts.count > 2)
            return refuse_value(&bad, error);
        struct f64_option x = parse_number_or_percent(parts.at[0]);
        if (!x.some)
            return refuse_value(&bad, error);
        double y = x.value;
        if (parts.count == 2) {
            struct f64_option factor = parse_number_or_percent(parts.at[1]);
            if (!factor.some)
                return refuse_value(&bad, error);
            y = factor.value;
        }
        *out = motion_property_value_new(x.value, y);
        return true;
    }
    case PROPERTY_PROPERTY_OPACITY: {
        struct f64_option opacity = parse_number_or_percent(value);
        if (!opacity.some)
            return refuse_value(&bad, error);
        *out = motion_property_value_scalar(opacity.value);
        return true;
    }
    case PROPERTY_PROPERTY_STROKE_DASHOFFSET:
    case PROPERTY_PROPERTY_R:
    case PROPERTY_PROPERTY_HEIGHT:
    case PROPERTY_PROPERTY_CX:
    case PROPERTY_PROPERTY_CY:
    case PROPERTY_PROPERTY_X:
    case PROPERTY_PROPERTY_Y:
    case PROPERTY_PROPERTY_RX:
    case PROPERTY_PROPERTY_RY: {
        struct f64_option length = parse_length(value);
        if (!length.some)
            return refuse_value(&bad, error);
        *out = motion_property_value_scalar(length.value);
        return true;
    }
    // CSS Fonts 4 §2.2: a number in [1, 1000] or an absolute keyword;
    // `bolder` and `lighter` are relative to a parent no keyframe has.
    case PROPERTY_PROPERTY_FONT_WEIGHT: {
        struct slice_option keyword = word_keyword(value, TEXTS(TEXT("normal"), TEXT("bold")));
        double weight = 0.0;
        if (keyword.some) {
            weight = slice_is(keyword.value, "normal") ? 400.0 : 700.0;
        } else {
            struct f64_option number = word_number(value);
            if (!number.some || !(number.value >= 1.0 && number.value <= 1000.0))
                return refuse_value(&bad, error);
            weight = number.value;
        }
        *out = motion_property_value_scalar(weight);
        return true;
    }
    // CSS Fonts 4 §2.4: a non-negative percentage or a keyword.
    case PROPERTY_PROPERTY_FONT_STRETCH: {
        static const struct slice_f64_pair KEYWORDS[] = {
            {TEXT("ultra-condensed"), 50.0}, {TEXT("extra-condensed"), 62.5}, {TEXT("condensed"), 75.0},
            {TEXT("semi-condensed"), 87.5},  {TEXT("normal"), 100.0},         {TEXT("semi-expanded"), 112.5},
            {TEXT("expanded"), 125.0},       {TEXT("extra-expanded"), 150.0}, {TEXT("ultra-expanded"), 200.0},
        };
        for (uint32_t i = 0; i < sizeof KEYWORDS / sizeof *KEYWORDS; i++) {
            if (slice_equal_ignore_case(value, KEYWORDS[i].first)) {
                *out = motion_property_value_scalar(KEYWORDS[i].second);
                return true;
            }
        }
        if (!slice_ends(value, TEXT("%")))
            return refuse_value(&bad, error);
        struct f64_option percent = word_number(slice_range(value, 0, value.length - 1));
        if (!percent.some || !(percent.value >= 0.0))
            return refuse_value(&bad, error);
        *out = motion_property_value_scalar(percent.value);
        return true;
    }
    default:
        if (property_property_is_color(property)) {
            struct motion_property_value_option colour = motion_color_parse(value);
            if (!colour.some)
                return refuse_value(&bad, error);
            *out = colour.value;
            return true;
        }
        return refuse_value(&bad, error);
    }
}

// One `font-variation-settings` item: a quoted four-character tag (U+0020–U+007E) and a number.
static bool parse_variation_axis(struct slice item, uint32_t *tag, double *number) {
    if (!item.length || (item.at[0] != '"' && item.at[0] != '\''))
        return false;
    unsigned char quote = item.at[0];
    struct slice rest = slice_from(item, 1);
    uint32_t close = 0;
    while (close < rest.length && rest.at[close] != quote)
        close++;
    if (close == rest.length)
        return false;
    struct slice name = slice_to(rest, close);
    if (name.length != 4)
        return false;
    for (uint32_t i = 0; i < 4; i++) {
        unsigned char b = name.at[i];
        if (b < 0x20 || b > 0x7e)
            return false;
    }
    struct f64_option value = word_number(slice_trim(slice_from(rest, close + 1)));
    if (!value.some || !isfinite(value.value))
        return false;
    unsigned char b0 = name.at[0], b1 = name.at[1], b2 = name.at[2], b3 = name.at[3];
    *tag = (uint32_t)b0 << 24 | (uint32_t)b1 << 16 | (uint32_t)b2 << 8 | b3;
    *number = value.value;
    return true;
}

// parse.rs:1012-1044
// A `font-variation-settings` list (CSS Fonts 4 §7.2): a quoted four-character tag (U+0020–U+007E)
// and a number, comma-separated; a tag named twice keeps its last value in its first place.
// `normal`, which names no axis, is refused here: a keyframe's axes interpolate one by one with the
// other keyframes', so each keyframe names the same ones. `malformed` is the refusal of an item
// that is not an axis.
static bool parse_variation_axes(struct slice value, struct parse_error (*malformed)(void *context),
                                 void *context, struct u32_f64_pair_list *out, struct parse_error *error) {
    if (slice_equal_ignore_case(value, TEXT("normal"))) {
        *error = (struct parse_error){
            .kind = PARSE_ERROR_BAD_VALUE,
            .bad_value = TEXT("`normal` names no axes, and a keyframe's `font-variation-settings` names the "
                              "axes it animates: `\"wght\" 400`"),
        };
        return false;
    }
    struct u32_f64_pair_list axes = {};
    EACH (item, slice_split(value, TEXT(","))) {
        uint32_t tag = 0;
        double number = 0.0;
        if (!parse_variation_axis(slice_trim(*item), &tag, &number)) {
            *error = malformed(context);
            return false;
        }
        bool repeated = false;
        EACH (axis, axes) {
            if (axis->first == tag) {
                axis->second = number;
                repeated = true;
                break;
            }
        }
        if (repeated)
            continue;
        if (axes.count >= PARSE_MAX_AXES) {
            *error = (struct parse_error){
                .kind = PARSE_ERROR_BAD_VALUE,
                .bad_value =
                    format("`{}` names more than {} axes: `font-variation-settings` takes at most {}", value,
                           PARSE_MAX_AXES, PARSE_MAX_AXES),
            };
            return false;
        }
        PUSH(&axes, {tag, number});
    }
    *out = axes;
    return true;
}
