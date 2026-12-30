// kernel/style/src/gradient.rs
#include "style.h"

enum : size_t { MAX_LAYERS = 4 };
static const struct slice_slice_pair REFUSED_1[] = {
    {TEXT("repeating-radial-gradient("),
     TEXT("repeating-radial-gradient() is not implemented; a gradient paints once")},
    {TEXT("repeating-conic-gradient("),
     TEXT("repeating-conic-gradient() is not implemented; a gradient paints once")},
    {TEXT("url("), TEXT("an image as a background is not implemented; `background-image` takes a gradient")},
    {TEXT("image-set("), TEXT("image-set() is not implemented; `background-image` takes a gradient")},
    {TEXT("cross-fade("), TEXT("cross-fade() is not implemented; `background-image` takes a gradient")},
};
const struct slice_slice_pair_list REFUSED = {(void *)REFUSED_1, 5, 0};

static bool gradient_one_gradient(struct slice css, struct gradient *out, struct slice *error);
static struct interpolation_option gradient_interpolation_with(const struct gradient *self, bool dark,
                                                               struct wide_value *(*wide)(void *context,
                                                                                          uint16_t),
                                                               void *context);
static struct f32_style_color_pair_list_option gradient_collect_interpolated(
    const struct gradient *self, bool dark, struct wide_value *(*lookup)(void *context, uint16_t),
    void *lookup_context, struct f32_style_color_pair (*map)(void *context, float, struct f64_x3, double),
    void *map_context);
static struct slice_list gradient_split_top_iter(struct slice text, uint32_t sep);
static void gradient_words_remove_range(struct gradient_words *self, size_t start, size_t end);
static bool gradient_starts_with_ascii_ci(struct slice text, struct slice prefix_lower);
static struct wide_value *gradient_wide_lookup(void *context, uint16_t id);
static struct f32_style_color_pair gradient_ramp_color(void *context, float at, struct f64_x3 c, double a);
static struct f32_wide_pair_list gradient_half_stops(const struct gradient *self, bool dark,
                                                     struct wide_value *(*lookup)(void *context, uint16_t),
                                                     void *context);

static struct wide_value *gradient_wide_lookup(void *context, uint16_t id) {
    (void)context;
    return wide(id);
}

static struct f32_style_color_pair gradient_ramp_color(void *context, float at, struct f64_x3 c, double a) {
    (void)context;
    return (struct f32_style_color_pair){at, style_color_from_linear_srgb(c, a)};
}

// gradient.rs:107-118
struct f32_x2_bool_pair gradient_direction_axis(struct gradient_direction self) {
    if (self.kind == GRADIENT_DIRECTION_ANGLE) {
        float radians = self.angle * (3.14159265358979323846f / 180.0f);
        return (struct f32_x2_bool_pair){{{sinf(radians), -cosf(radians)}}, false};
    }
    return (struct f32_x2_bool_pair){{{self.corner.right ? 1.0f : -1.0f, self.corner.bottom ? 1.0f : -1.0f}},
                                     true};
}

#if EXACT_WASM
// gradient.rs:150-152
thread_local struct background_image_option (*GRADIENT_LINKED)(struct slice);
#endif

// gradient.rs:168-173
struct background_image_option background_image_parse(struct slice css) {
#if EXACT_WASM
    if (!GRADIENT_LINKED)
        return (struct background_image_option){};
    return GRADIENT_LINKED(css);
#else
    struct background_image image = {};
    struct slice error = {};
    if (background_image_check(css, &image, &error))
        return (struct background_image_option){true, image};
    return (struct background_image_option){};
#endif
}

// gradient.rs:176-195
bool background_image_check(struct slice css, struct background_image *out, struct slice *error) {
    css = slice_trim(css);
    if (slice_is_ignore_case(css, "none")) {
        *out = (struct background_image){};
        return true;
    }
    struct slice layers[MAX_LAYERS] = {};
    size_t count = 0;
    struct slice_list pieces = gradient_split_top_iter(css, ',');
    for (uint32_t i = 0; i < pieces.count; i++) {
        if (count == MAX_LAYERS) {
            *error = TEXT("at most four background layers");
            return false;
        }
        layers[count] = pieces.at[i];
        count++;
    }
    struct gradient_list gradients = {};
    for (size_t i = 0; i < count; i++) {
        struct gradient gradient = {};
        TRY(gradient_one_gradient(layers[i], &gradient, error));
        PUSH(&gradients, gradient);
    }
    *out = (struct background_image){.value = gradients};
    return true;
}

// gradient.rs:198-204
bool background_image_check_mask(struct slice css, struct background_image *out, struct slice *error) {
    TRY(background_image_check(css, out, error));
    if (out->value.count > 1) {
        *error = TEXT("one gradient as a mask: several mask layers are not implemented");
        return false;
    }
    return true;
}

