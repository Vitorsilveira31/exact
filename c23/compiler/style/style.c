// kernel/style/src/style.rs
#include "style.h"

static const enum intrinsic_size INTRINSIC_SIZE_ALL_1[] = {
    INTRINSIC_SIZE_MIN_CONTENT, INTRINSIC_SIZE_MAX_CONTENT, INTRINSIC_SIZE_FIT_CONTENT};
const struct intrinsic_size_list INTRINSIC_SIZE_ALL = {(void *)INTRINSIC_SIZE_ALL_1, 3, 0};
const struct style_color STYLE_COLOR_TRANSPARENT = {.value = 0};
const struct style_color STYLE_COLOR_BLACK = {.value = 255};
const struct style_color STYLE_COLOR_WHITE = {.value = 4294967295u};

// The characters `trim_ascii` and the CSS whitespace of `trim_matches` remove.
static struct slice trim_ascii_space(struct slice text) {
    return slice_trim_of(text, TEXT("\t\n\f\r "));
}

// Fills `error` with a value whose kind the row does not take.
static bool refuse_kind(enum generated_style_id style, struct slice expected,
                        struct style_value_error *error) {
    *error =
        (struct style_value_error){.kind = STYLE_VALUE_ERROR_WRONG_KIND, .wrong_kind = {style, expected}};
    return false;
}

// The line height a value reads as, before its validity is checked.
static bool line_height_read(const struct style_value *self, struct line_height *out) {
    switch (self->kind) {
    case STYLE_VALUE_NUMBER:
        if (!(self->number >= 0.0))
            return false;
        *out = (struct line_height){.kind = LINE_HEIGHT_NUMBER, .number = (float)self->number};
        return true;
    case STYLE_VALUE_TEXT: {
        struct slice t = slice_trim(self->text);
        if (slice_equal_ignore_case(t, TEXT("normal"))) {
            *out = (struct line_height){.kind = LINE_HEIGHT_NORMAL};
            return true;
        }
        if (t.length <= 2 || !slice_equal_ignore_case(slice_from(t, t.length - 2), TEXT("px")))
            return false;
        struct f32_option length = style_parse_pixel_length(t);
        if (!length.some || !(length.value >= 0.0f))
            return false;
        *out = (struct line_height){.kind = LINE_HEIGHT_LENGTH, .length = length.value};
        return true;
    }
    default:
        return false;
    }
}

// A math function resolved under `env`: its points, or the tree it substitutes to.
static struct dimension resolve_comparison(const struct calc_comparison *c, const struct env_env *env) {
    if (calc_comparison_undefined(c, env))
        return (struct dimension){.kind = DIMENSION_AUTO};
    struct dimension_option substituted = calc_comparison_substituted(c, env);
    if (!substituted.some)
        return (struct dimension){.kind = DIMENSION_AUTO};
    // A tree needs a basis only where it reads a percentage, and goes to layout with its local insets in it
    if (substituted.value.kind == DIMENSION_COMPARE && calc_comparison_equal(&substituted.value.compare, c)) {
        struct f32_option value = calc_comparison_value(c, env, (struct f32_option){});
        if (value.some)
            return (struct dimension){.kind = DIMENSION_POINTS, .points = value.value};
        struct dimension_option localized = calc_comparison_localized(c, env);
        if (!localized.some)
            return (struct dimension){.kind = DIMENSION_COMPARE, .compare = calc_comparison_clone(c)};
        return dimension_resolve(&localized.value, env);
    }
    // A text substituted is the row's value it reads as
    return dimension_resolve(&substituted.value, env);
}

// style.rs:98-104
bool intrinsic_size_admitted(enum generated_style_id style) {
    switch (style) {
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_HEIGHT:
    case GENERATED_STYLE_ID_MIN_WIDTH:
    case GENERATED_STYLE_ID_MAX_WIDTH:
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
    case GENERATED_STYLE_ID_FLEX_BASIS:
        return true;
    default:
        return false;
    }
}

