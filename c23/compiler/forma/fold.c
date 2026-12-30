// forma/src/fold.rs
#include "forma.h"

static bool fold_not_color_kind(struct fold_error *error);
static bool fold_one_color(struct item_list arg, struct slice what, struct fold_names *names,
                           struct fold_folded *out, struct fold_error *error);
static struct fold_error fold_residual_pair(const struct fold_host *host);
static struct slice fold_half_css_cb(void *context, struct half h);
static struct slice fold_half_formula_cb(void *context, struct half h);
static void fold_push_follow(struct size_list *out, struct half h);
static struct fold_error fold_residual_host(struct slice what, const struct fold_host *host);
static bool fold_contrast_side(void *context, struct half_list sides, struct half *out,
                               struct fold_error *error);
static bool fold_fail_named(struct slice name, struct slice what, struct fold_error *error);
static bool fold_function(struct slice name, struct item_list_list args, struct slice text,
                          struct fold_names *names, struct fold_folded *out, struct fold_error *error);
static double fold_clamp01(double x);
static bool fold_in_set(uint32_t c, const char *set);
static bool fold_contains_any(struct slice text, const char *set);
static void fold_split_space(struct slice part, struct slice *before, struct slice *after);

struct fold_formula_context {
    struct slice (*dial)(void *context, size_t);
    void *context;
};

// fold.rs:37-43
struct fold_follow fold_follow_new(struct formula formula, struct fold_runtime_dial dial) {
    return (struct fold_follow){
        .formula = formula,
        .dial = dial.index,
        .now = formula_at(&formula, dial.now),
    };
}

// fold.rs:85-90
bool fold_fail(struct slice id, struct slice message, struct fold_error *error) {
    *error = (struct fold_error){id, message};
    return false;
}

// fold.rs:141-151
struct half half_legacy(struct rgba8 c) {
    struct wide w = {
        .space = SPACE_SRGB,
        .c = {.at = {c.r / 255.0, c.g / 255.0, c.b / 255.0}},
        .alpha = c.a,
        .missing = {.at = {false, false, false, false}},
    };
    return (struct half){HALF_LEGACY, .legacy = {c, w}};
}

// fold.rs:154-159
struct wide half_wide(struct half self) {
    if (self.kind == HALF_LEGACY)
        return self.legacy.wide;
    if (self.kind == HALF_WIDE)
        return self.wide;
    return self.dial.now;
}

// fold.rs:164-170
struct slice half_css(struct half self) {
    if (self.kind == HALF_LEGACY)
        return fold_hex(self.legacy.srgb);
    if (self.kind == HALF_WIDE)
        return wide_css(&self.wide);
    return wide_css(&self.dial.now);
}

// fold.rs:174-179
struct slice half_formula(struct half self, struct slice (*dial)(void *context, size_t), void *context) {
    if (self.kind == HALF_DIAL)
        return formula_css(&self.dial.formula, dial(context, self.dial.dial));
    return half_css(self);
}

// fold.rs:182-184
struct slice half_clip(struct half self) {
    return fold_hex(half_clipped(self));
}

// fold.rs:186-196
struct rgba8 half_clipped(struct half self) {
    if (self.kind == HALF_LEGACY)
        return self.legacy.srgb;
    if (self.kind == HALF_DIAL)
        return wide_srgb8(&self.dial.now);
    // Reading CSS back clamps a relative colour's negative chroma.
    struct color_parsed_option read = color_parse(wide_css(&self.wide));
    if (read.some && read.value.kind == COLOR_PARSED_WIDE)
        return wide_srgb8(&read.value.wide);
    return wide_srgb8(&self.wide);
}

