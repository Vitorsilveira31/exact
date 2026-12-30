// forma/src/lib.rs
#include "forma.h"

static struct f64_option forma_shown_ratio(struct forma_shown f, struct forma_shown b, double v);
static struct f64_over_range_option_pair_option forma_over_range(struct forma_shown f, struct forma_shown b,
                                                                 size_t dial, struct steps steps);

// One side of a pair as `contrast` reads it: a shown colour, or none when the side is not a colour.
struct contrast_shown_option {
    bool some;
    struct forma_shown value;
};

// Both sides of a pair, and whether either is a host value read at its fallback.
struct contrast_sides {
    struct contrast_shown_option side[2];
    bool residual;
};

struct contrast_sides_option {
    bool some;
    struct contrast_sides value;
};

struct contrast_shown_pair {
    struct forma_shown first, second;
};

LIST(contrast_shown_pair_list, struct contrast_shown_pair);
LIST(contrast_steps_list, struct steps_option);

// The light and dark page `accent_as_text` reads a link on when the design gives none.
static const struct f64_x4 ACCENT_PAGE[2] = {{{1.0, 1.0, 1.0, 1.0}},
                                             {{18.0 / 255.0, 18.0 / 255.0, 18.0 / 255.0, 1.0}}};

struct accent_sides {
    struct f64_x4 side[2];
};

struct accent_sides_option {
    bool some;
    struct accent_sides value;
};

static struct contrast_sides_option contrast_sides_of(const struct fold_folded *v, const struct vocab *vocab);

static struct contrast_sides_option contrast_sides_at(const struct forma_check_checked *t, size_t tuple,
                                                      const struct vocab *vocab) {
    if (tuple >= t->values.count)
        return (struct contrast_sides_option){};
    const struct fold_folded *c = forma_measure_value_color(&t->values.at[tuple]);
    return c ? contrast_sides_of(c, vocab) : (struct contrast_sides_option){};
}

// lib.rs:448-454, the closure `sides`
static struct contrast_sides_option contrast_sides_of(const struct fold_folded *v,
                                                      const struct vocab *vocab) {
    switch (v->kind) {
    case FOLD_FOLDED_ONE: {
        struct contrast_shown_option s = {true, forma_shown_of(v->one)};
        return (struct contrast_sides_option){true, {{s, s}, false}};
    }
    case FOLD_FOLDED_PAIR: {
        struct contrast_shown_option light = {true, forma_shown_of(v->pair.first)};
        struct contrast_shown_option dark = {true, forma_shown_of(v->pair.second)};
        return (struct contrast_sides_option){true, {{light, dark}, false}};
    }
    case FOLD_FOLDED_HOST:
        break;
    }
    struct slice_x2_option fallback = forma_fallback(v, vocab);
    if (!fallback.some)
        return (struct contrast_sides_option){};
    struct contrast_shown_option side[2];
    for (size_t i = 0; i < 2; i++) {
        struct f64_x4_option c = forma_hex_rgba(fallback.value.at[i]);
        side[i] = c.some ? (struct contrast_shown_option){true, {FORMA_SHOWN_FIXED, .fixed = c.value}}
                         : (struct contrast_shown_option){};
    }
    return (struct contrast_sides_option){true, {{side[0], side[1]}, true}};
}

static bool contrast_shown_same(struct forma_shown a, struct forma_shown b) {
    if (a.kind != b.kind)
        return false;
    if (a.kind == FORMA_SHOWN_DIAL)
        return fold_follow_equal(&a.dial, &b.dial);
    for (size_t i = 0; i < 4; i++) {
        if (a.fixed.at[i] != b.fixed.at[i])
            return false;
    }
    return true;
}

static bool contrast_seen(const struct contrast_shown_pair_list *seen, struct forma_shown f,
                          struct forma_shown b) {
    for (uint32_t i = 0; i < seen->count; i++) {
        const struct contrast_shown_pair *p = &seen->at[i];
        if (contrast_shown_same(p->first, f) && contrast_shown_same(p->second, b))
            return true;
    }
    return false;
}