// style.rs:82-88
struct slice intrinsic_size_name(enum intrinsic_size self) {
    switch (self) {
    case INTRINSIC_SIZE_MIN_CONTENT:
        return TEXT("min-content");
    case INTRINSIC_SIZE_MAX_CONTENT:
        return TEXT("max-content");
    case INTRINSIC_SIZE_FIT_CONTENT:
        return TEXT("fit-content");
    }
    UNREACHABLE("intrinsic size");
}

// style.rs:91-96
struct intrinsic_size_option intrinsic_size_parse(struct slice text) {
    struct slice trimmed = trim_ascii_space(text);
    EACH (size, INTRINSIC_SIZE_ALL)
        if (slice_equal_ignore_case(trimmed, intrinsic_size_name(*size)))
            return (struct intrinsic_size_option){true, *size};
    return (struct intrinsic_size_option){};
}

// style.rs:147-158
bool dimension_is_finite(const struct dimension *self) {
    switch (self->kind) {
    case DIMENSION_AUTO:
    case DIMENSION_INTRINSIC:
    case DIMENSION_COMPARE:
        return true;
    case DIMENSION_POINTS:
        return isfinite(self->points);
    case DIMENSION_PERCENT:
        return isfinite(self->percent);
    case DIMENSION_CALC:
        return isfinite(self->calc.percent) && isfinite(self->calc.pixels);
    case DIMENSION_ENV:
        return isfinite(self->env.fallback);
    case DIMENSION_REGION:
        return isfinite(self->region.third);
    case DIMENSION_SEGMENT:
        return isfinite(self->segment.fourth);
    case DIMENSION_VIEWPORT:
        return isfinite(self->viewport.value);
    }
    UNREACHABLE("dimension");
}

// style.rs:162-168
bool dimension_has_percent(const struct dimension *self) {
    switch (self->kind) {
    case DIMENSION_PERCENT:
    case DIMENSION_CALC:
        return true;
    case DIMENSION_COMPARE:
        return calc_comparison_has_percent(&self->compare);
    default:
        return false;
    }
}

// style.rs:171-173
struct dimension_option dimension_parse_calc(struct slice text) {
    struct dimension_option out = {};
    struct parse_refused refused = {};
    if (!parse(text, &out, &refused))
        return (struct dimension_option){};
    return out;
}

// style.rs:192-215
struct dimension dimension_resolve(const struct dimension *self, const struct env_env *env) {
    switch (self->kind) {
    case DIMENSION_ENV:
    case DIMENSION_REGION:
        return env_resolve_inset(*self, env);
    case DIMENSION_VIEWPORT:
        return (struct dimension){
            .kind = DIMENSION_POINTS,
            .points = calc_narrow((double)viewport_unit_basis(self->viewport.unit, env)
                                  * (double)self->viewport.value / 100.0),
        };
    case DIMENSION_SEGMENT:
        return env_resolve(self->segment.first, self->segment.second, self->segment.third,
                           self->segment.fourth, env);
    case DIMENSION_COMPARE:
        return resolve_comparison(&self->compare, env);
    default:
        return *self;
    }
}

// style.rs:235-241
bool dimension_undefined_segment(const struct dimension *self, const struct env_env *env) {
    switch (self->kind) {
    case DIMENSION_SEGMENT:
        return !env_env_segment(env, self->segment.second, self->segment.third).some;
    case DIMENSION_COMPARE:
        return calc_comparison_undefined(&self->compare, env);
    default:
        return false;
    }
}

// style.rs:279-284
bool line_height_is_finite(struct line_height self) {
    switch (self.kind) {
    case LINE_HEIGHT_NORMAL:
        return true;
    case LINE_HEIGHT_NUMBER:
        return isfinite(self.number);
    case LINE_HEIGHT_LENGTH:
        return isfinite(self.length);
    }
    UNREACHABLE("line height");
}

