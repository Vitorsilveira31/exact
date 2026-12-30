// kernel/style/src/style/relative.rs
#include "../style.h"

static const enum generated_style_id CORNERS_1[] = {
    GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT,
    GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT,
    GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT,
    GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT,
};
static const struct generated_style_id_list CORNERS = {(void *)CORNERS_1, 4, 0};

static bool relative_pixels_text(enum generated_style_id id, const struct style_value *value,
                                 struct style_value_option *out, struct style_value_error *error);
static struct style_value_option relative_unitless_zero(enum generated_style_id id,
                                                        const struct style_value *value);

// CSS white space: tab, line feed, form feed, carriage return and space.
static struct slice relative_trim_start(struct slice text) {
    return slice_trim_start_of(text, TEXT("\t\n\f\r "));
}

static struct slice relative_trim_end(struct slice text) {
    return slice_trim_end_of(text, TEXT("\t\n\f\r "));
}

static struct slice relative_trim(struct slice text) {
    return relative_trim_end(relative_trim_start(text));
}

static bool relative_is_corner(enum generated_style_id id) {
    for (uint32_t i = 0; i < CORNERS.count; i++)
        if (CORNERS.at[i] == id)
            return true;
    return false;
}

// The error of a row that refuses a length, with the reason in `expected`.
static bool relative_refuse(enum generated_style_id id, struct slice expected,
                            struct style_value_error *error) {
    *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_WRONG_KIND, .wrong_kind = {id, expected}};
    return false;
}

// relative.rs:414-420
struct f32_option relative_line_gap(struct slice text) {
    struct slice t = relative_trim(text);
    if (t.length < 11 || !slice_equal_ignore_case(slice_to(t, 11), TEXT("-exact-gap(")))
        return (struct f32_option){};
    struct slice px_text;
    if (!slice_strip_suffix(slice_from(t, 11), TEXT(")"), &px_text))
        return (struct f32_option){};
    struct f32_option px = style_parse_pixel_length(slice_trim(px_text));
    if (!px.some || !(px.value >= 0 && isfinite(px.value)))
        return (struct f32_option){};
    return px;
}

// relative.rs:425-484
bool relative_of(enum generated_style_id id, const struct style_value *value,
                 struct relative_unit_f32_pair_option *out, struct style_value_error *error) {
    *out = (struct relative_unit_f32_pair_option){};
    if (value->kind != STYLE_VALUE_TEXT)
        return true;
    struct relative_unit_f32_pair_option parsed = relative_parse(value->text);
    if (!parsed.some)
        return true;
    struct relative_unit unit = parsed.value.first;
    float n = parsed.value.second;
    enum relative_unit_kind kind = unit.kind;
    if ((kind == RELATIVE_UNIT_TEXT_STYLE || kind == RELATIVE_UNIT_TEXT_STYLE_AT_MOST)
        && id != GENERATED_STYLE_ID_FONT_SIZE)
        return relative_refuse(id, TEXT("a length: a text style is a `font-size`"), error);
    if (kind == RELATIVE_UNIT_SYSTEM && id != GENERATED_STYLE_ID_ROW_GAP
        && id != GENERATED_STYLE_ID_COLUMN_GAP)
        return relative_refuse(id, TEXT("a length: `-exact-system` is a `gap` or a `padding`"), error);
    if (kind == RELATIVE_UNIT_CONCENTRIC && !relative_is_corner(id))
        return relative_refuse(id, TEXT("a length: `-exact-concentric` is a `border-radius`"), error);
    if (kind == RELATIVE_UNIT_LINE_GAP && id != GENERATED_STYLE_ID_LINE_HEIGHT)
        return relative_refuse(id, TEXT("a length: `-exact-gap(4px)` is a `line-height`"), error);
    if ((kind == RELATIVE_UNIT_HAIRLINE || kind == RELATIVE_UNIT_RAMP)
        && (id == GENERATED_STYLE_ID_FONT_SIZE || id == GENERATED_STYLE_ID_LINE_HEIGHT))
        return relative_refuse(id, TEXT("a size of text: `-exact-hairline` is a width"), error);
    if (kind == RELATIVE_UNIT_VIEWPORT && generated_style_id_codec(id) == STYLE_CODEC_DIMENSION)
        return true;
    if (!relative_admits_relative(id))
        return relative_refuse(id,
                               relative_pixels_only(id) ? TEXT("px: relative units are not built on this row")
                                                        : TEXT("no length: relative units are lengths"),
                               error);
    if (n < 0 && parse_nonnegative_row(id))
        return relative_refuse(id, TEXT("a nonnegative length"), error);
    *out = (struct relative_unit_f32_pair_option){true, {unit, n}};
    return true;
}

