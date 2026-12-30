// contract/lower/src/shorthands.rs
#include "lower.h"

static struct expr_list_option shorthands_template_words(struct template_part_list parts,
                                                         struct syntax_span span);

// The `let`s in scope: each name and its value.
struct let_binding {
    struct slice name;
    const struct expr *value;
};
LIST(let_env, struct let_binding);

// The `fn` bodies a call can reach (null for none), with the context the body function takes.
struct computed_cx {
    const struct expr *(*body)(void *context, struct slice);
    void *context;
};

// The most texts a computed value can spell.
enum { TEXTS_MOST = 64 };

// Marks each interpolation in the text a template's white space is split in (U+E000).
#define TEMPLATE_MARK TEXT("\uE000")

// Every text of `a` followed by every text of `b`; none when there are too many.
static struct slice_list_option texts_join(struct slice_list a, struct slice_list b) {
    if ((size_t)a.count * b.count > TEXTS_MOST)
        return (struct slice_list_option){};
    struct slice_list out = {};
    EACH (x, a)
        EACH (y, b)
            PUSH(&out, format("{}{}", *x, *y));
    return (struct slice_list_option){true, out};
}

// The texts of `a` and of `b`; none when there are too many.
static struct slice_list_option texts_either(struct slice_list a, struct slice_list b) {
    EXTEND(&a, b);
    if (a.count > TEXTS_MOST)
        return (struct slice_list_option){};
    return (struct slice_list_option){true, a};
}

// The texts a computed value can spell, one per way its `?:`, `match` and the `fn`s it calls can go.
static struct slice_list_option texts(const struct expr *e, const struct computed_cx *cx, struct let_env *env,
                                      uint8_t depth) {
    const struct expr *x = style_syntax_style_input(e);
    switch (x->kind) {
    case EXPR_STR:
        return (struct slice_list_option){true, LIST_OF(struct slice_list, x->str.text)};
    case EXPR_SOME:
        return texts(x->some.value, cx, env, depth);
    case EXPR_TEMPLATE: {
        struct slice_list all = LIST_OF(struct slice_list, TEXT(""));
        EACH (part, x->template.parts) {
            struct slice_list_option words = {};
            if (part->kind == TEMPLATE_PART_TEXT)
                words = (struct slice_list_option){true, LIST_OF(struct slice_list, part->text)};
            else
                words = texts(&part->expr, cx, env, depth);
            if (!words.some)
                return (struct slice_list_option){};
            struct slice_list_option joined = texts_join(all, words.value);
            if (!joined.some)
                return joined;
            all = joined.value;
        }
        return (struct slice_list_option){true, all};
    }
    case EXPR_BINARY:
        if (x->binary.op == BIN_OP_ADD) {
            struct slice_list_option left = texts(x->binary.left, cx, env, depth);
            if (!left.some)
                return left;
            struct slice_list_option right = texts(x->binary.right, cx, env, depth);
            if (!right.some)
                return right;
            return texts_join(left.value, right.value);
        }
        break;
    case EXPR_TERNARY: {
        struct slice_list_option yes = texts(x->ternary.yes, cx, env, depth);
        if (!yes.some)
            return yes;
        struct slice_list_option no = texts(x->ternary.no, cx, env, depth);
        if (!no.some)
            return no;
        return texts_either(yes.value, no.value);
    }
    case EXPR_MATCH: {
        struct slice_list_option some = texts(x->match.some, cx, env, depth);
        if (!some.some)
            return some;
        struct slice_list_option none = texts(x->match.none, cx, env, depth);
        if (!none.some)
            return none;
        return texts_either(some.value, none.value);
    }
    case EXPR_LET: {
        struct let_binding binding = {x->let.name, x->let.value};
        PUSH(env, binding);
        struct slice_list_option out = texts(x->let.body, cx, env, depth);
        env->count--;
        return out;
    }
    case EXPR_IDENT: {
        const struct expr *value = nullptr;
        EACH_BACK (binding, *env)
            if (slice_equal(binding->name, x->ident.name)) {
                value = binding->value;
                break;
            }
        if (value)
            return texts(value, cx, env, depth);
        break;
    }
    case EXPR_CALL: {
        const struct expr *body = cx->body(cx->context, x->call.name);
        if (!body)
            break;
        if (depth >= 8)
            return (struct slice_list_option){};
        struct let_env fresh = {};
        return texts(body, cx, &fresh, (uint8_t)(depth + 1));
    }
    default:
        break;
    }
    return (struct slice_list_option){true, LIST_OF(struct slice_list, TEXT("x"))};
}