// fold.rs:199-214
struct slice fold_hex(struct rgba8 c) {
    static const char HEX_DIGITS[] = "0123456789abcdef";
    double scaled = round(c.a * 255.0);
    uint8_t a = !(scaled > 0.0) ? 0 : scaled >= 255.0 ? 255 : (uint8_t)scaled;
    uint8_t channels[] = {c.r, c.g, c.b, a};
    struct builder b = {};
    put_byte(&b, '#');
    for (size_t i = 0; i < 4; i++) {
        put_byte(&b, HEX_DIGITS[channels[i] >> 4]);
        put_byte(&b, HEX_DIGITS[channels[i] & 0x0f]);
    }
    return built(&b);
}

// fold.rs:218-224
bool fold_folded_side(const struct fold_folded *self, bool dark, struct half *out,
                      const struct fold_host **error) {
    if (self->kind == FOLD_FOLDED_ONE) {
        *out = self->one;
        return true;
    }
    if (self->kind == FOLD_FOLDED_PAIR) {
        *out = dark ? self->pair.second : self->pair.first;
        return true;
    }
    *error = &self->host;
    return false;
}

// fold.rs:227-229
struct slice fold_folded_css(const struct fold_folded *self) {
    return fold_folded_text(self, fold_half_css_cb, NULL);
}

// fold.rs:233-235
struct slice fold_folded_formula(const struct fold_folded *self, struct slice (*dial)(void *context, size_t),
                                 void *context) {
    struct fold_formula_context c = {dial, context};
    return fold_folded_text(self, fold_half_formula_cb, &c);
}

// fold.rs:237-244
struct slice fold_folded_text(const struct fold_folded *self,
                              struct slice (*half)(void *context, struct half), void *context) {
    if (self->kind == FOLD_FOLDED_ONE)
        return half(context, self->one);
    if (self->kind == FOLD_FOLDED_PAIR) {
        struct slice light = half(context, self->pair.first);
        struct slice dark = half(context, self->pair.second);
        return format("light-dark({}, {})", light, dark);
    }
    return fold_host_text(&self->host);
}

// fold.rs:247-257
struct size_list fold_folded_follows(const struct fold_folded *self) {
    struct size_list out = {};
    if (self->kind == FOLD_FOLDED_ONE) {
        fold_push_follow(&out, self->one);
    } else if (self->kind == FOLD_FOLDED_PAIR) {
        fold_push_follow(&out, self->pair.first);
        fold_push_follow(&out, self->pair.second);
    }
    return out;
}

// fold.rs:261-265
bool fold_folded_fixed(const struct fold_folded *self, struct fold_names *names, struct fold_error *error) {
    struct size_list dials = fold_folded_follows(self);
    if (!dials.count)
        return true;
    *error = names->runtime_use(names->self, dials.at[0], false);
    return false;
}

// fold.rs:269-271
struct slice fold_host_text(const struct fold_host *self) {
    return self->kind == FOLD_HOST_ROLE ? self->role : self->platform.name;
}

// fold.rs:275-320
bool fold_per_side(struct fold_folded_ref_list inputs, struct slice what,
                   bool (*f)(void *context, struct half_list, struct half *out, struct fold_error *error),
                   void *context, struct fold_folded *out, struct fold_error *error) {
    bool all_one = true;
    struct half_list light_side = {}, dark_side = {};
    EACH (input, inputs) {
        if ((*input)->kind != FOLD_FOLDED_ONE)
            all_one = false;
        struct half light, dark;
        const struct fold_host *host;
        if (!fold_folded_side(*input, false, &light, &host)) {
            *error = fold_residual_host(what, host);
            return false;
        }
        if (!fold_folded_side(*input, true, &dark, &host)) {
            *error = fold_residual_host(what, host);
            return false;
        }
        PUSH(&light_side, light);
        PUSH(&dark_side, dark);
    }
    struct half light;
    if (!f(context, light_side, &light, error))
        return false;
    if (all_one) {
        *out = (struct fold_folded){FOLD_FOLDED_ONE, .one = light};
        return true;
    }
    struct half dark;
    if (!f(context, dark_side, &dark, error))
        return false;
    *out = (struct fold_folded){FOLD_FOLDED_PAIR, .pair = {light, dark}};
    return true;
}