// relative.rs:491-519
// A `<number>px` text on a pixel row that reads a bare number as pixels (`font-size="14px"`,
// `letter-spacing="0.5px"`): the number, as CSS takes both spellings (LLP 1102 §3.10). A
// dimension or line-height row reads its own text; any other row is left to its conversion, which
// refuses it. A negative length on a row CSS refuses one on is refused, as `rem` is.
static bool relative_pixels_text(enum generated_style_id id, const struct style_value *value,
                                 struct style_value_option *out, struct style_value_error *error) {
    *out = (struct style_value_option){};
    if (value->kind != STYLE_VALUE_TEXT)
        return true;
    // SVG's stroke lengths read a bare number as pixels too, and CSS takes `2px` there.
    bool stroke = id == GENERATED_STYLE_ID_STROKE_WIDTH || id == GENERATED_STYLE_ID_STROKE_DASHOFFSET;
    enum style_codec codec = generated_style_id_codec(id);
    if (codec == STYLE_CODEC_DIMENSION || codec == STYLE_CODEC_LINE_HEIGHT
        || !(relative_admits_relative(id) || stroke))
        return true;
    struct slice t = relative_trim(value->text);
    bool px = t.length > 2 && slice_equal_ignore_case(slice_from(t, t.length - 2), TEXT("px"));
    if (!px)
        return true;
    struct f32_option n = style_parse_pixel_length(t);
    if (!n.some)
        return true;
    if (n.value < 0 && parse_nonnegative_row(id))
        return relative_refuse(id, TEXT("a nonnegative length"), error);
    out->some = true;
    out->value = (struct style_value){.kind = STYLE_VALUE_NUMBER, .number = n.value};
    return true;
}

// relative.rs:525-535
// CSS's unitless zero, a length (CSS Values 4 §6.1), on a pixel row: the number 0, which the
// row's codec reads. A computed shorthand's side is one (`border-width=`${w}px 0``). Not
// `line-height`, whose bare number is a multiplier.
static struct style_value_option relative_unitless_zero(enum generated_style_id id,
                                                        const struct style_value *value) {
    if (value->kind != STYLE_VALUE_TEXT)
        return (struct style_value_option){};
    bool stroke = id == GENERATED_STYLE_ID_STROKE_WIDTH || id == GENERATED_STYLE_ID_STROKE_DASHOFFSET;
    if (generated_style_id_codec(id) == STYLE_CODEC_LINE_HEIGHT || !(relative_admits_relative(id) || stroke))
        return (struct style_value_option){};
    struct f64_option n = num_css_f64(relative_trim(value->text));
    if (!n.some || n.value != 0)
        return (struct style_value_option){};
    return (struct style_value_option){true, {.kind = STYLE_VALUE_NUMBER, .number = 0}};
}

// relative.rs:537-547
struct f32_option relative_percent(const struct style_value *value) {
    double n;
    if (value->kind == STYLE_VALUE_PERCENT) {
        n = value->percent;
    } else if (value->kind == STYLE_VALUE_TEXT) {
        struct slice number;
        if (!slice_strip_suffix(relative_trim(value->text), TEXT("%"), &number))
            return (struct f32_option){};
        struct f64_option parsed = num_css_f64(number);
        if (!parsed.some)
            return (struct f32_option){};
        n = parsed.value;
    } else {
        return (struct f32_option){};
    }
    float p = (float)(n / 100.0);
    if (!(p >= 0 && isfinite(p)))
        return (struct f32_option){};
    return (struct f32_option){true, p};
}

