// contract/lower/src/theme.rs
#include "lower.h"

static struct slice_syntax_span_pair_option theme_refused_literal(const struct ast_attr *a,
                                                                  struct syntax_span span);
static struct slice_option theme_missing_measure(struct lower_cx *cx, struct slice text,
                                                 struct syntax_span span, struct generated_style_id_list rows,
                                                 bool (*accepts)(void *context, struct expr), void *context);
static struct slice_option theme_native_colour(struct slice value);

// Writes the refusal and returns false.
static bool theme_refuse(struct slice id, struct slice message, struct syntax_span span,
                         struct lower_error *error) {
    *error = (struct lower_error){id, message, span};
    return false;
}

// The reason a message gives after its last `: `, or the whole message.
static struct slice theme_reason(struct slice message) {
    struct slice before = {}, why = {};
    return slice_rsplit_once(message, TEXT(": "), &before, &why) ? why : message;
}

static bool theme_admits_all(enum theme_kind kind, struct generated_style_id_list rows) {
    EACH (row, rows)
        if (!theme_admits(kind, *row))
            return false;
    return true;
}

static bool theme_colour_any(struct generated_style_id_list rows) {
    EACH (row, rows)
        if (scan_colour_codec(*row))
            return true;
    return false;
}

static bool theme_inherits_any(struct generated_style_id_list rows) {
    EACH (row, rows)
        if (generated_style_id_inherited(*row))
            return true;
    return false;
}

// Whether the kernel's kind for `kind` is absent or does not admit `row`.
static bool theme_row_misfits(enum measure_kind kind, enum generated_style_id row) {
    struct theme_kind_option kernel = theme_kernel_kind(kind);
    return !kernel.some || !theme_admits(kernel.value, row);
}

// Whether `name` is a dotted name that is no base name, no theme name and no token the design declares.
static bool theme_absent_name(struct lower_cx *cx, struct slice name) {
    if (!scan_dotted_name(name) || scale_is_base(name) || theme_names(name))
        return false;
    EACH (declared, cx->scale_declared)
        if (slice_equal(*declared, name))
            return false;
    return !theme_measure_named(cx, name).some;
}

// Whether `ch` ends a word of a length in `theme_missing_measure`.
static bool theme_separator(uint32_t ch) {
    return is_ascii_space(ch) || ch == ',' || ch == '(' || ch == ')' || ch == '*' || ch == '/';
}

// Whether `text` is a token name: a letter or `-`, then letters, digits, `-`, `_` or `.`.
static bool theme_name_like(struct slice text) {
    if (!text.length || !(is_ascii_letter(text.at[0]) || text.at[0] == '-'))
        return false;
    for (uint32_t i = 0; i < text.length; i++) {
        uint32_t c = (unsigned char)text.at[i];
        if (!is_ascii_alphanumeric(c) && c != '-' && c != '_' && c != '.')
            return false;
    }
    return true;
}

// Whether `e` is a text naming a length or number token.
static bool theme_named_length(struct lower_cx *cx, const struct expr *e) {
    return e->kind == EXPR_STR && theme_measure_named(cx, e->str.text).some;
}

// The text at the refusal's span, through the branches of `?:`, `match` and `let`.
static struct slice_syntax_span_pair_option theme_refused_at(const struct expr *v, struct syntax_span span) {
    switch (v->kind) {
    case EXPR_STR:
        if (syntax_span_equal(v->str.span, span))
            return (struct slice_syntax_span_pair_option){true, {v->str.text, v->str.span}};
        return (struct slice_syntax_span_pair_option){};
    case EXPR_TERNARY: {
        struct slice_syntax_span_pair_option at = theme_refused_at(v->ternary.yes, span);
        return at.some ? at : theme_refused_at(v->ternary.no, span);
    }
    case EXPR_MATCH: {
        struct slice_syntax_span_pair_option at = theme_refused_at(v->match.some, span);
        return at.some ? at : theme_refused_at(v->match.none, span);
    }
    case EXPR_LET:
        return theme_refused_at(v->let.body, span);
    default:
        return (struct slice_syntax_span_pair_option){};
    }
}