// fold.rs:323-337
bool fold_color(struct item_list items, struct fold_names *names, struct fold_folded *out,
                struct fold_error *error) {
    if (items.count == 1)
        return fold_color_item(&items.at[0], names, out, error);
    EACH (item, items) {
        if (item->kind == ITEM_NUMBER || item->kind == ITEM_DIM || item->kind == ITEM_STR
            || item->kind == ITEM_SLASH)
            return fold_not_color_kind(error);
    }
    return fold_fail(TEXT("forma-kind"), TEXT("a colour is one value"), error);
}

// fold.rs:339-344
static bool fold_not_color_kind(struct fold_error *error) {
    return fold_fail(
        TEXT("forma-kind"),
        TEXT("not a colour: a type token is CSS `font` syntax with a size (`-exact-body/1.35 Inter`), "
             "a family a stack (`\"Inter\", system-ui`); write its kind (`: type`, `: family`) where it "
             "is not inferred"),
        error);
}

// fold.rs:346-368
bool fold_color_item(const struct item *item, struct fold_names *names, struct fold_folded *out,
                     struct fold_error *error) {
    if (item->kind == ITEM_HASH) {
        struct color_parsed_option parsed = color_parse(format("#{}", item->hash));
        if (parsed.some && parsed.value.kind == COLOR_PARSED_LEGACY) {
            *out = (struct fold_folded){FOLD_FOLDED_ONE, .one = half_legacy(parsed.value.legacy.srgb)};
            return true;
        }
        return fold_fail(TEXT("forma-kind"), format("`#{}` is not a colour", item->hash), error);
    }
    if (item->kind == ITEM_IDENT)
        return fold_ident(item->ident, names, out, error);
    if (item->kind == ITEM_FUNC)
        return fold_func(item->func.name, item->func.args, item->func.text, names, out, error);
    if (item->kind == ITEM_NUMBER || item->kind == ITEM_PERCENT || item->kind == ITEM_DIM
        || item->kind == ITEM_STR)
        return fold_not_color_kind(error);
    return fold_fail(TEXT("forma-kind"), TEXT("not a colour"), error);
}

// fold.rs:370-421
bool fold_ident(struct slice name, struct fold_names *names, struct fold_folded *out,
                struct fold_error *error) {
    struct fold_named named;
    if (!names->named(names->self, name, &named, error))
        return false;
    if (named.kind == FOLD_NAMED_COLOR) {
        *out = named.color;
        return true;
    }
    if (named.kind == FOLD_NAMED_NUMBER)
        return fold_fail_named(name, TEXT("a number"), error);
    if (named.kind == FOLD_NAMED_LENGTH)
        return fold_fail_named(name, TEXT("a length"), error);
    if (named.kind == FOLD_NAMED_SHADOW)
        return fold_fail_named(name, TEXT("a shadow token"), error);
    if (named.kind == FOLD_NAMED_DURATION || named.kind == FOLD_NAMED_EASING)
        return fold_fail_named(name, TEXT("a motion token"), error);
    if (named.kind == FOLD_NAMED_TYPE)
        return fold_fail_named(name, TEXT("a type token"), error);
    if (named.kind == FOLD_NAMED_FAMILY)
        return fold_fail_named(name, TEXT("a family token"), error);
    if (named.kind == FOLD_NAMED_ROLE) {
        *out = (struct fold_folded){FOLD_FOLDED_HOST, .host = {FOLD_HOST_ROLE, .role = named.role}};
        return true;
    }
    struct color_parsed_option parsed = color_parse(name);
    if (parsed.some && parsed.value.kind == COLOR_PARSED_LEGACY) {
        *out = (struct fold_folded){FOLD_FOLDED_ONE, .one = half_legacy(parsed.value.legacy.srgb)};
        return true;
    }
    if (parsed.some && parsed.value.kind == COLOR_PARSED_CURRENT)
        return fold_fail(TEXT("forma-kind"),
                         TEXT("`currentcolor` is the element's own colour, which no token can hold"), error);
    if (slice_is(name, "-exact-tint"))
        return fold_fail(TEXT("forma-unknown-token"),
                         TEXT("`-exact-tint` is unknown. Use `AccentColor` for the system accent."), error);
    return fold_fail(TEXT("forma-unknown-token"), format("`{}` is no token, dial, role or CSS colour", name),
                     error);
}

