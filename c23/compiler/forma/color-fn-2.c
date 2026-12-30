// forma/src/color_fn.rs
#include "forma.h"

static bool color_fn_relative_hdr(enum space space, const struct item *source, struct item_list rest,
                                  struct slice text, struct fold_names *names, struct fold_folded *out,
                                  struct fold_error *error);
static struct f64_list_f64_pair color_fn_normalise(struct f64_option_list given);

// An achromatic colour: its sRGB components agree to within rounding.
static bool color_fn_achromatic(struct wide w) {
    struct f64_x3 rgb = color_fn_components(w, MIX_SPACE_SRGB);
    double spread = fmax(fmax(rgb.at[0], rgb.at[1]), rgb.at[2]) - fmin(fmin(rgb.at[0], rgb.at[1]), rgb.at[2]);
    return spread < 1e-6;
}

// The components and keyword values of `color(from X …)` or `rgb(from X …)`, and the sides they fold to.
struct relative_sides {
    enum mix_space space;
    bool bytes;
    struct slice_x3 keys;
    struct color_fn_slot_x3 slots;
    struct item_list main;
    const struct item *alpha;
    struct fold_names *names;
};

static bool color_fn_relative_sides(void *context, struct half_list s, struct half *out,
                                    struct fold_error *error) {
    const struct relative_sides *r = context;
    struct wide src = half_wide(s.at[0]);
    struct f64_x3 values = color_fn_components(src, r->space);
    if (r->bytes)
        for (uint32_t i = 0; i < 3; i++)
            values.at[i] *= 255.0;
    struct bool_x3 polar = {{r->space == MIX_SPACE_HSL || r->space == MIX_SPACE_HWB, false,
                             r->space == MIX_SPACE_LCH || r->space == MIX_SPACE_OKLCH}};
    // CSS Color 4's thresholds: an hsl or hwb grey, a chroma under 0.0015 in lch, under 0.000004 in
    // oklch (§9.3, §9.5). A hue written in the space is the source's own, gray or not (§4.4.1).
    bool gray = false;
    if (!color_fn_in_own_space(src, r->space)) {
        switch (r->space) {
        case MIX_SPACE_HSL:
        case MIX_SPACE_HWB:
            gray = color_fn_achromatic(src);
            break;
        case MIX_SPACE_LCH:
            gray = fabs(values.at[1]) < 0.0015;
            break;
        case MIX_SPACE_OKLCH:
            gray = fabs(values.at[1]) < 0.000004;
            break;
        default:
            break;
        }
    }
    struct channels ch = {.names = r->keys, .values = values, .alpha = {true, src.alpha}};
    for (uint32_t i = 0; i < 3; i++)
        ch.missing.at[i] = polar.at[i] && gray;
    struct f64_x3 c = {};
    for (uint32_t i = 0; i < 3; i++)
        TRY(color_fn_component(&r->main.at[i], r->slots.at[i], &ch, r->names, &c.at[i], error));
    double a = src.alpha;
    if (r->alpha)
        TRY(color_fn_component(r->alpha, (struct color_fn_slot){COLOR_FN_SLOT_CHANNEL, .channel = 1.0}, &ch,
                               r->names, &a, error));
    if (r->bytes)
        for (uint32_t i = 0; i < 3; i++)
            c.at[i] /= 255.0;
    return color_fn_wide_from(r->space, c, a, out, error);
}

