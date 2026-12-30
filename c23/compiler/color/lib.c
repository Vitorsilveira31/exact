// color/src/lib.rs
#include "color.h"

const struct f64_x3_x3 P3_TO_XYZ = {{
    {{0.4865709486482162, 0.26566769316909306, 0.1982172852343625}},
    {{0.2289745640697488, 0.6917385218365064, 0.079286914093745}},
    {{0.0, 0.04511338185890264, 1.043944368900976}},
}};
const struct f64_x3_x3 A98_TO_XYZ = {{
    {{0.5766690429101305, 0.1855582379065463, 0.1882286462349947}},
    {{0.29734497525053605, 0.6273635662554661, 0.0752914584939978}},
    {{0.02703136138641234, 0.07068885253582723, 0.9913375368376388}},
}};
const struct f64_x3_x3 PROPHOTO_TO_XYZ_D50 = {{
    {{0.7977666449006423, 0.13518129740053308, 0.0313477341283922}},
    {{0.2880748288194013, 0.711835234241873, 0.00008993693872564}},
    {{0.0, 0.0, 0.8251046025104602}},
}};
const struct f64_x3_x3 REC2020_TO_XYZ = {{
    {{0.6369580483012914, 0.14461690358620832, 0.1688809751641721}},
    {{0.2627002120112671, 0.6779980715188708, 0.05930171646986196}},
    {{0.0, 0.028072693049087428, 1.060985057710791}},
}};
static const struct slice_slice_size_triple COLOR_PROFILES_1[] = {
    {TEXT("--dci-p3"), TEXT("kCGColorSpaceDCIP3"), 3},
    {TEXT("--rec709"), TEXT("kCGColorSpaceITUR_709"), 3},
    {TEXT("--rec2020-srgb-transfer"), TEXT("kCGColorSpaceITUR_2020_sRGBGamma"), 3},
    {TEXT("--rec2020-linear"), TEXT("kCGColorSpaceLinearITUR_2020"), 3},
    {TEXT("--display-p3-pq"), TEXT("kCGColorSpaceDisplayP3_PQ"), 3},
    {TEXT("--display-p3-hlg"), TEXT("kCGColorSpaceDisplayP3_HLG"), 3},
    {TEXT("--rec709-pq"), TEXT("kCGColorSpaceITUR_709_PQ"), 3},
    {TEXT("--rec709-hlg"), TEXT("kCGColorSpaceITUR_709_HLG"), 3},
    {TEXT("--aces-cg"), TEXT("kCGColorSpaceACESCGLinear"), 3},
    {TEXT("--romm-rgb"), TEXT("kCGColorSpaceROMMRGB"), 3},
    {TEXT("--gray-gamma-2.2"), TEXT("kCGColorSpaceGenericGrayGamma2_2"), 1},
    {TEXT("--gray-linear"), TEXT("kCGColorSpaceLinearGray"), 1},
};
const struct slice_slice_size_triple_list COLOR_PROFILES = {(void *)COLOR_PROFILES_1, 12, 0};

static struct space_option space_from_color_ident(struct slice s);
static struct color_parsed_option color_parse_inner(struct slice input,
                                                    struct legacy_arg_option (*polar_hue)(struct slice),
                                                    bool computed);

// lib.rs:66-87
struct slice space_name(enum space self) {
    switch (self) {
    case SPACE_SRGB:
        return TEXT("srgb");
    case SPACE_SRGB_LINEAR:
        return TEXT("srgb-linear");
    case SPACE_DISPLAY_P3:
        return TEXT("display-p3");
    case SPACE_DISPLAY_P3_LINEAR:
        return TEXT("display-p3-linear");
    case SPACE_A98_RGB:
        return TEXT("a98-rgb");
    case SPACE_PROPHOTO_RGB:
        return TEXT("prophoto-rgb");
    case SPACE_REC2020:
        return TEXT("rec2020");
    case SPACE_XYZ_D50:
        return TEXT("xyz-d50");
    case SPACE_XYZ_D65:
        return TEXT("xyz-d65");
    case SPACE_LAB:
        return TEXT("lab");
    case SPACE_LCH:
        return TEXT("lch");
    case SPACE_OKLAB:
        return TEXT("oklab");
    case SPACE_OKLCH:
        return TEXT("oklch");
    case SPACE_REC2100_PQ:
        return TEXT("rec2100-pq");
    case SPACE_REC2100_HLG:
        return TEXT("rec2100-hlg");
    case SPACE_REC2100_LINEAR:
        return TEXT("rec2100-linear");
    case SPACE_HSL:
        return TEXT("hsl");
    case SPACE_HWB:
        return TEXT("hwb");
    }
    UNREACHABLE("space_name: no such space");
}