// One side of a native colour: a wide colour clipped to sRGB, or a hex colour as written.
static struct slice_option theme_native_side(struct slice css) {
    struct color_parsed_option parsed = color_parse(css);
    if (!parsed.some)
        return (struct slice_option){};
    if (parsed.value.kind == COLOR_PARSED_WIDE)
        return (struct slice_option){true, half_clip((struct half){HALF_WIDE, .wide = parsed.value.wide})};
    if (slice_starts(css, TEXT("#")))
        return (struct slice_option){true, css};
    return (struct slice_option){};
}

// theme.rs:980-982
struct slice_slice_pair_list theme_motion_tokens(struct lower_cx *cx) {
    return cx->motion;
}

// theme.rs:986-1017
void theme_leaves(const struct expr *v, struct slice_expr_ref_pair_list *bound, struct expr_ref_list *out) {
    switch (v->kind) {
    case EXPR_TERNARY:
        theme_leaves(v->ternary.yes, bound, out);
        theme_leaves(v->ternary.no, bound, out);
        return;
    case EXPR_MATCH:
        theme_leaves(v->match.some, bound, out);
        theme_leaves(v->match.none, bound, out);
        return;
    case EXPR_LET:
        PUSH(bound, ((struct slice_expr_ref_pair){v->let.name, v->let.value}));
        theme_leaves(v->let.body, bound, out);
        (void)POP(bound);
        return;
    case EXPR_IDENT:
        // Its value, in the scope it was bound in.
        for (uint32_t i = bound->count; i-- > 0;) {
            if (slice_equal(bound->at[i].first, v->ident.name)) {
                struct slice_expr_ref_pair_list outer = {};
                for (uint32_t j = 0; j < i; j++)
                    PUSH(&outer, bound->at[j]);
                theme_leaves(bound->at[i].second, &outer, out);
                return;
            }
        }
        PUSH(out, v);
        return;
    default:
        PUSH(out, v);
        return;
    }
}

// theme.rs:1021-1029
bool theme_names_measures(struct lower_cx *cx, const struct expr *v) {
    struct expr_ref_list leaves = {};
    struct slice_expr_ref_pair_list bound = {};
    theme_leaves(v, &bound, &leaves);
    bool any = false, all = true;
    EACH (e, leaves) {
        bool named = theme_named_length(cx, *e);
        any = any || named;
        all = all && (named || (*e)->kind == EXPR_NUMBER);
    }
    return any && all;
}