// Whether a computed value may hold more than `most` values, or cannot be told not to.
static bool computed_more(const struct expr *e, const struct computed_cx *cx, struct let_env *env,
                          size_t most) {
    struct slice_list_option all = texts(e, cx, env, 0);
    if (!all.some)
        return true;
    EACH (text, all.value)
        if (sides_values(*text).count > most)
            return true;
    return false;
}

// Where the value builds a list that is not split at compile time: a literal arm and a template's own
// white space are split ([`sides`]); a `fn`'s result, a `let`'s value and a concatenation are not.
static struct syntax_span_option computed_lists(const struct expr *e, const struct computed_cx *cx,
                                                struct let_env *env) {
    const struct expr *x = style_syntax_style_input(e);
    switch (x->kind) {
    case EXPR_STR:
        return (struct syntax_span_option){};
    case EXPR_TEMPLATE: {
        // Refused only where an interpolation adds a value: its white space outside the template's parentheses.
        struct expr_list_option words = shorthands_template_words(x->template.parts, x->template.span);
        size_t most = words.some ? words.value.count : 1;
        if (computed_more(e, cx, env, most))
            return (struct syntax_span_option){true, expr_span(e)};
        return (struct syntax_span_option){};
    }
    case EXPR_TERNARY: {
        struct syntax_span_option yes = computed_lists(x->ternary.yes, cx, env);
        if (yes.some)
            return yes;
        return computed_lists(x->ternary.no, cx, env);
    }
    case EXPR_MATCH: {
        struct syntax_span_option some = computed_lists(x->match.some, cx, env);
        if (some.some)
            return some;
        return computed_lists(x->match.none, cx, env);
    }
    case EXPR_LET: {
        struct let_binding binding = {x->let.name, x->let.value};
        PUSH(env, binding);
        struct syntax_span_option out = computed_lists(x->let.body, cx, env);
        env->count--;
        return out;
    }
    default:
        if (computed_more(x, cx, env, 1))
            return (struct syntax_span_option){true, expr_span(x)};
        return (struct syntax_span_option){};
    }
}

// shorthands.rs:1021-1155
bool shorthands_computed_list(struct slice name, const struct expr *value,
                              const struct expr *(*body)(void *context, struct slice), void *context,
                              struct lower_error *error) {
    struct computed_cx cx = {body, context};
    struct let_env env = {};
    struct syntax_span_option found = computed_lists(value, &cx, &env);
    if (!found.some)
        return true;
    struct slice_list longhands = shorthands_longhands(name);
    struct slice_list quoted = {};
    EACH (longhand, longhands)
        PUSH(&quoted, format("`{}`", *longhand));
    return error_err(
        TEXT("lower-css-shorthand"),
        format("`{}` is computed here as a list of values, which no host splits at run time; write {} "
               "(each may be computed), or a literal `{}`",
               name, slice_join(quoted, TEXT("/")), name),
        found.value, error);
}