// color_fn.rs:513-595
bool color_fn_relative(struct slice name, struct item_list_list args, struct slice text,
                       struct fold_names *names, struct fold_folded *out, struct fold_error *error) {
    if (args.count != 1)
        return fold_fail(TEXT("forma-syntax"), format("`{}`: a relative colour has no commas", text), error);
    struct item_list arg = args.at[0];
    if (arg.count < 2)
        return fold_fail(TEXT("forma-syntax"), format("`{}`: `from` takes a colour", text), error);
    const struct item *source = &arg.at[1];
    struct item_list rest = SUBLIST(arg, 2, arg.count);
    enum mix_space space;
    struct slice_x3 keys;
    struct color_fn_slot_x3 slots;
    struct mix_space_slice_x3_color_fn_slot_x3_triple_option spec = color_fn_spec(name);
    if (spec.some) {
        space = spec.value.first;
        keys = spec.value.second;
        slots = spec.value.third;
    } else {
        if (!rest.count || rest.at[0].kind != ITEM_IDENT)
            return fold_fail(TEXT("forma-syntax"), format("`{}`: `color(from X <space> …)`", text), error);
        struct slice id = rest.at[0].ident;
        struct item_list tail = SUBLIST(rest, 1, rest.count);
        struct space_option hdr = color_fn_hdr_space(id);
        if (hdr.some)
            return color_fn_relative_hdr(hdr.value, source, tail, text, names, out, error);
        struct mix_space_slice_x3_pair_option color = color_fn_color_space(id);
        if (!color.some)
            return fold_fail(TEXT("forma-syntax"), format("`{}` is not a `color()` space", id), error);
        rest = tail;
        space = color.value.first;
        keys = color.value.second;
        for (uint32_t i = 0; i < 3; i++)
            slots.at[i] = (struct color_fn_slot){COLOR_FN_SLOT_CHANNEL, .channel = 1.0};
    }
    bool bytes = slice_in(name, "rgb", "rgba");
    struct item_list_item_ref_pair channels = {};
    TRY(color_fn_channels(rest, text, &channels, error));
    struct fold_folded folded = {};
    TRY(fold_color_item(source, names, &folded, error));
    TRY(fold_folded_fixed(&folded, names, error));
    struct relative_sides ctx = {space, bytes, keys, slots, channels.first, channels.second, names};
    return fold_per_side(LIST_OF(struct fold_folded_ref_list, &folded), text, color_fn_relative_sides, &ctx,
                         out, error);
}

// color_fn.rs:598-608
struct space_option color_fn_hdr_space(struct slice id) {
    if (slice_equal_ignore_case(id, TEXT("rec2100-pq")))
        return (struct space_option){.some = true, .value = SPACE_REC2100_PQ};
    if (slice_equal_ignore_case(id, TEXT("rec2100-hlg")))
        return (struct space_option){.some = true, .value = SPACE_REC2100_HLG};
    if (slice_equal_ignore_case(id, TEXT("rec2100-linear")))
        return (struct space_option){.some = true, .value = SPACE_REC2100_LINEAR};
    return (struct space_option){};
}

// The channels of `color(from X rec2100-pq r g b)` in the HDR space, and the names and state to fold them.
struct relative_hdr_sides {
    enum space space;
    struct item_list main;
    const struct item *alpha;
    struct fold_names *names;
};

static bool color_fn_relative_hdr_sides(void *context, struct half_list s, struct half *out,
                                        struct fold_error *error) {
    const struct relative_hdr_sides *r = context;
    struct wide src = half_wide(s.at[0]);
    struct f64_x3 values = src.c;
    if (src.space != r->space) {
        struct f64_x3_option converted = color_rec2100_from_linear_srgb(r->space, wide_linear_srgb(&src));
        if (converted.some)
            values = converted.value;
    }
    struct channels ch = {
        .names = {{TEXT("r"), TEXT("g"), TEXT("b")}}, .values = values, .alpha = {true, src.alpha}};
    struct f64_x3 c = {};
    for (uint32_t i = 0; i < 3; i++)
        TRY(color_fn_component(&r->main.at[i], (struct color_fn_slot){COLOR_FN_SLOT_CHANNEL, .channel = 1.0},
                               &ch, r->names, &c.at[i], error));
    double a = src.alpha;
    if (r->alpha)
        TRY(color_fn_component(r->alpha, (struct color_fn_slot){COLOR_FN_SLOT_CHANNEL, .channel = 1.0}, &ch,
                               r->names, &a, error));
    a = a < 0.0 ? 0.0 : a > 1.0 ? 1.0 : a;
    *out = (struct half){.kind = HALF_WIDE, .wide = {r->space, c, a, {{false, false, false, false}}}};
    return true;
}