// theme.rs:1037-1192
bool theme_measure_row(struct lower_cx *cx, const struct ast_attr *a, struct generated_style_id_list rows,
                       bool string,
                       bool (*check)(void *context, const struct ast_attr *, struct lower_error *error),
                       void *context, struct lower_error *error) {
    struct expr_ref_list all = {};
    struct slice_expr_ref_pair_list bound = {};
    theme_leaves(&a->value, &bound, &all);
    // A computed string in a number row may name any number token (values.rs
    // admits one): each must suit the row in every app mode, as a literal
    // naming it must (a press scale positive). A length row's computed text
    // is the kernel's to read at run time, as any computed string is.
    bool computed = false;
    EACH (e, all)
        computed = computed || (string && (*e)->kind != EXPR_STR && (*e)->kind != EXPR_NUMBER);
    if (computed && theme_admits_all(THEME_KIND_NUMBER, rows)) {
        EACH (measure, cx->measures) {
            if (measure->second != MEASURE_KIND_NUMBER)
                continue;
            EACH (value, measure->third) {
                double n;
                struct parse_float_error parse_error;
                if (!num_parse_f64(*value, &n, &parse_error))
                    continue;
                struct ast_attr alt = *a;
                alt.value = (struct expr){EXPR_NUMBER, .number = {n, expr_span(&a->value)}};
                struct lower_error e;
                if (!check(context, &alt, &e))
                    return theme_refuse(TEXT("forma-kind"),
                                        format("`{}`'s computed value may name `{}`, which is `{}` in some "
                                               "app mode, which `{}` does not take: {}",
                                               a->name, measure->first, *value, a->name,
                                               theme_reason(e.message)),
                                        expr_span(&a->value), error);
            }
        }
    }
    EACH (leaf, all) {
        if ((*leaf)->kind != EXPR_STR)
            continue;
        struct slice text = (*leaf)->str.text;
        struct syntax_span span = (*leaf)->str.span;
        struct slice trimmed = slice_trim(text);
        // A motion token is a component of a transition or animation only,
        // written in there before this check (D3).
        EACH (token, cx->motion)
            if (slice_equal(token->first, trimmed))
                return theme_refuse(
                    TEXT("forma-kind"),
                    format("`{}=\"{}\"`: `{}` is a motion token, a component of a `transition` or "
                           "`animation` value (`transition=\"opacity {} ease\"`)",
                           a->name, trimmed, trimmed, trimmed),
                    span, error);
        // A type token is `font`'s, a family `font-family`'s (stage 6 C),
        // each lowered there before this check.
        struct measure_kind_slice_list_pair_option measure = theme_measure_values(cx, text);
        if (measure.some
            && (measure.value.first == MEASURE_KIND_TYPE || measure.value.first == MEASURE_KIND_FAMILY)) {
            struct slice row_name =
                measure.value.first == MEASURE_KIND_TYPE ? TEXT("font") : TEXT("font-family");
            return theme_refuse(TEXT("forma-kind"),
                                format("`{}=\"{}\"`: `{}` is a {} token, which `{}` names (`{}=\"{}\"`)",
                                       a->name, trimmed, trimmed, measure_kind_name(measure.value.first),
                                       row_name, row_name, trimmed),
                                span, error);
        }
        if (!measure.some)
            continue;
        enum measure_kind kind = measure.value.first;
        struct slice_list values = measure.value.second;
        struct slice kind_name = measure_kind_name(kind);
        uint32_t misfit = 0;
        while (misfit < rows.count && !theme_row_misfits(kind, rows.at[misfit]))
            misfit++;
        if (misfit == rows.count) {
            // Each tuple's value checked as the row checks its literal (the
            // kernel's codec, and what the compiler adds: a text style only a
            // font size, a press scale positive), not the default's alone.
            EACH (value, values) {
                struct expr literal = {EXPR_STR, .str = {*value, span}};
                double n;
                struct parse_float_error parse_error;
                if (kind == MEASURE_KIND_NUMBER && num_parse_f64(*value, &n, &parse_error))
                    literal = (struct expr){EXPR_NUMBER, .number = {n, span}};
                struct ast_attr alt = *a;
                alt.value = literal;
                struct lower_error e;
                if (!check(context, &alt, &e)) {
                    // An expression over base names: the column it fails in.
                    struct slice place = TEXT("in some app mode");
                    struct measure_kind_slice_list_pair_option written = theme_measure_written(cx, trimmed);
                    if (written.some) {
                        struct slice_option at = scale_place(kind, written.value.second, *value);
                        if (at.some)
                            place = at.value;
                    }
                    return theme_refuse(
                        TEXT("forma-kind"),
                        format("`{}=\"{}\"`: `{}` is the {} `{}` {}, which `{}` does not take: {}", a->name,
                               trimmed, trimmed, kind_name, *value, place, a->name, theme_reason(e.message)),
                        span, error);
                }
            }
            // By its tuples: a base, or an expression over one, varies by
            // column, never by an app axis.
            struct measure_kind_slice_list_pair_option written = theme_measure_written(cx, trimmed);
            if (written.some && written.value.second.count > 1 && theme_inherits_any(rows))
                return theme_refuse(
                    TEXT("forma-inherited-axis"),
                    format(
                        "`{}=\"{}\"`: `{}` varies by an app axis, and `{}` is inherited: only a colour is "
                        "chosen again at a mode boundary, so an inherited row names a token with one value",
                        a->name, trimmed, trimmed, a->name),
                    span, error);
            continue;
        }
        enum generated_style_id row = rows.at[misfit];
        struct slice takes;
        if (theme_admits(THEME_KIND_BOX_SHADOW, row))
            takes = TEXT("a box shadow");
        else if (theme_admits(THEME_KIND_TEXT_SHADOW, row))
            takes = TEXT("a text shadow");
        else if (theme_admits(THEME_KIND_COLOR, row))
            takes = TEXT("a colour");
        else if (theme_admits(THEME_KIND_NUMBER, row) && !theme_admits(THEME_KIND_LENGTH, row))
            takes = TEXT("a number");
        else
            takes = TEXT("a length");
        struct slice hint = kind == MEASURE_KIND_NUMBER
                                ? TEXT(", and only `opacity`, `line-height`, `flex-grow`, `font-weight`, "
                                       "`:active` `scale` and `-exact-press-opacity` take one")
                                : TEXT("");
        return theme_refuse(TEXT("forma-kind"),
                            format("`{}=\"{}\"`: `{}` is a {} token, and `{}` takes {}{}", a->name, trimmed,
                                   trimmed, kind_name, a->name, takes, hint),
                            span, error);
    }
    return true;
}