// The most values a value of `e` has, and the refusals of the rows it cannot take.
static bool sides_widest(struct slice name, size_t rows, const struct expr *e, size_t *out,
                         struct lower_error *error) {
    const struct expr *x = style_syntax_style_input(e);
    switch (x->kind) {
    case EXPR_STR: {
        struct slice s = x->str.text;
        struct syntax_span span = x->str.span;
        size_t n = sides_values(s).count;
        if (slice_is(name, "border-radius") && sides_elliptical(s))
            return error_err(
                TEXT("lower-attr-value"),
                format("`border-radius` takes one to four corners, each one length (top-left, "
                       "top-right, bottom-right, bottom-left); \"{}\" is an elliptical radius (`/`), "
                       "which no host draws",
                       s),
                span, error);
        if (slice_in(name, "padding-block", "margin-block") && n > 1) {
            struct slice_list longhands = shorthands_longhands(name);
            return error_err(TEXT("lower-css-shorthand"),
                             format("`{}` takes one value. To set different sides, write `{}` instead", name,
                                    slice_join(longhands, TEXT("` and `"))),
                             span, error);
        }
        if (n > rows) {
            struct slice count_text, order_text;
            if (slice_is(name, "border-radius")) {
                count_text = TEXT("one to four");
                order_text = TEXT("top-left, top-right, bottom-right, bottom-left; no `/` elliptical radii");
            } else if (slice_is(name, "gap")) {
                count_text = TEXT("one or two");
                order_text = TEXT("row, column");
            } else if (slice_in(name, "padding-inline", "margin-inline")) {
                count_text = TEXT("one or two");
                order_text = TEXT("start, end");
            } else if (rows == 2) {
                count_text = TEXT("one or two");
                order_text = TEXT("x, y");
            } else {
                count_text = TEXT("one to four");
                order_text = TEXT("top, right, bottom, left");
            }
            return error_err(
                TEXT("lower-attr-value"),
                format("`{}` takes {} values ({}); \"{}\" has {}", name, count_text, order_text, s, n), span,
                error);
        }
        *out = n;
        return true;
    }
    // Checked as the text it spells, each interpolation one value.
    case EXPR_TEMPLATE: {
        struct expr_list_option words = shorthands_template_words(x->template.parts, x->template.span);
        if (words.some && words.value.count > 1) {
            struct builder text = {};
            EACH (part, x->template.parts) {
                if (part->kind == TEMPLATE_PART_TEXT)
                    put(&text, part->text);
                else
                    put(&text, TEXT("${\u2026}"));
            }
            struct expr joined = {EXPR_STR, .str = {built(&text), x->template.span}};
            return sides_widest(name, rows, &joined, out, error);
        }
        *out = 1;
        return true;
    }
    case EXPR_TERNARY: {
        size_t yes = 0, no = 0;
        if (!sides_widest(name, rows, x->ternary.yes, &yes, error))
            return false;
        if (!sides_widest(name, rows, x->ternary.no, &no, error))
            return false;
        *out = yes > no ? yes : no;
        return true;
    }
    case EXPR_MATCH: {
        size_t some = 0, none = 0;
        if (!sides_widest(name, rows, x->match.some, &some, error))
            return false;
        if (!sides_widest(name, rows, x->match.none, &none, error))
            return false;
        *out = some > none ? some : none;
        return true;
    }
    case EXPR_LET:
        return sides_widest(name, rows, x->let.body, out, error);
    default:
        *out = 1;
        return true;
    }
}

// The value of row `i` of a shorthand whose value is `e`.
static struct expr sides_side(const struct expr *e, size_t i) {
    const struct expr *x = style_syntax_style_input(e);
    switch (x->kind) {
    case EXPR_STR: {
        struct slice_list v = sides_values(x->str.text);
        if (!v.count)
            return expr_clone(e);
        struct slice piece = v.at[sides_pick(v.count, i)];
        // A length in pixels is the number it would be on its own (`border-width` takes only numbers).
        struct slice bare = piece;
        slice_strip_suffix(piece, TEXT("px"), &bare);
        struct f64_option number = num_css_f64(bare);
        if (number.some)
            return (struct expr){EXPR_NUMBER, .number = {number.value, x->str.span}};
        return (struct expr){EXPR_STR, .str = {piece, x->str.span}};
    }
    case EXPR_TEMPLATE: {
        struct expr_list_option words = shorthands_template_words(x->template.parts, x->template.span);
        if (words.some && words.value.count > 1) {
            struct expr *word = &words.value.at[sides_pick(words.value.count, i)];
            if (word->kind == EXPR_STR)
                return sides_side(word, 0);
            return expr_clone(word);
        }
        return expr_clone(e);
    }
    case EXPR_TERNARY: {
        struct expr *yes = BOX(sides_side(x->ternary.yes, i));
        struct expr *no = BOX(sides_side(x->ternary.no, i));
        struct expr *condition = BOX(expr_clone(x->ternary.condition));
        return (struct expr){EXPR_TERNARY, .ternary = {condition, yes, no, x->ternary.span}};
    }
    case EXPR_MATCH: {
        struct expr *subject = BOX(expr_clone(x->match.subject));
        struct expr *some = BOX(sides_side(x->match.some, i));
        struct expr *none = BOX(sides_side(x->match.none, i));
        return (struct expr){EXPR_MATCH, .match = {subject, x->match.var, some, none, x->match.span}};
    }
    case EXPR_LET: {
        struct expr *value = BOX(expr_clone(x->let.value));
        struct expr *body = BOX(sides_side(x->let.body, i));
        return (struct expr){EXPR_LET, .let = {x->let.name, value, body, x->let.span}};
    }
    default:
        return expr_clone(x);
    }
}