// gradient.rs:212-214
struct gradient_list background_image_layers(const struct background_image *self) {
    return self->value;
}

// gradient.rs:244-263
struct slice_option gradient_refused_function(struct slice css) {
    if (slice_find(css, TEXT("("), 0) == NONE)
        return (struct slice_option){};
    EACH (pair, REFUSED) {
        struct slice prefix = pair->first;
        if (css.length < prefix.length)
            continue;
        for (uint32_t i = 0; i <= css.length - prefix.length; i++) {
            if (slice_equal_ignore_case(slice_range(css, i, i + prefix.length), prefix)
                && (i == 0 || !(is_ascii_alphanumeric(css.at[i - 1]) || css.at[i - 1] == '-')))
                return (struct slice_option){true, pair->second};
        }
    }
    return (struct slice_option){};
}

// gradient.rs:266-322
// One `*-gradient()` call.
static bool gradient_one_gradient(struct slice css, struct gradient *out, struct slice *error) {
    css = slice_trim(css);
    EACH (pair, REFUSED) {
        if (gradient_starts_with_ascii_ci(css, pair->first)) {
            *error = pair->second;
            return false;
        }
    }
    uint32_t open = slice_find(css, TEXT("("), 0);
    if (open == NONE) {
        *error = GRADIENT_EXPECTED;
        return false;
    }
    struct size_option close = gradient_matching(css, open);
    if (!close.some) {
        *error = GRADIENT_EXPECTED;
        return false;
    }
    if (slice_trim(slice_from(css, close.value + 1)).length) {
        *error = GRADIENT_EXPECTED;
        return false;
    }
    struct slice_list args = gradient_split_top_iter(slice_range(css, open + 1, close.value), ',');
    // `in …` may precede or follow the shape.
    struct slice first_arg = {};
    struct slice_list rest = args;
    if (args.count) {
        first_arg = args.at[0];
        rest = SUBLIST(args, 1, args.count);
    }
    struct gradient_words words = gradient_collect_words(first_arg);
    struct interpolation_option interpolation = {};
    struct slice_list words_list = gradient_words_as_slice(&words);
    for (uint32_t i = 0; i < words_list.count; i++) {
        if (!slice_equal_ignore_case(words_list.at[i], TEXT("in")))
            continue;
        struct interpolation_size_pair_option parsed =
            interpolation_parse(SUBLIST(words_list, i, words_list.count));
        if (!parsed.some) {
            *error =
                TEXT("`in` names a color space to interpolate in, as `in oklch` or `in oklch longer hue`");
            return false;
        }
        interpolation = (struct interpolation_option){true, parsed.value.first};
        gradient_words_remove_range(&words, i, i + parsed.value.second);
        break;
    }
    struct slice name = slice_trim_end(slice_to(css, open));
    bool repeating = slice_equal_ignore_case(name, TEXT("repeating-linear-gradient"));
    struct gradient_kind_bool_pair prelude = {};
    if (repeating || slice_equal_ignore_case(name, TEXT("linear-gradient"))) {
        TRY(gradient_linear_prelude_words(gradient_words_as_slice(&words), &prelude, error));
    } else if (slice_equal_ignore_case(name, TEXT("radial-gradient"))) {
        TRY(gradient_radial_prelude_words(gradient_words_as_slice(&words), &prelude, error));
    } else if (slice_equal_ignore_case(name, TEXT("conic-gradient"))) {
        TRY(gradient_conic_prelude_words(gradient_words_as_slice(&words), &prelude, error));
    } else {
        *error = GRADIENT_EXPECTED;
        return false;
    }
    struct gradient_kind kind = prelude.first;
    bool first = prelude.second;
    if (interpolation.some && !first && gradient_words_as_slice(&words).count) {
        *error = TEXT("`in` goes with the gradient's shape, before the first color stop");
        return false;
    }
    bool skip_first = first || interpolation.some;
    bool conic = kind.kind == GRADIENT_KIND_CONIC;
    struct gradient_stop_list stops = {};
    TRY(gradient_stops((struct slice_option){!skip_first, first_arg}, rest, conic, &stops, error));
    if (kind.kind == GRADIENT_KIND_RADIAL) {
        EACH (stop, stops) {
            if (stop->unit == STOP_UNIT_PX && stop->at < 0.0f) {
                *error = TEXT("negative radial length stops are not implemented");
                return false;
            }
        }
    }
    *out = (struct gradient){
        .repeating = repeating, .kind = kind, .stops = stops, .interpolation = interpolation};
    return true;
}

// gradient.rs:419-421
struct f32_style_color_pair_list gradient_resolved(const struct gradient *self, bool dark) {
    return gradient_resolved_with(self, dark, gradient_wide_lookup, NULL);
}