// lib.rs:89-94
bool space_is_function(enum space self) {
    return self == SPACE_LAB || self == SPACE_LCH || self == SPACE_OKLAB || self == SPACE_OKLCH
           || self == SPACE_HSL || self == SPACE_HWB;
}

// lib.rs:97-102
bool space_is_hdr(enum space self) {
    return self == SPACE_REC2100_PQ || self == SPACE_REC2100_HLG || self == SPACE_REC2100_LINEAR;
}

// lib.rs:104-120
static struct space_option space_from_color_ident(struct slice s) {
    static const struct {
        const char *name;
        enum space space;
    } IDENTS[] = {
        {"srgb", SPACE_SRGB},
        {"srgb-linear", SPACE_SRGB_LINEAR},
        {"display-p3", SPACE_DISPLAY_P3},
        {"display-p3-linear", SPACE_DISPLAY_P3_LINEAR},
        {"a98-rgb", SPACE_A98_RGB},
        {"prophoto-rgb", SPACE_PROPHOTO_RGB},
        {"rec2020", SPACE_REC2020},
        {"xyz-d50", SPACE_XYZ_D50},
        {"xyz", SPACE_XYZ_D65},
        {"xyz-d65", SPACE_XYZ_D65},
        {"rec2100-pq", SPACE_REC2100_PQ},
        {"rec2100-hlg", SPACE_REC2100_HLG},
        {"rec2100-linear", SPACE_REC2100_LINEAR},
    };
    uint8_t scratch[20] = {};
    struct u8_list buffer = {scratch, 20, 20};
    struct u8_list_option key = legacy_ascii_key(s, &buffer);
    if (!key.some)
        return (struct space_option){};
    struct slice text = {(const char *)key.value.at, key.value.count};
    for (size_t i = 0; i < sizeof IDENTS / sizeof IDENTS[0]; i++)
        if (slice_is(text, IDENTS[i].name))
            return (struct space_option){true, IDENTS[i].space};
    return (struct space_option){};
}

// lib.rs:123-131
struct f64_x3 space_percent(enum space self) {
    switch (self) {
    case SPACE_LAB:
        return (struct f64_x3){{100.0, 125.0, 125.0}};
    case SPACE_LCH:
        return (struct f64_x3){{100.0, 150.0, 0.0}};
    case SPACE_OKLAB:
        return (struct f64_x3){{1.0, 0.4, 0.4}};
    case SPACE_OKLCH:
        return (struct f64_x3){{1.0, 0.4, 0.0}};
    default:
        return (struct f64_x3){{1.0, 1.0, 1.0}};
    }
}

// lib.rs:164-166
struct color_parsed_option color_parse(struct slice input) {
    return color_parse_inner(input, legacy_component, false);
}

// The `Parsed::Wide` of a modern colour, or none.
static struct color_parsed_option color_parsed_wide(struct wide_option w) {
    if (!w.some)
        return (struct color_parsed_option){};
    return (struct color_parsed_option){true, {.kind = COLOR_PARSED_WIDE, .wide = w.value}};
}

