// svg-parse/src/transform.rs
#include "svg.h"

static const float IDENTITY_1[] = {1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
const struct f32_list IDENTITY = {(void *)IDENTITY_1, 6, 0};


struct angle_unit {
    struct slice unit;
    float scale;
};

static struct transform_fn_option some_fn(struct transform_fn f) {
    return (struct transform_fn_option){true, f};
}

// Whether the first `n` arguments are present and the next one is absent: `[Some(_); n], None, ..`.
static bool args_are(struct slice_option_x6 args, uint32_t n) {
    for (uint32_t i = 0; i < n; i++)
        if (!args.at[i].some)
            return false;
    return n == 6 || !args.at[n].some;
}

static bool parse_arg(struct slice_option_x6 args, uint32_t i, struct f32_option (*parse)(struct slice text),
                      float *out) {
    struct f32_option v = parse(args.at[i].value);
    *out = v.value;
    return v.some;
}

static float skew_tangent(float degrees) {
    return (float)tan((double)degrees * (M_PI / 180.0));
}

// The matrix of `skew(ax, ay)`.
static struct f32_x6 skew_matrix(float ax, float ay) {
    return (struct f32_x6){.at = {1.0f, skew_tangent(ay), skew_tangent(ax), 1.0f, 0.0f, 0.0f}};
}

static bool is_separator(char c) {
    return c == ',' || c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r';
}

static struct slice skip_separators(struct slice text) {
    uint32_t i = 0;
    while (i < text.length && is_separator(text.at[i]))
        i++;
    return slice_from(text, i);
}

// transform.rs:19-28
struct f32_x6 transform_mul(struct f32_x6 a, struct f32_x6 b) {
    // Each product rounds as in Rust, without a fused multiply-add.
#if defined(__clang__)
    _Pragma("clang fp contract(off)")
#endif
        return (struct f32_x6){.at = {
                                   a.at[0] * b.at[0] + a.at[2] * b.at[1],
                                   a.at[1] * b.at[0] + a.at[3] * b.at[1],
                                   a.at[0] * b.at[2] + a.at[2] * b.at[3],
                                   a.at[1] * b.at[2] + a.at[3] * b.at[3],
                                   a.at[0] * b.at[4] + a.at[2] * b.at[5] + a.at[4],
                                   a.at[1] * b.at[4] + a.at[3] * b.at[5] + a.at[5],
                               }};
}

// transform.rs:56-58
struct f32_x6 transform_translate(float x, float y) {
    return (struct f32_x6){.at = {1.0f, 0.0f, 0.0f, 1.0f, x, y}};
}

// transform.rs:61-63
struct f32_x6 transform_scale(float x, float y) {
    return (struct f32_x6){.at = {x, 0.0f, 0.0f, y, 0.0f, 0.0f}};
}

// transform.rs:66-69
struct f32_x6 transform_rotate(float deg) {
    double radians = (double)deg * (M_PI / 180.0);
    double s = sin(radians), c = cos(radians);
    return (struct f32_x6){.at = {(float)c, (float)s, (float)-s, (float)c, 0.0f, 0.0f}};
}

// transform.rs:97-112
struct f32_x6 transform_fn_matrix(struct transform_fn self) {
    switch (self.kind) {
    case TRANSFORM_FN_MATRIX:
        return self.matrix;
    case TRANSFORM_FN_TRANSLATE:
        return transform_translate(self.translate.x, self.translate.y);
    case TRANSFORM_FN_SCALE:
        return transform_scale(self.scale.x, self.scale.y);
    case TRANSFORM_FN_ROTATE:
        return transform_mul(transform_translate(self.rotate.x, self.rotate.y),
                             transform_mul(transform_rotate(self.rotate.degrees),
                                           transform_translate(-self.rotate.x, -self.rotate.y)));
    case TRANSFORM_FN_SKEW:
        return skew_matrix(self.skew.x, self.skew.y);
    case TRANSFORM_FN_SKEW_X:
        return skew_matrix(self.skew_x, 0.0f);
    case TRANSFORM_FN_SKEW_Y:
        return skew_matrix(0.0f, self.skew_y);
    }
    UNREACHABLE("transform function kind");
}

// transform.rs:190-226
struct transform_list_option transform_list_parse(struct slice css) {
    struct slice t = slice_trim(css);
    if (slice_equal_ignore_case(t, TEXT("none")) || !t.length)
        return (struct transform_list_option){true, {}};
    uint32_t count = 0;
    for (uint32_t i = 0; i < t.length; i++)
        count += t.at[i] == '(';
    if (count > TRANSFORM_LIST_MAX)
        return (struct transform_list_option){};
    struct transform_fn_list out = {};
    struct slice rest = t;
    for (;;) {
        rest = skip_separators(rest);
        if (!rest.length)
            break;
        uint32_t open = slice_find(rest, TEXT("("), 0);
        if (open == NONE)
            return (struct transform_list_option){};
        struct slice name = slice_trim(slice_to(rest, open));
        uint32_t close = slice_find(slice_from(rest, open), TEXT(")"), 0);
        if (close == NONE)
            return (struct transform_list_option){};
        close += open;
        struct slice_option_x6 args = {};
        uint32_t slot = 0;
        EACH (group, slice_split(slice_range(rest, open + 1, close), TEXT(","))) {
            struct slice_list words = slice_split_ascii_whitespace(*group);
            if (!words.count)
                return (struct transform_list_option){};
            for (uint32_t w = 0; w < words.count; w++) {
                if (slot == 6)
                    return (struct transform_list_option){};
                args.at[slot++] = (struct slice_option){true, words.at[w]};
            }
        }
        struct transform_fn_option f = transform_function(name, args);
        if (!f.some)
            return (struct transform_list_option){};
        PUSH(&out, f.value);
        rest = slice_from(rest, close + 1);
    }
    return (struct transform_list_option){true, {.value = out}};
}

// transform.rs:230-270
struct slice transform_list_css(const struct transform_list *self) {
    if (!self->value.count)
        return TEXT("none");
    struct builder b = {};
    for (uint32_t i = 0; i < self->value.count; i++) {
        const struct transform_fn *f = &self->value.at[i];
        if (i > 0)
            put_byte(&b, ' ');
        switch (f->kind) {
        case TRANSFORM_FN_MATRIX: {
            const struct f32_x6 *m = &f->matrix;
            put_format(&b, "matrix({}, {}, {}, {}, {}, {})", m->at[0], m->at[1], m->at[2], m->at[3], m->at[4],
                       m->at[5]);
            break;
        }
        case TRANSFORM_FN_TRANSLATE:
            put_format(&b, "translate({}px, {}px)", f->translate.x, f->translate.y);
            break;
        case TRANSFORM_FN_SCALE:
            put_format(&b, "scale({}, {})", f->scale.x, f->scale.y);
            break;
        case TRANSFORM_FN_ROTATE:
            if (f->rotate.x == 0.0f && f->rotate.y == 0.0f) {
                put_format(&b, "rotate({}deg)", f->rotate.degrees);
            } else {
                put_format(&b, "translate({}px, {}px) rotate({}deg) translate({}px, {}px)", f->rotate.x,
                           f->rotate.y, f->rotate.degrees, -f->rotate.x, -f->rotate.y);
            }
            break;
        case TRANSFORM_FN_SKEW_X:
            put_format(&b, "skewX({}deg)", f->skew_x);
            break;
        case TRANSFORM_FN_SKEW_Y:
            put_format(&b, "skewY({}deg)", f->skew_y);
            break;
        case TRANSFORM_FN_SKEW:
            put_format(&b, "skew({}deg, {}deg)", f->skew.x, f->skew.y);
            break;
        }
    }
    return built(&b);
}

// transform.rs:273-275
struct f32_x6 transform_list_matrix(const struct transform_list *self) {
    struct f32_x6 m = {.at = {1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f}};
    EACH (f, self->value)
        m = transform_mul(m, transform_fn_matrix(*f));
    return m;
}

// transform.rs:279-284
bool transform_list_matches(const struct transform_list *self, const struct transform_list *other) {
    if (!self->value.count || !other->value.count)
        return true;
    if (self->value.count != other->value.count)
        return false;
    for (uint32_t i = 0; i < self->value.count; i++)
        if (self->value.at[i].kind != other->value.at[i].kind)
            return false;
    return true;
}

// transform.rs:307-309
bool transform_list_is_finite(const struct transform_list *self) {
    struct f32_x6 m = transform_list_matrix(self);
    for (uint32_t i = 0; i < 6; i++)
        if (!isfinite(m.at[i]))
            return false;
    return true;
}

// transform.rs:312-342
struct transform_fn_option transform_function(struct slice name, struct slice_option_x6 args) {
    struct slice lower = slice_ascii_lower(name);
    if (slice_is(lower, "matrix") && args_are(args, 6)) {
        struct f32_x6 m = {};
        for (uint32_t i = 0; i < 6; i++)
            if (!parse_arg(args, i, transform_number, &m.at[i]))
                return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_MATRIX, .matrix = m});
    }
    float x, y;
    if ((slice_is(lower, "translate") || slice_is(lower, "translatex")) && args_are(args, 1)) {
        if (!parse_arg(args, 0, transform_parse_length, &x))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_TRANSLATE, .translate = {x, 0.0f}});
    }
    if (slice_is(lower, "translate") && args_are(args, 2)) {
        if (!parse_arg(args, 0, transform_parse_length, &x)
            || !parse_arg(args, 1, transform_parse_length, &y))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_TRANSLATE, .translate = {x, y}});
    }
    if (slice_is(lower, "translatey") && args_are(args, 1)) {
        if (!parse_arg(args, 0, transform_parse_length, &y))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_TRANSLATE, .translate = {0.0f, y}});
    }
    if (slice_is(lower, "scale") && args_are(args, 1)) {
        if (!parse_arg(args, 0, transform_number, &x))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_SCALE, .scale = {x, x}});
    }
    if (slice_is(lower, "scale") && args_are(args, 2)) {
        if (!parse_arg(args, 0, transform_number, &x) || !parse_arg(args, 1, transform_number, &y))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_SCALE, .scale = {x, y}});
    }
    if (slice_is(lower, "scalex") && args_are(args, 1)) {
        if (!parse_arg(args, 0, transform_number, &x))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_SCALE, .scale = {x, 1.0f}});
    }
    if (slice_is(lower, "scaley") && args_are(args, 1)) {
        if (!parse_arg(args, 0, transform_number, &y))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_SCALE, .scale = {1.0f, y}});
    }
    float a;
    if (slice_is(lower, "rotate") && args_are(args, 1)) {
        if (!parse_arg(args, 0, transform_angle, &a))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_ROTATE, .rotate = {a, 0.0f, 0.0f}});
    }
    if (slice_is(lower, "rotate") && args_are(args, 3)) {
        if (!parse_arg(args, 0, transform_angle, &a) || !parse_arg(args, 1, transform_number, &x)
            || !parse_arg(args, 2, transform_number, &y))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_ROTATE, .rotate = {a, x, y}});
    }
    if (slice_is(lower, "skewx") && args_are(args, 1)) {
        if (!parse_arg(args, 0, transform_angle, &a))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_SKEW_X, .skew_x = a});
    }
    if (slice_is(lower, "skewy") && args_are(args, 1)) {
        if (!parse_arg(args, 0, transform_angle, &a))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_SKEW_Y, .skew_y = a});
    }
    if (slice_is(lower, "skew") && args_are(args, 1)) {
        if (!parse_arg(args, 0, transform_angle, &a))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_SKEW, .skew = {a, 0.0f}});
    }
    if (slice_is(lower, "skew") && args_are(args, 2)) {
        if (!parse_arg(args, 0, transform_angle, &x) || !parse_arg(args, 1, transform_angle, &y))
            return (struct transform_fn_option){};
        return some_fn((struct transform_fn){TRANSFORM_FN_SKEW, .skew = {x, y}});
    }
    return (struct transform_fn_option){};
}