// `color(from X rec2100-pq r g b)`: X's channels in the HDR space.
static bool color_fn_relative_hdr(enum space space, const struct item *source, struct item_list rest,
                                  struct slice text, struct fold_names *names, struct fold_folded *out,
                                  struct fold_error *error) {
    struct item_list_item_ref_pair channels = {};
    TRY(color_fn_channels(rest, text, &channels, error));
    struct fold_folded folded = {};
    TRY(fold_color_item(source, names, &folded, error));
    TRY(fold_folded_fixed(&folded, names, error));
    struct relative_hdr_sides ctx = {space, channels.first, channels.second, names};
    return fold_per_side(LIST_OF(struct fold_folded_ref_list, &folded), text, color_fn_relative_hdr_sides,
                         &ctx, out, error);
}

// The weights of the colours of a `color-mix()`, and the alpha multiplier, and the interpolation.
struct mix_sides {
    struct f64_list weights;
    struct interpolation how;
    double multiplier;
};

static bool color_fn_mix_sides(void *context, struct half_list s, struct half *out,
                               struct fold_error *error) {
    const struct mix_sides *m = context;
    struct color_fn_end acc = color_fn_end(half_wide(s.at[0]), m->how.space);
    double total = m->weights.at[0];
    // One colour after another: the running mix toward the next, by its share of the weight so far
    // (CSS Color 5's n-ary mix). Exact in a rectangular space; in a polar one each step takes its own
    // shorter or longer hue, which can differ a little from one n-way average.
    for (uint32_t i = 1; i < s.count && i < m->weights.count; i++) {
        double w = m->weights.at[i];
        total += w;
        // All 0% so far: an even step, as CSS Color 5 mixes them.
        double t = total > 0.0 ? w / total : 0.5;
        acc = color_fn_step(acc, color_fn_end(half_wide(s.at[i]), m->how.space), t, m->how);
    }
    TRY(color_fn_finite_components((struct f64_list){acc.c.at, 3, 3}, error));
    return color_fn_wide_from(m->how.space, acc.c, acc.alpha * m->multiplier, out, error);
}

// color_fn.rs:658-747
bool color_fn_mix(struct item_list_list args, struct slice text, struct fold_names *names,
                  struct fold_folded *out, struct fold_error *error) {
    struct slice shape = TEXT("`color-mix([in <space>,] <colour> [<percentage>], …)`");
    bool explicit_how = args.count && args.at[0].count && args.at[0].at[0].kind == ITEM_IDENT
                        && slice_equal_ignore_case(args.at[0].at[0].ident, TEXT("in"));
    struct interpolation how = INTERPOLATION_OKLAB;
    struct item_list_list colours = args;
    if (explicit_how) {
        struct item_list first = args.at[0];
        if (first.count > 4)
            return fold_fail(TEXT("forma-syntax"), shape, error);
        struct slice_list words = {};
        EACH (item, first) {
            if (item->kind != ITEM_IDENT) {
                *error = color_fn_syntax(shape);
                return false;
            }
            PUSH(&words, item->ident);
        }
        struct interpolation_size_pair_option parsed = interpolation_parse(words);
        if (!parsed.some || parsed.value.second != words.count)
            return fold_fail(TEXT("forma-syntax"), shape, error);
        how = parsed.value.first;
        colours = SUBLIST(args, 1, args.count);
    }
    if (!colours.count)
        return fold_fail(TEXT("forma-syntax"), format("`{}`: {} takes at least one colour", text, shape),
                         error);
    struct fold_folded_ref_list folded = {};
    struct f64_option_list given = {};
    EACH (arg, colours) {
        const struct item *color = nullptr, *pct_item = nullptr;
        EACH (item, *arg) {
            bool is_pct =
                item->kind == ITEM_PERCENT || (item->kind == ITEM_FUNC && color_fn_is_math(item->func.name));
            const struct item **slot = is_pct ? &pct_item : &color;
            if (*slot)
                return fold_fail(TEXT("forma-syntax"), shape, error);
            *slot = item;
        }
        if (!color)
            return fold_fail(TEXT("forma-syntax"), shape, error);
        struct f64_option pct = {};
        if (pct_item) {
            TRY(color_fn_component(pct_item, (struct color_fn_slot){COLOR_FN_SLOT_PERCENTAGE}, &NO_CHANNELS,
                                   names, &pct.value, error));
            pct.some = true;
        }
        if (pct.some && !(pct.value >= 0.0 && pct.value <= 100.0))
            return fold_fail(TEXT("forma-syntax"), format("`{}`: percentages are 0–100%", text), error);
        struct fold_folded f = {};
        TRY(fold_color_item(color, names, &f, error));
        PUSH(&folded, BOX(f));
        PUSH(&given, pct);
    }
    struct f64_list_f64_pair normal = color_fn_normalise(given);
    EACH (f, folded) {
        struct size_list dials = fold_folded_follows(*f);
        if (dials.count) {
            *error = names->runtime_use(names->self, dials.at[0], true);
            return false;
        }
    }
    struct mix_sides ctx = {normal.first, how, normal.second};
    return fold_per_side(folded, text, color_fn_mix_sides, &ctx, out, error);
}