// lib.rs:210-257
static struct color_parsed_option color_parse_inner(struct slice input,
                                                    struct legacy_arg_option (*polar_hue)(struct slice),
                                                    bool computed) {
    struct slice s = legacy_trim(input);
    if (!s.length)
        return (struct color_parsed_option){};
    if (s.at[0] == '#') {
        struct rgba8_option hex = legacy_hex_color(slice_from(s, 1));
        if (!hex.some)
            return (struct color_parsed_option){};
        return (struct color_parsed_option){true, color_from_bytes(hex.value)};
    }
    if (s.at[s.length - 1] == ')') {
        struct slice name = {}, body = {};
        if (!slice_split_once(slice_to(s, s.length - 1), TEXT("("), &name, &body))
            return (struct color_parsed_option){};
        uint8_t scratch[5] = {};
        struct u8_list buffer = {scratch, 5, 5};
        struct u8_list_option key_option = legacy_ascii_key(name, &buffer);
        if (!key_option.some)
            return (struct color_parsed_option){};
        struct slice key = {(const char *)key_option.value.at, key_option.value.count};
        if (slice_is(key, "color")) {
            struct slice color = legacy_trim_start(body);
            uint32_t end = 0;
            while (end < color.length && !legacy_is_css_space((uint8_t)color.at[end]))
                end++;
            if (end == color.length)
                return (struct color_parsed_option){};
            struct space_option space = space_from_color_ident(slice_to(color, end));
            if (!space.some)
                return (struct color_parsed_option){};
            return color_parsed_wide(color_wide_space(space.value, slice_from(color, end), polar_hue));
        }
        if (slice_is(key, "lab"))
            return color_parsed_wide(color_wide_space(SPACE_LAB, body, polar_hue));
        if (slice_is(key, "lch"))
            return color_parsed_wide(color_wide_space(SPACE_LCH, body, polar_hue));
        if (slice_is(key, "oklab"))
            return color_parsed_wide(color_wide_space(SPACE_OKLAB, body, polar_hue));
        if (slice_is(key, "oklch"))
            return color_parsed_wide(color_wide_space(SPACE_OKLCH, body, polar_hue));
        struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option parsed =
            legacy_function_key(key_option.value, body, computed);
        if (!parsed.some)
            return (struct color_parsed_option){};
        enum space space = SPACE_SRGB;
        switch (parsed.value.fourth) {
        case LEGACY_SPACE_SRGB:
            space = SPACE_SRGB;
            break;
        case LEGACY_SPACE_HSL:
            space = SPACE_HSL;
            break;
        case LEGACY_SPACE_HWB:
            space = SPACE_HWB;
            break;
        }
        struct wide wide = {.space = space,
                            .c = parsed.value.second,
                            .alpha = parsed.value.first.a,
                            .missing = parsed.value.third};
        return (struct color_parsed_option){
            true, {.kind = COLOR_PARSED_LEGACY, .legacy = {parsed.value.first, wide}}};
    }
    if (s.length == 12 && slice_is_ignore_case(s, "currentcolor"))
        return (struct color_parsed_option){true, {.kind = COLOR_PARSED_CURRENT}};
    struct rgba8_option simple = legacy_simple(s);
    if (!simple.some)
        return (struct color_parsed_option){};
    return (struct color_parsed_option){true, color_from_bytes(simple.value)};
}

// lib.rs:260-262
struct color_parsed color_from_bytes(struct rgba8 c) {
    return (struct color_parsed){.kind = COLOR_PARSED_LEGACY, .legacy = {c, color_bytes(c)}};
}

// lib.rs:264-267
struct wide color_bytes(struct rgba8 c) {
    struct f64_x3 c3 = {{c.r / 255.0, c.g / 255.0, c.b / 255.0}};
    return wide_new(SPACE_SRGB, c3, c.a);
}

// Separators of a mended word: `split_inclusive` and `trim_end_matches` in `color_refusal`
// use these, which are not CSS's white space.
static bool refusal_separator(char c) {
    return c == ',' || c == '/' || c == ' ' || c == '\t' || c == '\n';
}

static bool refusal_sign(char c) {
    return c == '+' || c == '-';
}

static bool refusal_exponent(char c) {
    return c == 'e' || c == 'E';
}

static bool refusal_digit_or_dot(char c) {
    return is_ascii_digit((uint8_t)c) || c == '.';
}

static bool refusal_number_char(char c) {
    return is_ascii_digit((uint8_t)c) || refusal_sign(c) || c == '.' || refusal_exponent(c);
}