// lib.rs:444-554
struct forma_diagnostic_list forma_contrast(const struct design *design,
                                            struct forma_check_checked_list tokens, size_t tuples,
                                            const struct vocab *vocab) {
    struct forma_diagnostic_list out = {};
    bool any_pairs = false;
    for (uint32_t i = 0; i < tokens.count && !any_pairs; i++)
        any_pairs = tokens.at[i].pairs.count > 0;
    if (!any_pairs)
        return out;

    struct contrast_steps_list steps = {};
    for (uint32_t i = 0; i < design->dials.count; i++) {
        struct steps_option s = steps_of(&design->dials.at[i]);
        if (!design->dials.at[i].runtime)
            s = (struct steps_option){};
        PUSH(&steps, s);
    }

    // The checked tokens by name, the first of each.
    struct slice_size_map by_name = {};
    for (uint32_t i = tokens.count; i-- > 0;)
        slice_size_map_put(&by_name, tokens.at[i].name, i);

    for (uint32_t ti = 0; ti < tokens.count && ti < design->tokens.count; ti++) {
        const struct forma_check_checked *t = &tokens.at[ti];
        const struct syntax_token *declared = &design->tokens.at[ti];
        if (!t->pairs.count)
            continue;
        EACH (pair, t->pairs) {
            struct size_option under = {};
            size_t *index = slice_size_map_get(by_name, *pair);
            if (index)
                under = (struct size_option){true, *index};
            struct contrast_sides_option role_bg = {};
            if (!under.some) {
                struct fold_folded host = {.kind = FOLD_FOLDED_HOST,
                                           .host = {.kind = FOLD_HOST_ROLE, .role = *pair}};
                role_bg = contrast_sides_of(&host, vocab);
            }
            struct lowest lowest = {};
            bool has_lowest = false;
            // What earlier tuples showed over a dial's range.
            struct contrast_shown_pair_list seen = {};
            for (size_t tuple = 0; tuple < tuples; tuple++) {
                struct contrast_sides_option fg = contrast_sides_at(t, tuple, vocab);
                if (!fg.some)
                    continue;
                struct contrast_sides_option bg =
                    under.some ? contrast_sides_at(&tokens.at[under.value], tuple, vocab) : role_bg;
                if (!bg.some)
                    continue;
                for (size_t side = 0; side < 2; side++) {
                    if (!fg.value.side[side].some || !bg.value.side[side].some)
                        continue;
                    struct forma_shown f = fg.value.side[side].value;
                    struct forma_shown bg_c = bg.value.side[side].value;
                    struct size_option dial = forma_shown_dial(f);
                    if (!dial.some)
                        dial = forma_shown_dial(bg_c);
                    bool has_steps = dial.some && steps.at[dial.value].some;
                    struct f64_over_range_option_pair_option found = {};
                    if (!has_steps) {
                        struct f64_option r = forma_shown_ratio(f, bg_c, 0.0);
                        if (r.some && r.value < TEXT_CONTRAST)
                            found = (struct f64_over_range_option_pair_option){true, {r.value, {}}};
                    } else if (contrast_seen(&seen, f, bg_c)) {
                        found = (struct f64_over_range_option_pair_option){};
                    } else {
                        PUSH(&seen, {f, bg_c});
                        found = forma_over_range(f, bg_c, dial.value, steps.at[dial.value].value);
                    }
                    if (!found.some)
                        continue;
                    double ratio = found.value.first;
                    if (!has_lowest || ratio < lowest.ratio) {
                        lowest = (struct lowest){ratio, tuple, side, fg.value.residual || bg.value.residual,
                                                 found.value.second};
                        has_lowest = true;
                    }
                }
            }
            if (has_lowest) {
                struct slice modes = forma_modes_of(design, lowest.tuple);
                struct slice at = modes.length ? format(" {},", modes) : TEXT("");
                struct slice value = TEXT("");
                struct slice share = TEXT("");
                if (lowest.range.some) {
                    const struct over_range *r = &lowest.range.value;
                    struct slice dial_name = design->dials.at[r->dial].name.value;
                    value = format(" at {}={}", dial_name, js(r->value));
                    share = format(", at {} of {} values", r->below, r->count);
                }
                struct slice fell =
                    lowest.residual ? TEXT("; a role or platform colour is read at its fallback") : TEXT("");
                PUSH(&out,
                     forma_diagnostic_new(
                         TEXT("forma-contrast"),
                         format("`{}` on `{}` is {:.2}:1 in{} {}{}: below {}:1, WCAG's ratio for text{}{}",
                                t->name, *pair, lowest.ratio, at,
                                lowest.side == 0 ? TEXT("light") : TEXT("dark"), value, TEXT_CONTRAST, share,
                                fell),
                         declared->name.line, declared->name.col));
            }
        }
    }
    return out;
}

