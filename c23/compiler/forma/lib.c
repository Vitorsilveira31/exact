// forma/src/lib.rs
#include "forma.h"

enum : size_t { MAX_WORDS = 1024 };

static bool forma_check_uncached(struct design design, const struct vocab *vocab, struct folding *out,
                                 struct forma_diagnostic_list *error);
static struct forma_diagnostic_list forma_misnamed(const struct design *design,
                                                   struct measure_kind_list kinds, const struct vocab *vocab);
static struct forma_diagnostic_list forma_type_fixed(const struct design *design,
                                                     struct forma_check_checked_list tokens);

// Orders diagnostics by their place: line, then column.
static int by_position(const void *a, const void *b) {
    const struct forma_diagnostic *x = a, *y = b;
    if (x->line != y->line)
        return x->line < y->line ? -1 : 1;
    return (x->col > y->col) - (x->col < y->col);
}

// lib.rs:83-95
struct forma_diagnostic forma_diagnostic_new(struct slice id, struct slice message, uint32_t line,
                                             uint32_t col) {
    return (struct forma_diagnostic){id, forma_bounded_words(message), line, col};
}

// lib.rs:106-115
struct slice forma_bounded_words(struct slice words) {
    if (words.length <= MAX_WORDS)
        return words;
    uint32_t cut = MAX_WORDS - 64;
    while (((unsigned char)words.at[cut] & 0xC0) == 0x80)
        cut--;
    return format("{}… ({} bytes in all)", slice_to(words, cut), words.length);
}

// lib.rs:141-144
struct slice_option forma_exact_role(struct slice row) {
    if (row.length < 7)
        return (struct slice_option){};
    if (!slice_equal_ignore_case(slice_to(row, 7), TEXT("-exact-")))
        return (struct slice_option){};
    return (struct slice_option){true, slice_from(row, 7)};
}

// lib.rs:147-153
bool forma_role_matches_row(const struct forma_role *self, struct slice row) {
    if (self->system)
        return slice_equal_ignore_case(self->name, row);
    struct slice_option name = forma_exact_role(row);
    return name.some && slice_equal_ignore_case(self->name, name.value);
}

// lib.rs:186-202
struct slice_list vocab_named_lengths(struct slice_slice_pair_list text_styles, struct slice_list lengths) {
    struct slice_list out = {};
    EACH (style, text_styles) {
        PUSH(&out, format("-exact-{}", style->first));
        uint32_t last = slice_last(style->first);
        if (last != NONE && is_ascii_digit(last))
            PUSH(&out, format("-exact-{}-{}", slice_to(style->first, style->first.length - 1), CHAR(last)));
        if (style->second.length)
            PUSH(&out, style->second);
    }
    EACH (n, lengths)
        PUSH(&out, format("-exact-{}", *n));
    return out;
}

// lib.rs:229-231
bool forma_within_bounds(struct slice text) {
    return !css_over_limit(text).some;
}

// lib.rs:241-243
bool forma_check(struct slice src, const struct vocab *vocab, struct folding *out,
                 struct forma_diagnostic_list *error) {
    struct design design = {};
    if (!syntax_parse(src, &design, error))
        return false;
    return forma_check_design(design, vocab, out, error);
}

// lib.rs:247-249
bool forma_check_design(struct design design, const struct vocab *vocab, struct folding *out,
                        struct forma_diagnostic_list *error) {
    return forma_check_uncached(design, vocab, out, error);
}