// shorthands.rs:1164-1282
bool shorthands_sides(struct slice name, const struct expr *value, struct expr_list_option *out,
                      struct lower_error *error) {
    size_t rows = shorthands_longhands(name).count;
    size_t widest = 0;
    if (!sides_widest(name, rows, value, &widest, error))
        return false;
    if (widest < 2) {
        *out = (struct expr_list_option){};
        return true;
    }
    struct expr_list list = {};
    for (size_t i = 0; i < rows; i++) {
        struct expr row = sides_side(value, i);
        PUSH(&list, row);
    }
    *out = (struct expr_list_option){true, list};
    return true;
}

// Whether a literal interpolation is one token: non-empty, with no white space or parentheses.
static bool template_token(struct slice s) {
    if (!s.length)
        return false;
    for (uint32_t i = 0; i < s.length;) {
        uint32_t c = next_code_point(s, &i);
        if (is_whitespace(c) || c == '(' || c == ')')
            return false;
    }
    return true;
}

// shorthands.rs:1292-1347
// A template's values, split as a literal's are, at CSS white space outside parentheses in its
// text: each the template of its pieces, or the literal it is with no interpolation. `None`, so
// the template is not split, unless each interpolation is plainly part of one value: outside
// parentheses, a literal one a single token (non-empty, no white space or parentheses), and in a
// value that also holds text or only such literals. A computed interpolation holding white space
// reaches its row as a list, which the row refuses as it does `padding=pad` holding one.
static struct expr_list_option shorthands_template_words(struct template_part_list parts,
                                                         struct syntax_span span) {
    struct builder text = {};
    struct expr_ref_list exprs = {};
    size_t depth = 0;
    EACH (part, parts) {
        if (part->kind == TEMPLATE_PART_TEXT) {
            if (slice_contains(part->text, TEMPLATE_MARK))
                return (struct expr_list_option){};
            for (uint32_t i = 0; i < part->text.length; i++) {
                if (part->text.at[i] == '(')
                    depth++;
                else if (part->text.at[i] == ')') {
                    if (!depth)
                        return (struct expr_list_option){};
                    depth--;
                }
            }
            put(&text, part->text);
        } else {
            const struct expr *e = &part->expr;
            if (depth > 0 || (e->kind == EXPR_STR && !template_token(e->str.text)))
                return (struct expr_list_option){};
            put_code_point(&text, 0xE000);
            PUSH(&exprs, e);
        }
    }
    struct expr_list out = {};
    uint32_t next = 0;
    struct slice_list words = sides_values(built(&text));
    EACH (word, words) {
        struct template_part_list pieces = {};
        struct slice_list chunks = slice_split(*word, TEMPLATE_MARK);
        for (uint32_t i = 0; i < chunks.count; i++) {
            if (i > 0) {
                if (next >= exprs.count)
                    return (struct expr_list_option){};
                struct template_part interpolation = {TEMPLATE_PART_EXPR,
                                                      .expr = expr_clone(exprs.at[next++])};
                PUSH(&pieces, interpolation);
            }
            if (chunks.at[i].length) {
                struct template_part piece = {TEMPLATE_PART_TEXT, .text = chunks.at[i]};
                PUSH(&pieces, piece);
            }
        }
        // A value of computed interpolations alone may be empty.
        bool has_text = false, all_known = true;
        EACH (piece, pieces) {
            if (piece->kind == TEMPLATE_PART_TEXT)
                has_text = true;
            else if (piece->expr.kind != EXPR_STR && piece->expr.kind != EXPR_NUMBER)
                all_known = false;
        }
        if (!has_text && !all_known)
            return (struct expr_list_option){};
        struct expr item = {};
        if (pieces.count == 1 && pieces.at[0].kind == TEMPLATE_PART_TEXT)
            item = (struct expr){EXPR_STR, .str = {pieces.at[0].text, span}};
        else
            item = (struct expr){EXPR_TEMPLATE, .template = {pieces, span}};
        PUSH(&out, item);
    }
    return (struct expr_list_option){true, out};
}