// fold.rs:424-429
// One colour argument: a lone item.
static bool fold_one_color(struct item_list arg, struct slice what, struct fold_names *names,
                           struct fold_folded *out, struct fold_error *error) {
    if (arg.count == 1)
        return fold_color_item(&arg.at[0], names, out, error);
    return fold_fail(TEXT("forma-syntax"), format("`{}` takes a colour here", what), error);
}

// fold.rs:431-477
bool fold_func(struct slice name, struct item_list_list args, struct slice text, struct fold_names *names,
               struct fold_folded *out, struct fold_error *error) {
    // A level of the fold, counted with the tokens it follows (`bound`).
    struct deeper_option level = bound_deeper();
    if (!level.some) {
        struct slice_slice_pair why = bound_too_deep();
        *error = (struct fold_error){why.first, why.second};
        return false;
    }
    bool ok = fold_function(name, args, text, names, out, error);
    deeper_drop(&level.value);
    return ok;
}

// The body of fold_func, run while its level of the fold is held.
static bool fold_function(struct slice name, struct item_list_list args, struct slice text,
                          struct fold_names *names, struct fold_folded *out, struct fold_error *error) {
    if (slice_is(name, "light-dark")) {
        if (args.count != 2)
            return fold_fail(TEXT("forma-syntax"), TEXT("`light-dark()` takes two colours"), error);
        struct fold_folded a, b;
        if (!fold_one_color(args.at[0], text, names, &a, error))
            return false;
        if (!fold_one_color(args.at[1], text, names, &b, error))
            return false;
        const struct fold_host *host;
        struct half light, dark;
        if (!fold_folded_side(&a, false, &light, &host)) {
            *error = fold_residual_pair(host);
            return false;
        }
        if (!fold_folded_side(&b, true, &dark, &host)) {
            *error = fold_residual_pair(host);
            return false;
        }
        *out = (struct fold_folded){FOLD_FOLDED_PAIR, .pair = {light, dark}};
        return true;
    }
    if (slice_is(name, "color-mix"))
        return color_fn_mix(args, text, names, out, error);
    if (slice_is(name, "contrast-color")) {
        if (args.count != 1)
            return fold_fail(TEXT("forma-syntax"), TEXT("`contrast-color()` takes one colour"), error);
        struct fold_folded a;
        if (!fold_one_color(args.at[0], text, names, &a, error))
            return false;
        if (!fold_folded_fixed(&a, names, error))
            return false;
        struct fold_folded_ref_list inputs = {};
        PUSH(&inputs, &a);
        return fold_per_side(inputs, text, fold_contrast_side, NULL, out, error);
    }
    if (slice_is(name, "-exact-platform-color"))
        return fold_platform(args, text, names, out, error);
    if (slice_is(name, "var"))
        return fold_fail(TEXT("forma-var"),
                         TEXT("a token is named bare (`surface.card`), not through `var()`"), error);
    if (slice_in(name, "rgb", "rgba", "hsl", "hsla", "hwb", "lab", "lch", "oklab", "oklch", "color")) {
        bool from = args.count && args.at[0].count && args.at[0].at[0].kind == ITEM_IDENT
                    && slice_equal_ignore_case(args.at[0].at[0].ident, TEXT("from"));
        if (from)
            return color_fn_relative(name, args, text, names, out, error);
        return color_fn_absolute(name, args, text, names, out, error);
    }
    if (slice_in(name, "calc", "min", "max", "clamp", "round"))
        return fold_not_color_kind(error);
    return fold_fail(TEXT("forma-kind"), format("`{}()` is not a colour function", name), error);
}