// relative.rs:554-623
bool relative_prepare(enum generated_style_id id, const struct style_value *value,
                      struct relative_unit_f32_pair_option_style_value_option_pair *out,
                      struct style_value_error *error) {
    *out = (struct relative_unit_f32_pair_option_style_value_option_pair){};
    if (value->kind == STYLE_VALUE_TEXT) {
        struct slice text = value->text;
        // A text style is a keyword, so no last byte tells it: every name and
        // alias begins `-` (LLP 1115 D3), which only a negative length shares.
        bool dashed = slice_starts(relative_trim_start(text), TEXT("-"));
        if ((dashed
             && (relative_text_style(text).some || relative_named_length(text).some
                 || relative_is_system(text)))
            || relative_text_style_at_most(text).some || relative_concentric(text).some
            || relative_line_gap(text).some) {
            struct relative_unit_f32_pair_option relative;
            if (!relative_of(id, value, &relative, error))
                return false;
            out->first = relative;
            if (relative.some)
                out->second = (struct style_value_option){true, relative_provisional(id, &relative.value)};
            return true;
        }
        if (id == GENERATED_STYLE_ID_FONT_SIZE || id == GENERATED_STYLE_ID_LINE_HEIGHT) {
            struct calc_comparison_option expr = parse_font_length(text, id);
            if (expr.some) {
                const struct calc_node *node = calc_comparison_node(&expr.value);
                if (node && node->kind == CALC_NODE_VALUE && node->value.unit.kind == CALC_UNIT_PX) {
                    float px = fmaxf(calc_narrow(node->value.value), 0.0f);
                    out->second = (struct style_value_option){true, relative_pixels(id, px)};
                    return true;
                }
                struct relative_unit_f32_pair retained = {
                    {.kind = RELATIVE_UNIT_FONT_MATH, .font_math = expr.value}, 1.0f};
                out->first = (struct relative_unit_f32_pair_option){true, retained};
                out->second = (struct style_value_option){true, relative_provisional(id, &retained)};
                return true;
            }
        }
    }
    // A percentage of a line height is one of the font size, as `em` is.
    if (generated_style_id_codec(id) == STYLE_CODEC_LINE_HEIGHT) {
        struct f32_option percent = relative_percent(value);
        if (percent.some) {
            struct relative_unit_f32_pair relative = {{.kind = RELATIVE_UNIT_EM}, percent.value};
            out->first = (struct relative_unit_f32_pair_option){true, relative};
            out->second = (struct style_value_option){true, relative_provisional(id, &relative)};
            return true;
        }
    }
    int last = -1;
    if (value->kind == STYLE_VALUE_TEXT) {
        struct slice text = relative_trim_end(value->text);
        if (text.length > 0)
            last = text.at[text.length - 1];
    }
    switch (last) {
    case 'm':
    case 'M':
    case 'w':
    case 'W':
    case 'n':
    case 'N': {
        struct relative_unit_f32_pair_option relative;
        if (!relative_of(id, value, &relative, error))
            return false;
        out->first = relative;
        if (relative.some)
            out->second = (struct style_value_option){true, relative_provisional(id, &relative.value)};
        return true;
    }
    case 'h':
    case 'H': {
        struct relative_unit_f32_pair_option relative;
        if (!relative_of(id, value, &relative, error))
            return false;
        out->first = relative;
        if (relative.some)
            out->second = (struct style_value_option){true, relative_provisional(id, &relative.value)};
        else if (!cells_of(id, value, &out->second, error))
            return false;
        return true;
    }
    case 'x':
    case 'X': {
        struct relative_unit_f32_pair_option relative;
        if (!relative_of(id, value, &relative, error))
            return false;
        out->first = relative;
        if (relative.some)
            out->second = (struct style_value_option){true, relative_provisional(id, &relative.value)};
        else if (!relative_pixels_text(id, value, &out->second, error))
            return false;
        return true;
    }
    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9':
    case '.':
        out->second = relative_unitless_zero(id, value);
        return true;
    default:
        return true;
    }
}

// relative.rs:628-633
// What the row holds until the kernel resolves it: the length at CSS's
// initial font size and an unset viewport, in the form the row's codec reads as pixels.
struct style_value relative_provisional(enum generated_style_id id,
                                        const struct relative_unit_f32_pair *arg1) {
    if (arg1->first.kind == RELATIVE_UNIT_LINE_GAP)
        return (struct style_value){.kind = STYLE_VALUE_TEXT, .text = TEXT("normal")};
    struct env_env env = env_env_default();
    return relative_pixels(id, relative_unit_px(&arg1->first, arg1->second, MEDIUM, MEDIUM, 1.0f, &env));
}

// relative.rs:635-641
struct style_value relative_pixels(enum generated_style_id id, float px) {
    if (generated_style_id_codec(id) == STYLE_CODEC_LINE_HEIGHT)
        return (struct style_value){.kind = STYLE_VALUE_TEXT,
                                    .text = format("{}px", shortest_text((struct shortest){(double)px}))};
    return (struct style_value){.kind = STYLE_VALUE_NUMBER, .number = px};
}