// gradient.rs:426-455
struct f32_style_color_pair_list gradient_resolved_with(const struct gradient *self, bool dark,
                                                        struct wide_value *(*wide)(void *context, uint16_t),
                                                        void *context) {
    struct f32_style_color_pair_list_option ramp =
        gradient_collect_interpolated(self, dark, wide, context, gradient_ramp_color, NULL);
    if (ramp.some)
        return ramp.value;
    bool pad_start = self->stops.count && self->stops.at[0].at / 100.0f > 0.0f;
    bool pad_end = self->stops.count && self->stops.at[self->stops.count - 1].at / 100.0f < 1.0f;
    struct f32_style_color_pair_list out = {};
    EACH (s, self->stops) {
        struct style_color color = STYLE_COLOR_TRANSPARENT;
        if (s->color.kind == COLOR_VALUE_WIDE) {
            struct wide_value *w = wide(context, s->color.wide);
            if (w)
                color = color_value_resolve(wide_value_fallback(w), dark);
        } else {
            color = color_value_resolve(s->color, dark);
        }
        if (pad_start && out.count == 0)
            PUSH(&out, {0.0f, color});
        PUSH(&out, {s->at / 100.0f, color});
    }
    if (pad_end && out.count) {
        struct style_color last = out.at[out.count - 1].second;
        PUSH(&out, {1.0f, last});
    }
    return out;
}

// gradient.rs:460-462
struct interpolation_option gradient_interpolation(const struct gradient *self, bool dark) {
    return gradient_interpolation_with(self, dark, gradient_wide_lookup, NULL);
}

// gradient.rs:464-489
static struct interpolation_option gradient_interpolation_with(const struct gradient *self, bool dark,
                                                               struct wide_value *(*wide)(void *context,
                                                                                          uint16_t),
                                                               void *context) {
    if (self->interpolation.some)
        return self->interpolation;
    bool any_missing = false;
    EACH (s, self->stops) {
        if (s->color.kind != COLOR_VALUE_WIDE)
            continue;
        struct wide_value *w = wide(context, s->color.wide);
        if (!w)
            continue;
        bool is_dark = dark && w->dark.some;
        if (w->modern.at[is_dark])
            return (struct interpolation_option){true, INTERPOLATION_OKLAB};
        struct bool_x4 missing = wide_value_half(w, is_dark).missing;
        for (int k = 0; k < 4; k++)
            any_missing |= missing.at[k];
    }
    return (struct interpolation_option){any_missing, {.space = MIX_SPACE_SRGB, .hue = HUE_METHOD_SHORTER}};
}

// gradient.rs:507-512
struct interpolation_f32_wide_pair_list_pair_option gradient_mixed(const struct gradient *self, bool dark) {
    struct interpolation_option how = gradient_interpolation(self, dark);
    if (!how.some)
        return (struct interpolation_f32_wide_pair_list_pair_option){};
    struct f32_wide_pair_list stops = gradient_half_stops(self, dark, gradient_wide_lookup, NULL);
    return (struct interpolation_f32_wide_pair_list_pair_option){true, {how.value, stops}};
}

// gradient.rs:514-552
static struct f32_style_color_pair_list_option gradient_collect_interpolated(
    const struct gradient *self, bool dark, struct wide_value *(*lookup)(void *context, uint16_t),
    void *lookup_context, struct f32_style_color_pair (*map)(void *context, float, struct f64_x3, double),
    void *map_context) {
    struct interpolation_option how = gradient_interpolation_with(self, dark, lookup, lookup_context);
    if (!how.some)
        return (struct f32_style_color_pair_list_option){};
    struct f32_wide_pair_list stops = gradient_half_stops(self, dark, lookup, lookup_context);
    return (struct f32_style_color_pair_list_option){
        true, ramp_sampled_f32_style_color_pair(stops, how.value, map, map_context)};
}

// The stops that have a colour, positioned from 0 to 1, in order.
static struct f32_wide_pair_list gradient_half_stops(const struct gradient *self, bool dark,
                                                     struct wide_value *(*lookup)(void *context, uint16_t),
                                                     void *context) {
    struct f32_wide_pair_list stops = {};
    EACH (s, self->stops) {
        struct wide_option w = gradient_half(s->color, dark, lookup, context);
        if (w.some)
            PUSH(&stops, {s->at / 100.0f, w.value});
    }
    return stops;
}

// gradient.rs:580-593
struct wide_option gradient_half(struct color_value c, bool dark,
                                 struct wide_value *(*lookup)(void *context, uint16_t), void *context) {
    if (c.kind == COLOR_VALUE_WIDE) {
        struct wide_value *w = lookup(context, c.wide);
        if (!w)
            return (struct wide_option){};
        return (struct wide_option){true, wide_value_half(w, dark)};
    }
    struct style_color color = color_value_resolve(c, dark);
    struct wide value = {
        .space = SPACE_SRGB,
        .c = {.at = {style_color_r(color) / 255.0, style_color_g(color) / 255.0,
                     style_color_b(color) / 255.0}},
        .alpha = style_color_a(color) / 255.0,
    };
    return (struct wide_option){true, value};
}