// CSS Color 5's percentage normalisation: the weights, summing to 1 (all 0 when every percentage
// is), and the alpha multiplier.
static struct f64_list_f64_pair color_fn_normalise(struct f64_option_list given) {
    double specified = 0.0;
    uint32_t omitted = 0;
    EACH (p, given) {
        if (p->some)
            specified += p->value;
        else
            omitted++;
    }
    double share = omitted ? fmax(100.0 - specified, 0.0) / (double)omitted : 0.0;
    struct f64_list all = {};
    double sum = 0.0;
    EACH (p, given) {
        double w = p->some ? p->value : share;
        sum += w;
        PUSH(&all, w);
    }
    if (sum <= 0.0)
        return (struct f64_list_f64_pair){all, 0.0};
    for (uint32_t i = 0; i < all.count; i++)
        all.at[i] /= sum;
    return (struct f64_list_f64_pair){all, fmin(sum / 100.0, 1.0)};
}

// color_fn.rs:792-798
struct size_option color_fn_polar(enum mix_space space) {
    switch (space) {
    case MIX_SPACE_HSL:
    case MIX_SPACE_HWB:
        return (struct size_option){.some = true, .value = 0};
    case MIX_SPACE_LCH:
    case MIX_SPACE_OKLCH:
        return (struct size_option){.some = true, .value = 2};
    default:
        return (struct size_option){};
    }
}

// color_fn.rs:800-820
struct color_fn_end color_fn_end(struct wide w, enum mix_space space) {
    struct f64_x3 c = color_fn_components(w, space);
    // A written hue acts as normal even on a gray (CSS Color 4 §4.4.1): only the hue a conversion
    // gives an achromatic colour is powerless.
    bool written = color_fn_in_own_space(w, space);
    bool gray = false;
    if (!written) {
        switch (space) {
        case MIX_SPACE_HSL:
        case MIX_SPACE_HWB:
            gray = color_fn_achromatic(w);
            break;
        case MIX_SPACE_LCH:
        case MIX_SPACE_OKLCH:
            gray = fabs(c.at[1]) < 1e-6;
            break;
        default:
            break;
        }
    }
    return (struct color_fn_end){.c = c, .alpha = w.alpha, .gray = gray, .written = written};
}

// color_fn.rs:826-857
struct color_fn_end color_fn_step(struct color_fn_end a, struct color_fn_end b, double t,
                                  struct interpolation how) {
    struct size_option hue = color_fn_polar(how.space);
    if (hue.some) {
        if (a.gray && !b.gray)
            a.c.at[hue.value] = b.c.at[hue.value];
        else if (!a.gray && b.gray)
            b.c.at[hue.value] = a.c.at[hue.value];
        // As `exact_color::mix` goes round, so a transition agrees.
        b.c.at[hue.value] =
            mix_hue_arc(a.c.at[hue.value], b.c.at[hue.value], how.hue, a.written && b.written);
    }
    double alpha = a.alpha + (b.alpha - a.alpha) * t;
    struct f64_x3 c = {};
    for (uint32_t i = 0; i < 3; i++) {
        if (hue.some && hue.value == i) {
            c.at[i] = color_wrap(a.c.at[i] + (b.c.at[i] - a.c.at[i]) * t, 360.0);
            continue;
        }
        double pa = a.c.at[i] * a.alpha, pb = b.c.at[i] * b.alpha;
        double v = pa + (pb - pa) * t;
        c.at[i] = alpha > 0.0 ? v / alpha : v;
    }
    return (struct color_fn_end){
        .c = c, .alpha = alpha, .gray = a.gray && b.gray, .written = a.written && b.written};
}