// style.rs:286-292
bool line_height_is_valid(struct line_height self) {
    if (!line_height_is_finite(self))
        return false;
    switch (self.kind) {
    case LINE_HEIGHT_NORMAL:
        return true;
    case LINE_HEIGHT_NUMBER:
        return self.number >= 0.0f;
    case LINE_HEIGHT_LENGTH:
        return self.length >= 0.0f;
    }
    UNREACHABLE("line height");
}

// style.rs:316-318
struct style_color style_color_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return (struct style_color){.value = ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | a};
}

// style.rs:321-323
uint8_t style_color_r(struct style_color self) {
    return (uint8_t)(self.value >> 24);
}

// style.rs:326-328
uint8_t style_color_g(struct style_color self) {
    return (uint8_t)(self.value >> 16);
}

// style.rs:331-333
uint8_t style_color_b(struct style_color self) {
    return (uint8_t)(self.value >> 8);
}

// style.rs:336-338
uint8_t style_color_a(struct style_color self) {
    return (uint8_t)self.value;
}

// style.rs:370-375
bool style_value_unsets(const struct style_value *self, enum generated_style_id style) {
    if (self->kind != STYLE_VALUE_TEXT)
        return false;
    return style_value_text_unsets(self->text, style);
}

// style.rs:378-396
bool style_value_text_unsets(struct slice t, enum generated_style_id style) {
    // A metric with no row on this platform (LLP 1115.002 D6).
    struct slice_option metric = metrics_text(t);
    struct slice text = metric.some ? metric.value : t;
    struct slice trimmed = style == GENERATED_STYLE_ID_Z_INDEX ? trim_ascii_space(text) : slice_trim(text);
    return trimmed.length == 0 || slice_equal_ignore_case(trimmed, TEXT("unset"))
           || (slice_equal_ignore_case(trimmed, TEXT("inherit"))
               && style_mask_has(STYLE_MASK_INHERITED, style))
           || (slice_equal_ignore_case(trimmed, TEXT("currentcolor"))
               && style == GENERATED_STYLE_ID_TEXT_COLOR)
           // Only a transform other than none establishes a stacking context.
           || (slice_equal_ignore_case(trimmed, TEXT("none"))
               && (style == GENERATED_STYLE_ID_ROTATE || style == GENERATED_STYLE_ID_ROTATE_AXIS))
           // @ref LLP 1034 §8: a bound `normal` follows the surrounding scheme, as leaving the row off does
           // (CSS's own `normal` means the page's schemes, which no host here has).
           || (slice_equal_ignore_case(trimmed, TEXT("normal")) && style == GENERATED_STYLE_ID_COLOR_SCHEME);
}

// style.rs:398-418
bool style_value_line_height(const struct style_value *self, enum generated_style_id style,
                             struct line_height *out, struct style_value_error *error) {
    struct line_height value = {};
    if (line_height_read(self, &value) && line_height_is_valid(value)) {
        *out = value;
        return true;
    }
    return refuse_kind(style, TEXT("nonnegative finite number, percentage, px, rem or em length, or normal"),
                       error);
}