// theme.rs:1194-1210
static struct slice_syntax_span_pair_option theme_refused_literal(const struct ast_attr *a,
                                                                  struct syntax_span span) {
    // The literal refused: the value, or the branch of `?:` or `match` at
    // the refusal's span.
    if (a->value.kind == EXPR_STR)
        return (struct slice_syntax_span_pair_option){true, {a->value.str.text, a->value.str.span}};
    return theme_refused_at(&a->value, span);
}

// theme.rs:1214-1228
struct lower_error theme_shorthand_error(const struct ast_attr *a, const struct ast_attr *part,
                                         struct lower_error error) {
    if (slice_is(error.id, "forma-unknown-token")) {
        struct slice_syntax_span_pair_option whole = theme_refused_literal(a, error.span);
        struct slice_syntax_span_pair_option side = theme_refused_literal(part, error.span);
        if (whole.some && side.some) {
            struct slice from = format("`{}=\"{}\"`", a->name, side.value.first);
            struct slice to = format("`{}=\"{}\"`", a->name, whole.value.first);
            uint32_t at = slice_find(error.message, from, 0);
            if (at != NONE)
                error.message = format("{}{}{}", slice_to(error.message, at), to,
                                       slice_from(error.message, at + from.length));
        }
    }
    return error;
}

// Classify a missing measure only if substituting a value of that kind makes the row valid. Leave
// malformed dimensions and other CSS errors alone.
// theme.rs:1232-1277
static struct slice_option theme_missing_measure(struct lower_cx *cx, struct slice text,
                                                 struct syntax_span span, struct generated_style_id_list rows,
                                                 bool (*accepts)(void *context, struct expr), void *context) {
    if (slice_find(text, TEXT("."), 0) == NONE || theme_colour_any(rows))
        return (struct slice_option){};
    if (theme_admits_all(THEME_KIND_NUMBER, rows) && theme_absent_name(cx, text)
        && accepts(context, (struct expr){EXPR_NUMBER, .number = {1.0, span}}))
        return (struct slice_option){true, text};
    if (!theme_admits_all(THEME_KIND_LENGTH, rows))
        return (struct slice_option){};
    struct slice_option first = {};
    struct builder replaced = {};
    uint32_t start = 0;
    // The end of the text stands for a space, which ends its last word.
    for (uint32_t end = 0; end <= text.length; end++) {
        uint32_t ch = end < text.length ? (unsigned char)text.at[end] : ' ';
        if (!theme_separator(ch))
            continue;
        struct slice word = slice_range(text, start, end);
        if (ch != '(' && theme_absent_name(cx, word)) {
            if (!first.some)
                first = (struct slice_option){true, word};
            put(&replaced, TEXT("1px"));
        } else {
            put(&replaced, word);
        }
        if (end < text.length) {
            put_byte(&replaced, (char)ch);
            start = end + 1;
        }
    }
    if (!first.some)
        return first;
    return accepts(context, (struct expr){EXPR_STR, .str = {built(&replaced), span}})
               ? first
               : (struct slice_option){};
}