// lib.rs:565-570
struct forma_shown forma_shown_of(struct half h) {
    if (h.kind == HALF_DIAL)
        return (struct forma_shown){FORMA_SHOWN_DIAL, .dial = h.dial};
    return (struct forma_shown){FORMA_SHOWN_FIXED, .fixed = forma_half_rgba(h)};
}

// lib.rs:572-577
struct size_option forma_shown_dial(struct forma_shown self) {
    if (self.kind == FORMA_SHOWN_FIXED)
        return (struct size_option){};
    return (struct size_option){true, self.dial.dial};
}

// lib.rs:579-584
struct f64_x4 forma_shown_at(struct forma_shown self, double v) {
    if (self.kind == FORMA_SHOWN_FIXED)
        return self.fixed;
    struct wide w = formula_at(&self.dial.formula, v);
    return forma_rgba(wide_srgb8(&w));
}

// lib.rs:607-609
// A pair's ratio where the dial is `v`, as the badges show it, two places cut, never rounded up
// past the line: 4.499 is 4.49, below 4.5.
static struct f64_option forma_shown_ratio(struct forma_shown f, struct forma_shown b, double v) {
    struct f64_option r = forma_ratio_rgba(forma_shown_at(f, v), forma_shown_at(b, v));
    if (r.some)
        r.value = floor(r.value * 100.0) / 100.0;
    return r;
}

// lib.rs:613-630
// A pair's lowest ratio over a run-time dial's values, if any is below the text ratio.
static struct f64_over_range_option_pair_option forma_over_range(struct forma_shown f, struct forma_shown b,
                                                                 size_t dial, struct steps steps) {
    double lowest = TEXT_CONTRAST;
    struct over_range range = {.dial = dial};
    struct f64_list values = steps_iter(steps);
    EACH (v, values) {
        struct f64_option r = forma_shown_ratio(f, b, *v);
        if (!r.some)
            return (struct f64_over_range_option_pair_option){};
        range.count++;
        if (r.value < TEXT_CONTRAST)
            range.below++;
        if (r.value < lowest) {
            lowest = r.value;
            range.value = *v;
        }
    }
    if (range.below == 0)
        return (struct f64_over_range_option_pair_option){};
    return (struct f64_over_range_option_pair_option){true, {lowest, {true, range}}};
}

// lib.rs:634-655
struct slice forma_modes_of(const struct design *design, size_t tuple) {
    size_t rest = tuple;
    struct slice_slice_pair_list picks = {};
    for (uint32_t i = design->axes.count; i-- > 0;) {
        const struct forma_syntax_axis *a = &design->axes.at[i];
        size_t n = a->values.count > 1 ? a->values.count : 1;
        size_t v = rest % n;
        rest /= n;
        if (v != 0)
            PUSH(&picks, {a->name.value, a->values.at[v]});
    }
    struct builder out = {};
    for (uint32_t k = picks.count; k-- > 0;) {
        const struct slice_slice_pair *p = &picks.at[k];
        if (k != picks.count - 1)
            put_byte(&out, ' ');
        put(&out, p->first);
        put_byte(&out, '=');
        put(&out, p->second);
    }
    return built(&out);
}

// lib.rs:662-665
struct f64_bool_pair_option forma_white_over(struct forma_check_checked_list tokens, struct slice role) {
    EACH (t, tokens) {
        if (t->role.some && slice_equal(t->role.value, role))
            return forma_white_over_token(t);
    }
    return (struct f64_bool_pair_option){};
}

// lib.rs:670-688
struct f64_bool_pair_option forma_white_over_token(const struct forma_check_checked *t) {
    struct f64_x4 white = {{1.0, 1.0, 1.0, 1.0}};
    struct f64_bool_pair_option lowest = {};
    for (uint32_t i = 0; i < t->values.count; i++) {
        const struct fold_folded *v = forma_measure_value_color(&t->values.at[i]);
        if (!v)
            continue;
        struct half sides[2];
        if (v->kind == FOLD_FOLDED_ONE) {
            sides[0] = v->one;
            sides[1] = v->one;
        } else if (v->kind == FOLD_FOLDED_PAIR) {
            sides[0] = v->pair.first;
            sides[1] = v->pair.second;
        } else {
            continue;
        }
        for (size_t side = 0; side < 2; side++) {
            struct f64_option r = forma_ratio_rgba(white, forma_half_rgba(sides[side]));
            if (r.some && (!lowest.some || r.value < lowest.value.first))
                lowest = (struct f64_bool_pair_option){true, {r.value, side == 1}};
        }
    }
    return lowest;
}