// Whether every character of `text` passes `test`.
static bool refusal_all(struct slice text, bool (*test)(char)) {
    for (uint32_t i = 0; i < text.length; i++)
        if (!test(text.at[i]))
            return false;
    return true;
}

// The unit a word ends with, or none.
static struct slice refusal_unit(struct slice word) {
    static const struct slice UNITS[] = {TEXT("%"), TEXT("deg"), TEXT("grad"), TEXT("rad"), TEXT("turn")};
    for (size_t i = 0; i < sizeof UNITS / sizeof UNITS[0]; i++)
        if (slice_ends(word, UNITS[i]))
            return UNITS[i];
    return (struct slice){};
}

static bool refusal_function(struct slice name) {
    return slice_in(name, "rgb", "rgba", "hsl", "hsla", "hwb", "lab", "lch", "oklab", "oklch", "color");
}

// Whether `name(body)` reads as a colour.
static bool refusal_reads(struct slice name, struct slice body) {
    return color_parse(format("{}({})", name, body)).some;
}

// The components of `parts` in the space-separated syntax, the alpha after a `/`.
static struct slice refusal_spaced(struct slice_list parts) {
    if (parts.count == 4)
        return format("{} / {}", slice_join(SUBLIST(parts, 0, 3), TEXT(" ")), parts.at[3]);
    return slice_join(parts, TEXT(" "));
}

// `message` when `ok`, else none.
static struct slice_option refusal_then(bool ok, struct slice message) {
    return ok ? (struct slice_option){true, message} : (struct slice_option){};
}

// lib.rs:272-397
struct slice_option color_refusal(struct slice input) {
    struct slice trimmed = legacy_trim(input);
    if (!slice_ends(trimmed, TEXT(")")) || slice_find(trimmed, TEXT("("), 0) == NONE)
        return (struct slice_option){};
    if (color_parse(trimmed).some)
        return (struct slice_option){};
    struct slice s = slice_ascii_lower(trimmed);
    uint32_t open = slice_find(s, TEXT("("), 0);
    if (open == NONE)
        return (struct slice_option){};
    struct slice name = slice_to(s, open);
    struct slice body = {};
    if (!slice_strip_suffix(slice_from(s, open + 1), TEXT(")"), &body))
        return (struct slice_option){};
    if (!refusal_function(name)) {
        struct slice bare = legacy_trim(name);
        return refusal_then(refusal_function(bare) && refusal_reads(bare, body),
                            TEXT("a function's `(` follows its name with no space between: `rgb(…)`, "
                                 "not `rgb (…)` (CSS Syntax 3 §4.3.4)"));
    }
    if (slice_is(name, "color") && slice_starts(legacy_trim_start(body), TEXT("--")))
        return (struct slice_option){};

    struct builder mended = {};
    bool malformed = false;
    for (uint32_t start = 0; start < body.length;) {
        uint32_t stop = start;
        while (stop < body.length && !refusal_separator(body.at[stop]))
            stop++;
        if (stop < body.length)
            stop++;
        struct slice piece = slice_range(body, start, stop);
        start = stop;
        uint32_t word_end = piece.length;
        while (word_end > 0 && refusal_separator(piece.at[word_end - 1]))
            word_end--;
        struct slice word = slice_to(piece, word_end);
        struct slice unit = refusal_unit(word);
        struct slice token = slice_to(word, word.length - unit.length);
        bool numeric =
            token.length > 0
            && (refusal_digit_or_dot(token.at[0])
                || (refusal_sign(token.at[0]) && token.length > 1 && refusal_digit_or_dot(token.at[1])));
        bool chars = refusal_all(token, refusal_number_char);
        bool signs = true;
        uint32_t exponents = 0;
        for (uint32_t i = 0; i < token.length; i++) {
            if (refusal_exponent(token.at[i]))
                exponents++;
            if (i > 0 && refusal_sign(token.at[i]) && !refusal_exponent(token.at[i - 1]))
                signs = false;
        }
        if (numeric && chars && signs && exponents <= 1 && !num_is_css_number(token)) {
            malformed = true;
            put_byte(&mended, '0');
            put(&mended, unit);
        } else {
            put(&mended, word);
        }
        put(&mended, slice_from(piece, word.length));
    }
    if (malformed)
        return refusal_then(refusal_reads(name, built(&mended)),
                            TEXT("a number's `.` is followed by a digit, and its exponent's `e` by digits: "
                                 "`5` or `5.0`, not `5.` (CSS Syntax 3 §4.3.13)"));