// fold.rs:479-487
static struct fold_error fold_residual_pair(const struct fold_host *host) {
    return (struct fold_error){
        TEXT("forma-residual"),
        format("`light-dark()` with the host value `{}` as a side is not supported yet",
               fold_host_text(host)),
    };
}

// fold.rs:493-540
bool fold_platform(struct item_list_list args, struct slice text, struct fold_names *names,
                   struct fold_folded *out, struct fold_error *error) {
    struct slice shape = TEXT("`-exact-platform-color(ios <name>, macos <name>, web <name>, <fallback>)`");
    if (args.count < 2)
        return fold_fail(TEXT("forma-syntax"), format("`{}`: {}", text, shape), error);
    struct item_list fallback = args.at[args.count - 1];
    uint32_t parts = args.count - 1;
    uint32_t open = slice_find(text, TEXT("("), 0);
    uint32_t start = open == NONE ? 0 : open + 1;
    uint32_t end = text.length ? text.length - 1 : 0;
    struct slice inner = slice_range(text, start, end);
    // The platform names as written, which the kernel reads as text.
    struct slice_list written = {};
    struct slice rest = inner;
    for (;;) {
        struct slice_slice_pair_option split = lex_split_top(rest, ',');
        if (!split.some)
            break;
        PUSH(&written, slice_trim(split.value.first));
        rest = split.value.second;
    }
    struct builder platform = {};
    put(&platform, TEXT("-exact-platform-color("));
    struct slice_list seen = {};
    uint32_t checked = parts < written.count ? parts : written.count;
    for (uint32_t i = 0; i < checked; i++) {
        struct slice p, name;
        fold_split_space(written.at[i], &p, &name);
        name = slice_trim(name);
        bool ok = false;
        if (slice_in(p, "ios", "macos"))
            ok = fold_native_name_ok(name);
        else if (slice_is(p, "web"))
            ok = name.length && !fold_contains_any(name, "{};");
        if (!ok || slice_list_has(seen, p))
            return fold_fail(TEXT("forma-syntax"),
                             format("`{}`: {}, each platform once; an iOS or macOS name is a documented "
                                    "UIColor/NSColor class colour (`systemTealColor`) or `named:<asset>`",
                                    text, shape),
                             error);
        PUSH(&seen, p);
        put_format(&platform, "{} {}, ", p, name);
    }
    struct fold_folded fb;
    if (!fold_one_color(fallback, text, names, &fb, error))
        return false;
    if (!fold_folded_fixed(&fb, names, error))
        return false;
    struct slice_x2 values;
    if (fb.kind == FOLD_FOLDED_ONE && fb.one.kind == HALF_LEGACY) {
        values.at[0] = half_clip(fb.one);
        values.at[1] = half_clip(fb.one);
    } else if (fb.kind == FOLD_FOLDED_PAIR && fb.pair.first.kind == HALF_LEGACY
               && fb.pair.second.kind == HALF_LEGACY) {
        values.at[0] = half_clip(fb.pair.first);
        values.at[1] = half_clip(fb.pair.second);
    } else {
        return fold_fail(
            TEXT("forma-kind"),
            format("`{}`: a platform colour's fallback is a legacy colour or a `light-dark()` of two", text),
            error);
    }
    put(&platform, fold_folded_css(&fb));
    put_byte(&platform, ')');
    *out = (struct fold_folded){FOLD_FOLDED_HOST,
                                .host = {FOLD_HOST_PLATFORM, .platform = {built(&platform), values}}};
    return true;
}