static const struct forma_check_checked *token_with_role(struct forma_check_checked_list tokens,
                                                         struct slice name) {
    EACH (t, tokens) {
        if (t->role.some && slice_equal(t->role.value, name))
            return t;
    }
    return nullptr;
}

static struct accent_sides_option accent_sides_of(const struct fold_folded *c) {
    if (!c)
        return (struct accent_sides_option){};
    if (c->kind == FOLD_FOLDED_ONE) {
        struct f64_x4 x = forma_half_rgba(c->one);
        return (struct accent_sides_option){true, {{x, x}}};
    }
    if (c->kind == FOLD_FOLDED_PAIR)
        return (struct accent_sides_option){
            true, {{forma_half_rgba(c->pair.first), forma_half_rgba(c->pair.second)}}};
    return (struct accent_sides_option){};
}

// lib.rs:694-723
struct f64_bool_pair_option forma_accent_as_text(struct forma_check_checked_list tokens) {
    const struct forma_check_checked *page = token_with_role(tokens, TEXT("Canvas"));
    if (!page)
        page = token_with_role(tokens, TEXT("background"));
    const struct forma_check_checked *accent = token_with_role(tokens, TEXT("AccentColor"));
    if (!accent)
        return (struct f64_bool_pair_option){};
    struct f64_bool_pair_option lowest = {};
    for (size_t tuple = 0; tuple < accent->values.count; tuple++) {
        const struct fold_folded *value = forma_measure_value_color(&accent->values.at[tuple]);
        struct accent_sides_option ink = accent_sides_of(value);
        if (!ink.some)
            continue;
        const struct fold_folded *ground = nullptr;
        struct accent_sides under = {{ACCENT_PAGE[0], ACCENT_PAGE[1]}};
        if (page) {
            ground =
                tuple < page->values.count ? forma_measure_value_color(&page->values.at[tuple]) : nullptr;
            struct accent_sides_option ground_sides = accent_sides_of(ground);
            if (!ground_sides.some)
                continue;
            under = ground_sides.value;
        }
        bool paired = value->kind == FOLD_FOLDED_PAIR || (ground && ground->kind == FOLD_FOLDED_PAIR);
        for (size_t side = 0; side <= (paired ? 1u : 0u); side++) {
            struct f64_option r = forma_ratio_rgba(ink.value.side[side], under.side[side]);
            if (r.some && (!lowest.some || r.value < lowest.value.first))
                lowest = (struct f64_bool_pair_option){true, {r.value, side == 1}};
        }
    }
    return lowest;
}

// lib.rs:735-740
static bool exports_spelled(struct slice a, struct slice b) {
    struct slice trimmed = b;
    struct slice rest;
    while (slice_strip_prefix(trimmed, TEXT("-exact-"), &rest))
        trimmed = rest;
    return slice_equal_ignore_case(a, b) || slice_equal_ignore_case(a, trimmed);
}

bool forma_exports_names(struct slice line, struct slice name, struct slice_option role) {
    return slice_equal(line, name)
           || (role.some && (exports_spelled(line, role.value) || exports_spelled(line, name)));
}

// lib.rs:743-758
// A legacy colour in the fallback's text is read at its 8-bit clip; any other text is kept as written.
static struct slice fallback_clip(struct slice c) {
    struct color_parsed_option parsed = color_parse(c);
    if (parsed.some && parsed.value.kind == COLOR_PARSED_LEGACY)
        return half_clip(half_legacy(parsed.value.legacy.srgb));
    return c;
}

struct slice_x2_option forma_fallback(const struct fold_folded *value, const struct vocab *vocab) {
    if (value->kind == FOLD_FOLDED_ONE) {
        struct slice c = half_clip(value->one);
        return (struct slice_x2_option){true, {{c, c}}};
    }
    if (value->kind == FOLD_FOLDED_PAIR)
        return (struct slice_x2_option){true,
                                        {{half_clip(value->pair.first), half_clip(value->pair.second)}}};
    if (value->host.kind == FOLD_HOST_PLATFORM)
        return (struct slice_x2_option){true, value->host.platform.values};
    EACH (r, vocab->roles) {
        if (forma_role_matches_row(r, value->host.role))
            return (struct slice_x2_option){
                true, {{fallback_clip(r->fallback.at[0]), fallback_clip(r->fallback.at[1])}}};
    }
    return (struct slice_x2_option){};
}