    if (!slice_contains(body, TEXT(","))) {
        struct slice_list words = legacy_words(body);
        uint32_t count = slice_is(name, "color") ? 5 : 4;
        if (words.count != count)
            return (struct slice_option){};
        struct slice slashed =
            format("{} / {}", slice_join(SUBLIST(words, 0, count - 1), TEXT(" ")), words.at[count - 1]);
        return refusal_then(!slice_contains(body, TEXT("/")) && refusal_reads(name, slashed),
                            TEXT("the space-separated syntax puts a `/` before the alpha: "
                                 "`rgb(255 0 0 / 0.5)` (CSS Color 4 §4.1.1)"));
    }
    struct slice_list parts = slice_split(body, TEXT(","));
    for (uint32_t i = 0; i < parts.count; i++)
        parts.at[i] = legacy_trim(parts.at[i]);
    if (!slice_in(name, "rgb", "rgba", "hsl", "hsla"))
        return refusal_then(refusal_reads(name, refusal_spaced(parts)),
                            TEXT("only `rgb()` and `hsl()` take the comma-separated syntax: separate the "
                                 "components with spaces (CSS Color 4 §4.1.2)"));
    for (uint32_t i = 0; i < parts.count; i++)
        if (slice_is(parts.at[i], "none"))
            return refusal_then(refusal_reads(name, refusal_spaced(parts)),
                                TEXT("the comma-separated syntax takes no `none`; the space-separated one "
                                     "does: `rgb(none 0 0)` (CSS Color 4 §4.1.2)"));
    if (parts.count < 3)
        return (struct slice_option){};
    uint32_t pct = 0;
    for (uint32_t i = 0; i < 3; i++)
        if (slice_ends(parts.at[i], TEXT("%")))
            pct++;
    if (slice_starts(name, TEXT("rgb")) && pct != 0 && pct != 3) {
        struct slice_list numbers = {};
        for (uint32_t i = 0; i < parts.count; i++) {
            struct slice p = parts.at[i];
            struct f64_option v = {};
            if (slice_ends(p, TEXT("%")))
                v = num_css_f64(slice_to(p, p.length - 1));
            if (v.some && i < 3)
                PUSH(&numbers, js(v.value * 255.0 / 100.0));
            else
                PUSH(&numbers, p);
        }
        return refusal_then(refusal_reads(name, slice_join(numbers, TEXT(", "))),
                            TEXT("the comma-separated syntax takes three numbers or three percentages, not "
                                 "both: `rgb(255, 0, 0)` or `rgb(100%, 0%, 0%)` (CSS Color 4 §5.1)"));
    }
    if (slice_starts(name, TEXT("hsl"))
        && !(slice_ends(parts.at[1], TEXT("%")) && slice_ends(parts.at[2], TEXT("%")))) {
        struct slice_list mended_parts = COPY(parts);
        for (uint32_t i = 1; i < 3; i++)
            if (!slice_ends(mended_parts.at[i], TEXT("%")))
                mended_parts.at[i] = format("{}%", mended_parts.at[i]);
        return refusal_then(refusal_reads(name, slice_join(mended_parts, TEXT(", "))),
                            TEXT("`hsl()`'s comma-separated syntax takes its saturation and lightness as "
                                 "percentages: `hsl(120, 100%, 50%)` (CSS Color 4 §7)"));
    }
    return (struct slice_option){};
}

// Clamp as `f64::clamp` does: a NaN stays NaN.
static double color_clamp(double v, double low, double high) {
    if (v < low)
        v = low;
    if (v > high)
        v = high;
    return v;
}