// lib.rs:259-336
static bool forma_check_uncached(struct design design, const struct vocab *vocab, struct folding *out,
                                 struct forma_diagnostic_list *error) {
    // The checker's own bounds first: a value past them is refused where it is written, before
    // anything reads it (`bound::preflight`).
    struct forma_diagnostic_list over = bound_preflight(&design);
    if (over.count) {
        *error = over;
        return false;
    }
    // An icon naming another is read as that one, whoever folds the design (`params::laid` did this
    // alone, so `check` and an export refused it).
    icon_aliased(&design.icons);
    struct icon_icon_list_forma_diagnostic_list_pair icon = icon_check(design.icons, design.tokens);
    struct icon_icon_list icons = icon.first;
    struct forma_diagnostic_list refused = icon.second;
    // A base name is the scale's length: an icon is never one (a dial's name is an identifier, so no
    // dial is one).
    EACH (t, design.icons) {
        if (slice_list_has(vocab->bases, t->name.value))
            PUSH(&refused,
                 forma_diagnostic_new(
                     TEXT("forma-base-kind"),
                     format(
                         "`{}` is a base length (the scale's): an app sets it as a length token, not an icon",
                         t->name.value),
                     t->name.line, t->name.col));
    }
    // An icon under `theme` is refused by the icons check alone.
    struct design stripped = {};
    const struct design *colours = &design;
    bool misplaced = false;
    EACH (t, design.tokens) {
        if (icon_misplaced(t)) {
            misplaced = true;
            break;
        }
    }
    if (misplaced) {
        stripped = design_clone(&design);
        // Kept as a colour no one sees, so a value naming it is not refused a second time.
        EACH (t, stripped.tokens) {
            if (!icon_misplaced(t))
                continue;
            t->kind = (struct slice_option){};
            t->value.value = TEXT("transparent");
            t->whens.count = 0;
        }
        colours = &stripped;
    }
    struct forma_check_checked_list_size_dial_value_list_triple checked = {};
    struct forma_diagnostic_list_measure_kind_list_pair check_error = {};
    if (!check(colours, vocab, &checked, &check_error)) {
        // The checker refused: each token's kind, written or inferred.
        struct forma_diagnostic_list errors = check_error.first;
        EXTEND(&errors, forma_misnamed(&design, check_error.second, vocab));
        EXTEND(&errors, refused);
        SORT(&errors, by_position);
        *error = errors;
        return false;
    }
    struct measure_kind_list kinds = {};
    EACH (t, checked.first)
        PUSH(&kinds, t->kind);
    struct forma_diagnostic_list bad = forma_misnamed(&design, kinds, vocab);
    if (refused.count || bad.count) {
        if (!refused.count) {
            *error = bad;
            return false;
        }
        // Each refusal at once: a base name misdeclared beside another refusal is said too.
        EXTEND(&refused, bad);
        SORT(&refused, by_position);
        *error = refused;
        return false;
    }
    struct forma_check_checked_list tokens = checked.first;
    size_t tuples = checked.second;
    struct dial_value_list dials = checked.third;
    struct slice_x2_option_list fallbacks = {};
    EACH (t, tokens) {
        struct slice_x2_option fallback = {};
        if (t->values.count) {
            const struct forma_measure_value *first = &t->values.at[0];
            if (first->kind == FORMA_MEASURE_VALUE_COLOR) {
                fallback = forma_fallback(&first->color, vocab);
            } else {
                struct slice css = forma_measure_value_css(first);
                fallback = (struct slice_x2_option){true, {{css, css}}};
            }
        }
        PUSH(&fallbacks, fallback);
    }
    struct forma_diagnostic_list warnings = forma_contrast(&design, tokens, tuples, vocab);
    EXTEND(&warnings, forma_type_fixed(&design, tokens));
    struct slice_list dial_texts = {};
    EACH (d, dials)
        PUSH(&dial_texts, ir_dial_text(d));
    *out = (struct folding){
        .design = design,
        .tokens = tokens,
        .icons = icons,
        .tuples = tuples,
        .warnings = warnings,
        .fallbacks = fallbacks,
        .dials = dial_texts,
    };
    return true;
}

// lib.rs:340-357
// `forma-base-kind`: a base name the design declares as anything but a length, which every reader
// of the design refuses (the build, a write's plan), not the lowering alone.
static struct forma_diagnostic_list forma_misnamed(const struct design *design,
                                                   struct measure_kind_list kinds,
                                                   const struct vocab *vocab) {
    struct forma_diagnostic_list out = {};
    if (!vocab->bases.count)
        return out;
    uint32_t n = kinds.count < design->tokens.count ? kinds.count : design->tokens.count;
    for (uint32_t i = 0; i < n; i++) {
        enum measure_kind kind = kinds.at[i];
        const struct syntax_token *d = &design->tokens.at[i];
        if (kind == MEASURE_KIND_LENGTH || !slice_list_has(vocab->bases, d->name.value))
            continue;
        struct slice name = d->name.value;
        PUSH(&out, forma_diagnostic_new(TEXT("forma-base-kind"),
                                        format("`{}` is a base length (the scale's `{}`): an app sets it to "
                                               "a length (`{} = 12px`), not a {}",
                                               name, name, name, measure_kind_name(kind)),
                                        d->name.line, d->name.col));
    }
    return out;
}