// theme.rs:1282-1352
struct lower_error theme_token_error(struct lower_cx *cx, const struct ast_attr *a,
                                     struct generated_style_id_list rows, struct lower_error e,
                                     bool (*accepts)(void *context, struct expr), void *context) {
    struct slice_syntax_span_pair_option found = theme_refused_literal(a, e.span);
    if (!found.some)
        return e;
    struct slice text = slice_trim(found.value.first);
    struct syntax_span span = found.value.second;
    if (slice_is(e.id, "lower-attr-value")) {
        struct slice_option missing = theme_missing_measure(cx, text, span, rows, accepts, context);
        if (missing.some)
            return (struct lower_error){
                TEXT("forma-unknown-token"),
                format("`{}=\"{}\"`: the design has no token named `{}`", a->name, text, missing.value),
                span};
    }
    bool name_like = theme_name_like(text);
    // A word among others: a shadow's, a border's, a gradient's (stage 12 B3).
    if (slice_is(e.id, "lower-attr-value") && !name_like) {
        struct lower_error_option word = scan_literal_word(cx, a->name, text, rows, span);
        if (word.some)
            return word.value;
    }
    if (!slice_is(e.id, "lower-attr-value") || !name_like || !theme_bound())
        return e;
    // A length token whose form the row does not take (a text style is a
    // font size only, a hairline no font's): the kernel's reason.
    struct measure_kind_option kind = theme_measure_named(cx, text);
    if (kind.some) {
        struct slice_option declared = theme_declared(text);
        struct slice value = declared.some ? declared.value : (struct slice){};
        return (struct lower_error){TEXT("forma-kind"),
                                    format("`{}=\"{}\"`: `{}` is the {} `{}`, which `{}` does not take: {}",
                                           a->name, text, text, measure_kind_name(kind.value), value, a->name,
                                           theme_reason(e.message)),
                                    span};
    }
    bool colour = theme_colour_any(rows);
    bool named = theme_names(text);
    if (colour && !named)
        return (struct lower_error){
            TEXT("forma-unknown-token"),
            format("`{}=\"{}\"`: `{}` is no token of this app's design, no role and no CSS colour", a->name,
                   text, text),
            span};
    if (!colour && named)
        return (struct lower_error){TEXT("forma-kind"),
                                    format("`{}=\"{}\"`: `{}` is a colour token, and `{}` takes no colour",
                                           a->name, text, text, a->name),
                                    span};
    return e;
}

// theme.rs:1356-1372
// Native products read one sRGB literal per scheme. Convert only the
// final token value so expressions and web colours retain their space.
void theme_native_palette(struct plan *plan) {
    EACH (row, plan->theme) {
        if (row->kind != 0 || row->slices.len != 0)
            continue;
        if (row->value.value >= plan->strings.count)
            continue;
        struct slice_option css = theme_native_colour(plan->strings.at[row->value.value]);
        if (!css.some)
            continue;
        // An unrelated string literal may share the original pool entry.
        row->value = (struct str_id){plan->strings.count};
        PUSH(&plan->strings, css.value);
    }
}

// theme.rs:1374-1393
static struct slice_option theme_native_colour(struct slice value) {
    struct slice pair = {};
    if (slice_strip_prefix(value, TEXT("light-dark("), &pair)) {
        struct slice inner = {}, a = {}, b = {};
        if (!slice_strip_suffix(pair, TEXT(")"), &inner) || !slice_split_once(inner, TEXT(", "), &a, &b))
            return (struct slice_option){};
        if (slice_starts(a, TEXT("#")) && slice_starts(b, TEXT("#")))
            return (struct slice_option){};
        struct slice_option side_a = theme_native_side(a);
        if (!side_a.some)
            return (struct slice_option){};
        struct slice_option side_b = theme_native_side(b);
        if (!side_b.some)
            return (struct slice_option){};
        return (struct slice_option){true, format("light-dark({}, {})", side_a.value, side_b.value)};
    }
    if (slice_starts(value, TEXT("#")))
        return (struct slice_option){};
    return theme_native_side(value);
}