// transform.rs:344-347
struct f32_option transform_number(struct slice text) {
    struct f64_option v = path_parse_f64_fast(slice_trim(text));
    if (!v.some)
        return (struct f32_option){};
    float n = (float)v.value;
    if (!isfinite(n))
        return (struct f32_option){};
    return (struct f32_option){true, n};
}

// transform.rs:350-353
struct slice_option transform_strip_unit(struct slice text, struct slice unit) {
    if (unit.length > text.length)
        return (struct slice_option){};
    uint32_t split = text.length - unit.length;
    if (!slice_is_boundary(text, split) || !slice_equal_ignore_case(slice_from(text, split), unit))
        return (struct slice_option){};
    return (struct slice_option){true, slice_to(text, split)};
}

// transform.rs:355-357
struct f32_option transform_parse_length(struct slice text) {
    struct slice_option px = transform_strip_unit(text, TEXT("px"));
    return transform_number(px.some ? px.value : text);
}

// transform.rs:359-368
struct f32_option transform_angle(struct slice text) {
    // Match grad before its suffix rad.
    const float rad = 180.0f / 3.14159265358979323846f;
    const struct angle_unit units[] = {
        {TEXT("deg"), 1.0f}, {TEXT("grad"), 0.9f}, {TEXT("rad"), rad}, {TEXT("turn"), 360.0f}};
    for (uint32_t i = 0; i < sizeof units / sizeof units[0]; i++) {
        struct slice_option n = transform_strip_unit(text, units[i].unit);
        if (n.some) {
            struct f32_option v = transform_number(n.value);
            if (!v.some)
                return (struct f32_option){};
            return (struct f32_option){true, v.value * units[i].scale};
        }
    }
    return transform_number(text);
}