// lib.rs:362-380
// Each type token whose size is px in some tuple (`forma-type-fixed`, D6): the author's choice
// not to scale with the person's text size, which the build does not refuse.
static struct forma_diagnostic_list forma_type_fixed(const struct design *design,
                                                     struct forma_check_checked_list tokens) {
    struct forma_diagnostic_list out = {};
    uint32_t n = tokens.count < design->tokens.count ? tokens.count : design->tokens.count;
    for (uint32_t i = 0; i < n; i++) {
        const struct forma_check_checked *t = &tokens.at[i];
        const struct syntax_token *declared = &design->tokens.at[i];
        bool px = false;
        for (uint32_t j = 0; j < t->values.count && !px; j++) {
            const struct forma_measure_value *v = &t->values.at[j];
            px = v->kind == FORMA_MEASURE_VALUE_TYPE && v->type.size.kind == MEASURE_LENGTH_PX;
        }
        if (!px)
            continue;
        PUSH(&out,
             forma_diagnostic_new(TEXT("forma-type-fixed"),
                                  format("`{}`'s size is px, so it does not follow the person's text size "
                                         "(Dynamic Type, the browser's setting): a text style or `rem` does",
                                         t->name),
                                  declared->name.line, declared->name.col));
    }
    return out;
}

// lib.rs:385-387
struct f64_x4 forma_half_rgba(struct half h) {
    return forma_rgba(half_clipped(h));
}

// lib.rs:389-396
struct f64_x4 forma_rgba(struct rgba8 c) {
    // `as u8` saturates, and NaN gives 0.
    double scaled = round(c.a * 255.0);
    uint8_t alpha = !(scaled > 0) ? 0 : scaled >= 255 ? 255 : (uint8_t)scaled;
    return (struct f64_x4){{c.r / 255.0, c.g / 255.0, c.b / 255.0, alpha / 255.0}};
}

// lib.rs:398-416
struct f64_x4_option forma_hex_rgba(struct slice hex) {
    if (!slice_starts(hex, TEXT("#")))
        return (struct f64_x4_option){};
    struct slice h = slice_from(hex, 1);
    if (h.length != 6 && h.length != 8)
        return (struct f64_x4_option){};
    struct f64_x4 rgba = {{0, 0, 0, 1.0}};
    for (uint32_t i = 0; i < 3; i++) {
        int high = hex_digit(h.at[2 * i]), low = hex_digit(h.at[2 * i + 1]);
        if (high < 0 || low < 0)
            return (struct f64_x4_option){};
        rgba.at[i] = (double)((high << 4) | low) / 255.0;
    }
    if (h.length == 8) {
        int high = hex_digit(h.at[6]), low = hex_digit(h.at[7]);
        if (high < 0 || low < 0)
            return (struct f64_x4_option){};
        rgba.at[3] = (double)((high << 4) | low) / 255.0;
    }
    return (struct f64_x4_option){true, rgba};
}

// The linear light of one sRGB channel, 0–1.
static double ratio_linear(double v) {
    return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
}

// lib.rs:418-435
struct f64_option forma_ratio_rgba(struct f64_x4 f, struct f64_x4 b) {
    if (b.at[3] < 1.0)
        return (struct f64_option){};
    double over[3];
    for (uint32_t i = 0; i < 3; i++)
        over[i] = f.at[i] * f.at[3] + b.at[i] * (1.0 - f.at[3]);
    double x =
        0.2126 * ratio_linear(over[0]) + 0.7152 * ratio_linear(over[1]) + 0.0722 * ratio_linear(over[2]);
    double y =
        0.2126 * ratio_linear(b.at[0]) + 0.7152 * ratio_linear(b.at[1]) + 0.0722 * ratio_linear(b.at[2]);
    return (struct f64_option){true, (fmax(x, y) + 0.05) / (fmin(x, y) + 0.05)};
}