// style.rs:420-462
bool style_value_f32(const struct style_value *self, enum generated_style_id style, float *out,
                     struct style_value_error *error) {
    // @ref LLP 1077 D7, D8, D11 — the rows that take CSS text or a range of their own.
    struct f32_style_value_error_result_option row = space_f32_row(self, style);
    if (row.some) {
        if (row.value.ok)
            *out = row.value.value;
        else
            *error = row.value.error;
        return row.value.ok;
    }
    // CSS Text 3 §7.2: `letter-spacing: normal` adds no space.
    if (style == GENERATED_STYLE_ID_LETTER_SPACING && self->kind == STYLE_VALUE_TEXT
        && slice_equal_ignore_case(trim_ascii_space(self->text), TEXT("normal"))) {
        *out = 0.0f;
        return true;
    }
    // @ref LLP 1043.000 §3 D1 — shape-margin is a nonnegative CSS length.
    if (style == GENERATED_STYLE_ID_SHAPE_MARGIN) {
        struct f32_option value = {};
        if (self->kind == STYLE_VALUE_NUMBER) {
            value = (struct f32_option){true, (float)self->number};
        } else if (self->kind == STYLE_VALUE_TEXT) {
            struct slice rest = {};
            if (slice_strip_suffix(slice_trim(self->text), TEXT("px"), &rest))
                value = num_css_f32(rest);
        }
        if (value.some && isfinite(value.value) && value.value >= 0.0f) {
            *out = value.value;
            return true;
        }
        return refuse_kind(
            style,
            TEXT("nonnegative finite length in points/px (percentage shape-margin is not implemented in "
                 "exact2 v1)"),
            error);
    }
    // @ref LLP 1053 G3 — a row CSS gives no negative value refuses a negative number, as it refuses a negative
    // length written as text.
    if (parse_nonnegative_row(style)) {
        if (self->kind == STYLE_VALUE_NUMBER && isfinite((float)self->number) && self->number >= 0.0) {
            *out = (float)self->number;
            return true;
        }
        return refuse_kind(style, TEXT("nonnegative number"), error);
    }
    if (self->kind == STYLE_VALUE_NUMBER && isfinite((float)self->number)) {
        *out = (float)self->number;
        return true;
    }
    return refuse_kind(style, TEXT("number"), error);
}

// style.rs:464-478
bool style_value_int(const struct style_value *self, enum generated_style_id style, double min, double max,
                     int64_t *out, struct style_value_error *error) {
    if (self->kind != STYLE_VALUE_NUMBER || !isfinite(self->number) || trunc(self->number) != self->number)
        return refuse_kind(style, TEXT("integer"), error);
    if (self->number < min || self->number > max) {
        *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_OUT_OF_RANGE, .out_of_range = {style}};
        return false;
    }
    // `as i64` saturates
    double n = self->number;
    *out = n >= (double)INT64_MAX ? INT64_MAX : n <= (double)INT64_MIN ? INT64_MIN : (int64_t)n;
    return true;
}

// style.rs:480-497
bool style_value_auto_i32(const struct style_value *self, enum generated_style_id style,
                          struct i32_option *out, struct style_value_error *error) {
    if (self->kind == STYLE_VALUE_AUTO) {
        *out = (struct i32_option){};
        return true;
    }
    if (self->kind == STYLE_VALUE_TEXT) {
        struct slice t = trim_ascii_space(self->text);
        if (slice_equal_ignore_case(t, TEXT("auto"))) {
            *out = (struct i32_option){};
            return true;
        }
        int32_t n = 0;
        if (!slice_i32(t, &n))
            return refuse_kind(style, TEXT("integer or auto"), error);
        *out = (struct i32_option){true, n};
        return true;
    }
    int64_t n = 0;
    if (!style_value_int(self, style, INT32_MIN, INT32_MAX, &n, error))
        return false;
    *out = (struct i32_option){true, (int32_t)n};
    return true;
}

// style.rs:501-508
bool style_value_css_text(const struct style_value *self, enum generated_style_id style, struct slice *out,
                          struct style_value_error *error) {
    switch (self->kind) {
    case STYLE_VALUE_NUMBER:
        *out = shortest_text((struct shortest){self->number});
        return true;
    case STYLE_VALUE_PERCENT:
        *out = format("{}%", shortest_text((struct shortest){self->percent}));
        return true;
    case STYLE_VALUE_AUTO:
        *out = TEXT("auto");
        return true;
    default:
        return style_value_text(self, style, out, error);
    }
}

// style.rs:510-518
bool style_value_text(const struct style_value *self, enum generated_style_id style, struct slice *out,
                      struct style_value_error *error) {
    if (self->kind != STYLE_VALUE_TEXT)
        return refuse_kind(style, TEXT("text"), error);
    *out = self->text;
    return true;
}