// fold.rs:544-555
bool fold_native_name_ok(struct slice name) {
    if (slice_starts(name, TEXT("named:"))) {
        struct slice asset = slice_from(name, 6);
        if (!asset.length)
            return false;
        for (uint32_t i = 0; i < asset.length; i++) {
            uint32_t c = (unsigned char)asset.at[i];
            if (!(is_ascii_alphanumeric(c) || fold_in_set(c, "_-./ ")))
                return false;
        }
        return true;
    }
    if (name.length <= 5 || !slice_ends(name, TEXT("Color")) || !is_ascii_lower((unsigned char)name.at[0]))
        return false;
    for (uint32_t i = 0; i < name.length; i++) {
        if (!is_ascii_alphanumeric((unsigned char)name.at[i]))
            return false;
    }
    return true;
}

// fold.rs:559-573
struct rgba8 fold_contrast(struct half h) {
    struct wide w = half_wide(h);
    struct f64_x3 lin = wide_linear_srgb(&w);
    double r = fold_clamp01(lin.at[0]);
    double g = fold_clamp01(lin.at[1]);
    double b = fold_clamp01(lin.at[2]);
    double l = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    uint8_t v = 1.05 / (l + 0.05) >= (l + 0.05) / 0.05 ? 255 : 0;
    return (struct rgba8){v, v, v, 1.0};
}

// Rust's clamp to [0, 1]: NaN stays NaN.
static double fold_clamp01(double x) {
    if (x < 0.0)
        return 0.0;
    if (x > 1.0)
        return 1.0;
    return x;
}

// Whether the byte `c` is one of the ASCII characters of `set`.
static bool fold_in_set(uint32_t c, const char *set) {
    for (const char *s = set; *s; s++) {
        if (c == (uint32_t)(unsigned char)*s)
            return true;
    }
    return false;
}

// Whether a byte of `text` is one of the ASCII characters of `set`.
static bool fold_contains_any(struct slice text, const char *set) {
    for (uint32_t i = 0; i < text.length; i++) {
        if (fold_in_set((unsigned char)text.at[i], set))
            return true;
    }
    return false;
}

// `part.split_once(char::is_whitespace)`, or the whole text with an empty rest.
static void fold_split_space(struct slice part, struct slice *before, struct slice *after) {
    for (uint32_t i = 0; i < part.length;) {
        uint32_t at = i;
        if (is_whitespace(next_code_point(part, &i))) {
            *before = slice_to(part, at);
            *after = slice_from(part, i);
            return;
        }
    }
    *before = part;
    *after = (struct slice){};
}

// The CSS text of a half, as the callback of `fold_folded_text`.
static struct slice fold_half_css_cb(void *context, struct half h) {
    (void)context;
    return half_css(h);
}

// The formula text of a half, as the callback of `fold_folded_text`.
static struct slice fold_half_formula_cb(void *context, struct half h) {
    struct fold_formula_context *c = context;
    return half_formula(h, c->dial, c->context);
}

// Adds the run-time dial of a side, if it follows one.
static void fold_push_follow(struct size_list *out, struct half h) {
    if (h.kind == HALF_DIAL)
        PUSH(out, h.dial.dial);
}

// The refusal of a host value that `per_side` meets.
static struct fold_error fold_residual_host(struct slice what, const struct fold_host *host) {
    return (struct fold_error){
        TEXT("forma-residual"),
        format("`{}` over the host value `{}` does not fold at build, and no device evaluates it yet", what,
               fold_host_text(host)),
    };
}

// `contrast-color()` as a per-side function.
static bool fold_contrast_side(void *context, struct half_list sides, struct half *out,
                               struct fold_error *error) {
    (void)context;
    (void)error;
    *out = half_legacy(fold_contrast(sides.at[0]));
    return true;
}

// The refusal of a name that is a token of another kind.
static bool fold_fail_named(struct slice name, struct slice what, struct fold_error *error) {
    return fold_fail(TEXT("forma-kind"), format("`{}` is {}, not a colour", name, what), error);
}