// lib.rs:414-463
struct wide_option color_wide_space(enum space space, struct slice body,
                                    struct legacy_arg_option (*polar_hue)(struct slice)) {
    if (slice_contains(body, TEXT(",")))
        return (struct wide_option){};
    struct slice_x3_slice_option_pair_option args = legacy_args(body);
    if (!args.some)
        return (struct wide_option){};
    struct slice_x3 parts = args.value.first;
    bool polar = space == SPACE_LCH || space == SPACE_OKLCH;
    struct legacy_arg c[3];
    for (uint32_t i = 0; i < 3; i++) {
        struct legacy_arg_option arg =
            (i == 2 && polar) ? polar_hue(parts.at[2]) : legacy_component(parts.at[i]);
        if (!arg.some)
            return (struct wide_option){};
        c[i] = arg.value;
    }
    struct f64_x3 pct = space_percent(space);
    struct f64_x3 v = {};
    for (uint32_t i = 0; i < 3; i++) {
        bool hue = polar && i == 2;
        switch (c[i].kind) {
        case LEGACY_ARG_NONE:
            v.at[i] = 0.0;
            break;
        case LEGACY_ARG_NUM:
            v.at[i] = c[i].num;
            break;
        case LEGACY_ARG_ANGLE:
            if (!hue)
                return (struct wide_option){};
            v.at[i] = c[i].angle;
            break;
        case LEGACY_ARG_PCT:
            if (hue)
                return (struct wide_option){};
            v.at[i] = c[i].pct / 100.0 * pct.at[i];
            break;
        }
    }
    switch (space) {
    case SPACE_LAB:
    case SPACE_LCH:
        v.at[0] = color_clamp(v.at[0], 0.0, 100.0);
        break;
    case SPACE_OKLAB:
    case SPACE_OKLCH:
        v.at[0] = color_clamp(v.at[0], 0.0, 1.0);
        break;
    default:
        break;
    }
    if (polar) {
        v.at[1] = fmax(v.at[1], 0.0);
        v.at[2] = color_wrap(v.at[2], 360.0);
    }
    struct f64_bool_pair_option alpha = legacy_alpha_arg(args.value.second);
    if (!alpha.some)
        return (struct wide_option){};
    struct bool_x4 missing = {{c[0].kind == LEGACY_ARG_NONE, c[1].kind == LEGACY_ARG_NONE,
                               c[2].kind == LEGACY_ARG_NONE, alpha.value.second}};
    return (struct wide_option){true,
                                {.space = space, .c = v, .alpha = alpha.value.first, .missing = missing}};
}

// lib.rs:467-474
struct wide wide_new(enum space space, struct f64_x3 c, double alpha) {
    return (struct wide){.space = space, .c = c, .alpha = alpha};
}

// `js_push_js` with the context that `number` callbacks take.
static void wide_css_number(void *context, double n, struct builder *out) {
    (void)context;
    js_push_js(n, out);
}

// lib.rs:478-480
struct slice wide_css(const struct wide *self) {
    return wide_css_with(self, wide_css_number, nullptr);
}

// lib.rs:483-520
// `css`, each number written by `number`.
struct slice wide_css_with(const struct wide *self,
                                  void (*number)(void *context, double, struct builder *), void *context) {
    struct builder text = {};
    if (space_is_function(self->space)) {
        put(&text, space_name(self->space));
        put_byte(&text, '(');
    } else {
        put(&text, TEXT("color("));
        put(&text, space_name(self->space));
        put_byte(&text, ' ');
    }
    // A literal percentage over 100% would be capped when `hsl()` is read back; a number is not.
    bool pct_tail =
        self->space == SPACE_HWB || (self->space == SPACE_HSL && fmax(self->c.at[1], self->c.at[2]) <= 100.0);
    for (uint32_t i = 0; i < 3; i++) {
        if (i > 0)
            put_byte(&text, ' ');
        if (self->missing.at[i]) {
            put(&text, TEXT("none"));
            continue;
        }
        number(context, self->c.at[i], &text);
        if (pct_tail && i > 0)
            put_byte(&text, '%');
    }
    if (self->alpha < 1.0 || self->missing.at[3]) {
        put(&text, TEXT(" / "));
        if (self->missing.at[3]) {
            put(&text, TEXT("none"));
        } else {
            number(context, self->alpha, &text);
        }
    }
    put_byte(&text, ')');
    return built(&text);
}