// gradient.rs:632-634
void gradient_hex(struct builder *out, struct style_color c) {
    put_format(out, "#{:08x}", c.value);
}

// gradient.rs:648-650
void gradient_color_css(struct builder *out, struct color_value color) {
    gradient_color_text(out, color, COLOR_TEXT_CSS);
}

// gradient.rs:653-682
void gradient_color_text(struct builder *out, struct color_value color, enum color_text mode) {
    switch (color.kind) {
    case COLOR_VALUE_FIXED:
        gradient_hex(out, color.fixed);
        break;
    case COLOR_VALUE_LIGHT_DARK:
        put(out, TEXT("light-dark("));
        gradient_hex(out, color.light_dark.light);
        put(out, TEXT(", "));
        gradient_hex(out, color.light_dark.dark);
        put_byte(out, ')');
        break;
    case COLOR_VALUE_WIDE: {
        struct wide_value *w = wide(color.wide);
        put(out, w ? w->text : TEXT("transparent"));
        break;
    }
    case COLOR_VALUE_PROFILED: {
        struct profiled_value *p = profiled(color.profiled);
        put(out, p ? p->text : TEXT("transparent"));
        break;
    }
    case COLOR_VALUE_MOVING: {
        struct f64_x3_f64_pair_option linear = color_value_moving_linear(color);
        struct f64_x3 rgb = {};
        double a = 0.0;
        if (linear.some) {
            rgb = linear.value.first;
            a = linear.value.second;
        }
        put_format(out, "color(srgb-linear {} {} {}", js(rgb.at[0]), js(rgb.at[1]), js(rgb.at[2]));
        if (a < 1.0)
            put_format(out, " / {}", js(a));
        put_byte(out, ')');
        break;
    }
    default:
        roles_reference_css(out, color, mode);
        break;
    }
}

// gradient.rs:685-700
struct size_option gradient_matching(struct slice text, size_t open) {
    size_t depth = 0;
    for (size_t i = open; i < text.length; i++) {
        if (text.at[i] == '(') {
            depth++;
        } else if (text.at[i] == ')') {
            depth--;
            if (depth == 0)
                return (struct size_option){true, i};
        }
    }
    return (struct size_option){};
}

// gradient.rs:702-706
static struct slice_list gradient_split_top_iter(struct slice text, uint32_t sep) {
    struct slice_list pieces = word_split_top_level(text, sep);
    struct slice_list out = {};
    EACH (piece, pieces) {
        struct slice trimmed = slice_trim(*piece);
        if (sep != ' ' || trimmed.length)
            PUSH(&out, trimmed);
    }
    return out;
}

// gradient.rs:714-719
struct slice_list gradient_words_as_slice(const struct gradient_words *self) {
    if (self->kind == GRADIENT_WORDS_HEAP)
        return self->heap;
    return (struct slice_list){(struct slice *)self->inline_.bytes.at, (uint32_t)self->inline_.length, 0};
}

// gradient.rs:721-732
static void gradient_words_remove_range(struct gradient_words *self, size_t start, size_t end) {
    if (self->kind == GRADIENT_WORDS_HEAP) {
        REMOVE(&self->heap, start, end - start);
        return;
    }
    size_t count = end - start;
    for (size_t i = end; i < self->inline_.length; i++)
        self->inline_.bytes.at[i - count] = self->inline_.bytes.at[i];
    self->inline_.length -= count;
}

// gradient.rs:735-752
struct gradient_words gradient_collect_words(struct slice text) {
    struct slice_list pieces = gradient_split_top_iter(text, ' ');
    if (pieces.count > 12)
        return (struct gradient_words){.kind = GRADIENT_WORDS_HEAP, .heap = pieces};
    struct gradient_words out = {.kind = GRADIENT_WORDS_INLINE};
    for (uint32_t i = 0; i < pieces.count; i++)
        out.inline_.bytes.at[i] = pieces.at[i];
    out.inline_.length = pieces.count;
    return out;
}

// gradient.rs:755-758
static bool gradient_starts_with_ascii_ci(struct slice text, struct slice prefix_lower) {
    return text.length >= prefix_lower.length
           && slice_equal_ignore_case(slice_range(text, 0, prefix_lower.length), prefix_lower);
}

// gradient.rs:763-765
struct slice_list gradient_split_top(struct slice text, uint32_t sep) {
    return gradient_split_top_iter(text, sep);
}
