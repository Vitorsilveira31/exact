// contract/syntax/src/parser/expr.rs
#include "../syntax.h"

static bool parser_list_expression(struct parser *self, struct syntax_span span, struct expr *out,
                                   struct syntax_error *error);
static bool parser_record_update_fields(struct parser *self, struct syntax_span with_span,
                                        struct expr_list *out, struct syntax_error *error);

static size_t deeper(size_t a, size_t b) {
    return a > b ? a : b;
}

static bool discard_expr(void *context, struct parser *p, struct expr *out, struct syntax_error *error) {
    (void)context;
    return parser_expr(p, out, error);
}

static bool discard_record_update_field(void *context, struct parser *p, struct syntax_error *error) {
    (void)context;
    struct slice_syntax_span_pair name = {};
    struct syntax_span colon = {};
    struct expr value = {};
    TRY(parser_field_name(p, &name, error));
    TRY(parser_expect_punct(p, TEXT(":"), &colon, error));
    return parser_expr(p, &value, error);
}

static bool refuse_empty_update(struct syntax_span with_span, struct syntax_error *error) {
    *error = (struct syntax_error){
        TEXT("syntax-record-empty-update"),
        TEXT("empty record update `with {}`: provide at least one `field: expr` update, or use the base "
             "expression "
             "directly"),
        with_span,
    };
    return false;
}

// expr.rs:327-495
bool parser_postfix(struct parser *self, struct expr *out, struct syntax_error *error) {
    size_t start = self->pos;
    struct expr e = {};
    TRY(parser_primary(self, &e, error));
    parser_record_expression(self, start, &e);
    for (;;) {
        struct syntax_span last = self->tokens.at[self->pos - 1].span;
        struct syntax_span next = parser_peek(self)->span;
        if (next.line == last.line)
            TRY(parser_refuse_update_operator(self, error));
        // `xs[i]`, `s[0]`: the web's bracket indexing, directly after its value.
        if (parser_at_punct(self, TEXT("[")) && next.line == last.line && next.col == last.end_col)
            return parser_err(
                self, TEXT("syntax-refused-idiom"),
                TEXT("Contract has no `xs[i]`: write `xs.at(i)`, an option (`none` past the end; a "
                     "negative index counts from the end, unlike `xs[i]`), read as `match xs.at(i) { "
                     "case some(x) => x, case none => 0 }` with what `none` shows; for text, "
                     "`s.slice(i, i + 1)`"),
                error);
        if (parser_eat_punct(self, TEXT("?."))) {
            struct slice_syntax_span_pair name = {};
            TRY(parser_field_name(self, &name, error));
            TRY(parser_refuse_optional_call(self, name.first, name.second, error));
            TRY(parser_built(self, self->last, name.second, error));
            e = parser_build_optional_member(self, e, name.first, name.second);
            parser_record_expression(self, start, &e);
            continue;
        }
        // Postfix record update: `base with { field: expr, ... }` (LLP 1249 D1).
        // Guarded by strict two-token lookahead (`with` followed immediately by `{`)
        // so `resource ... with ctx`, `style X = Base with:`, and `with style(...):`
        // are unaffected.
        if (parser_at_ident(self, TEXT("with")) && self->pos + 1 < self->tokens.count
            && self->tokens.at[self->pos + 1].kind.kind == TOKEN_KIND_PUNCT
            && slice_is(self->tokens.at[self->pos + 1].kind.punct, "{")) {
            size_t below = self->last;
            struct syntax_span with_span = parser_next(self).span;
            struct expr_list fields = {};
            TRY(parser_record_update_fields(self, with_span, &fields, error));
            TRY(parser_built(self, deeper(below, self->last), with_span, error));
            e = (struct expr){EXPR_RECORD_UPDATE, .record_update = {BOX(e), fields, with_span}};
            parser_record_expression(self, start, &e);
            continue;
        }
        if (!parser_at_punct(self, TEXT(".")))
            break;
        parser_bump(self);
        struct slice_syntax_span_pair name = {};
        TRY(parser_field_name(self, &name, error));
        struct slice field = name.first;
        struct syntax_span span = name.second;
        // `xs.map(f)`: the web's method call, directly after the name.
        struct syntax_span after = parser_peek(self)->span;
        // `Enum.Variant(args…)` or `Enum.Variant` (LLP 1196 D2b).
        if (e.kind == EXPR_IDENT && is_ascii_upper(slice_first(e.ident.name))
            && is_ascii_upper(slice_first(field))) {
            struct slice enum_name = e.ident.name;
            if (parser_at_punct(self, TEXT("(")) && after.line == span.line
                && after.col == span.col + slice_characters(field)) {
                size_t below = self->last;
                parser_bump(self);
                struct expr_list args = {};
                TRY(parser_call_args(self, &args, error));
                TRY(parser_built(self, deeper(below, self->last), span, error));
                e = (struct expr){EXPR_ENUM_VARIANT, .enum_variant = {enum_name, field, args, span}};
                parser_record_expression(self, start, &e);
                continue;
            }
            TRY(parser_built(self, self->last, span, error));
            e = (struct expr){EXPR_ENUM_VARIANT, .enum_variant = {enum_name, field, {}, span}};
            parser_record_expression(self, start, &e);
            continue;
        }
        if (parser_at_punct(self, TEXT("(")) && after.line == span.line
            && after.col == span.col + slice_characters(field)) {
            if (slice_is(field, "from") && e.kind == EXPR_IDENT && slice_is(e.ident.name, "Array")) {
                size_t below = self->last;
                parser_bump(self);
                struct expr_list args = {};
                TRY(parser_call_args(self, &args, error));
                if (args.count != 1 || !parser_eat_punct(self, TEXT("."))
                    || !parser_at_ident(self, TEXT("length"))) {
                    *error = (struct syntax_error){
                        TEXT("syntax-method-call"),
                        TEXT("Write `Array.from(text).length` with one string to count Unicode scalars."),
                        span,
                    };
                    return false;
                }
                parser_bump(self);
                TRY(parser_built(self, deeper(below, self->last), span, error));
                e = (struct expr){EXPR_CALL, .call = {ARRAY_FROM_LENGTH, args, span}};
                parser_record_expression(self, start, &e);
                continue;
            }
            if (slice_in(field, "find", "some", "every", "isSome", "isNone", "prepend", "append", "toggle")) {
                size_t below = self->last;
                struct expr_option lowered = {};
                TRY(parser_try_vnext_collection_method(self, e, field, span, &lowered, error));
                if (!lowered.some)
                    UNREACHABLE("internal error: entered unreachable code");
                TRY(parser_built(self, deeper(below, self->last), span, error));
                e = lowered.value;
                parser_record_expression(self, start, &e);
                continue;
            }
            // @ref LLP 1116.015 D2 — a roster function whose first argument is
            // its subject is called on it: `s.trim()` is `trim(s)`.
            if (idioms_is_method(field)) {
                size_t below = self->last;
                parser_bump(self);
                struct expr_list rest = {};
                TRY(parser_call_args(self, &rest, error));
                struct expr_list args = {};
                PUSH(&args, e);
                EXTEND(&args, rest);
                TRY(parser_built(self, deeper(below, self->last), span, error));
                PUSH(&self->methods, {field, span, self->in_block});
                e = (struct expr){EXPR_CALL, .call = {field, args, span}};
                parser_record_expression(self, start, &e);
                continue;
            }
            struct slice message = format("`.{}(…)` is a method call: {}", field, idioms_method_fix(field));
            *error = (struct syntax_error){TEXT("syntax-method-call"), message, span};
            return false;
        }
        TRY(parser_built(self, self->last, span, error));
        // `xs.length` is `length(xs)`, which the checker resolves by the
        // receiver's type: a record's `length` field is read as one
        // (@ref LLP 1116.015 D2).
        if (slice_is(field, "length")) {
            PUSH(&self->methods, {field, span, self->in_block});
            e = (struct expr){EXPR_CALL, .call = {field, LIST_OF(struct expr_list, e), span}};
        } else {
            e = (struct expr){EXPR_MEMBER, .member = {BOX(e), field, span}};
        }
        parser_record_expression(self, start, &e);
    }
    *out = e;
    return true;
}

// expr.rs:499-518
bool parser_refuse_update_operator(const struct parser *self, struct syntax_error *error) {
    if (self->pos + 1 >= self->tokens.count)
        return true;
    const struct lexer_token *first = parser_peek(self);
    const struct lexer_token *second = &self->tokens.at[self->pos + 1];
    if (first->kind.kind == TOKEN_KIND_PUNCT && second->kind.kind == TOKEN_KIND_PUNCT
        && slice_in(first->kind.punct, "-", "+") && slice_equal(first->kind.punct, second->kind.punct)
        && first->span.line == second->span.line && first->span.end_col == second->span.col) {
        struct slice sign = first->kind.punct;
        return parser_err(
            self, TEXT("syntax-refused-idiom"),
            format("Contract has no `{}{}`: write `n {} 1`, or `n = n {} 1` in an action; for double "
                   "negation write `-(-n)` or `- -n`",
                   sign, sign, sign, sign),
            error);
    }
    return true;
}

// expr.rs:520-553
bool parser_primary(struct parser *self, struct expr *out, struct syntax_error *error) {
    struct lexer_token t = parser_next(self);
    struct syntax_span span = t.span;
    // A leaf's depth; a composite records its own below.
    self->last = 1;
    switch (t.kind.kind) {
    case TOKEN_KIND_NUMBER:
        *out = (struct expr){EXPR_NUMBER, .number = {t.kind.number, span}};
        return true;
    case TOKEN_KIND_UNIT:
        *out = (struct expr){
            EXPR_STR,
            .str = {format("{}{}", vnext_format_unit_number(t.kind.unit.value), t.kind.unit.unit), span}};
        return true;
    case TOKEN_KIND_STR:
        *out = (struct expr){EXPR_STR, .str = {t.kind.str, span}};
        return true;
    case TOKEN_KIND_TEMPLATE:
        return parser_template(self, t.kind.template, span, out, error);
    case TOKEN_KIND_PUNCT:
        if (slice_is(t.kind.punct, "(")) {
            TRY(parser_expr(self, out, error));
            struct syntax_span close = {};
            return parser_expect_punct(self, TEXT(")"), &close, error);
        }
        if (slice_is(t.kind.punct, "["))
            return parser_list_expression(self, span, out, error);
        if (slice_is(t.kind.punct, "?")) {
            struct cst_mark_option mark = {};
            if (self->tokens.at[self->pos - 1].raw_idx.some)
                mark = (struct cst_mark_option){true, {self->tokens.at[self->pos - 1].raw_idx.value}};
            *out = parser_parse_typed_hole(self, span);
            parser_finish(self, mark, SYNTAX_KIND_HOLE_EXPR);
            return true;
        }
        if (slice_is(t.kind.punct, "/-")) {
            *error = (struct syntax_error){
                TEXT("syntax-slashdash-placement"),
                TEXT("`/-` disables a whole declaration, member, view node, or list item — not a binary "
                     "operand"),
                span,
            };
            return false;
        }
        break;
    case TOKEN_KIND_IDENT:
        return parser_primary_ident(self, t.kind.ident, span, out, error);
    default:
        break;
    }
    *error = expr_expected_expression(&t.kind, span);
    return false;
}

// expr.rs:558-594
static bool parser_list_expression(struct parser *self, struct syntax_span span, struct expr *out,
                                   struct syntax_error *error) {
    struct expr_list items = {};
    size_t deepest = 0;
    while (!parser_at_punct(self, TEXT("]"))) {
        if (parser_at_slashdash(self)) {
            struct cst_mark_option mark = parser_mark(self);
            parser_bump(self); // `/-`
            struct expr discarded = {};
            TRY(parser_discarding_expr(self, discard_expr, nullptr, &discarded, error));
            parser_finish(self, mark, SYNTAX_KIND_SLASHDASH_ITEM);
            if (!parser_eat_punct(self, TEXT(",")))
                break;
            continue;
        }
        if (parser_at_punct(self, TEXT(".")) || parser_at_punct(self, TEXT("..")))
            return parser_err(self, TEXT("syntax-refused-idiom"),
                              TEXT("Contract has no spread: write `xs.concat([x])` for `[...xs, x]`"), error);
        struct expr item = {};
        TRY(parser_expr(self, &item, error));
        PUSH(&items, item);
        deepest = deeper(deepest, self->last);
        if (!parser_eat_punct(self, TEXT(",")))
            break;
    }
    if (!parser_eat_punct(self, TEXT("]")))
        return parser_err(
            self, TEXT("syntax-expected"),
            format("expected `,` or `]` in a list, found {}", parser_describe(parser_peek_kind(self))),
            error);
    TRY(parser_built(self, deepest, span, error));
    *out = (struct expr){EXPR_LIST, .list = {items, span}};
    return true;
}

// expr.rs:600-679
// Parse `{ field: expr, ... }` for postfix record updates (`LLP 1249` D1). Skips `Newline` tokens
// inside braces so both single-line and multi-line updates with trailing commas parse cleanly.
static bool parser_record_update_fields(struct parser *self, struct syntax_span with_span,
                                        struct expr_list *out, struct syntax_error *error) {
    struct syntax_span ignored = {};
    TRY(parser_expect_punct(self, TEXT("{"), &ignored, error));
    struct expr_list fields = {};
    size_t deepest = 0;
    parser_skip_newlines(self);
    if (parser_eat_punct(self, TEXT("}")))
        return refuse_empty_update(with_span, error);
    while (!parser_at_punct(self, TEXT("}"))) {
        if (parser_at_slashdash(self)) {
            struct cst_mark_option mark = parser_mark(self);
            parser_bump(self); // `/-`
            TRY(parser_discarding_unit(self, discard_record_update_field, nullptr, error));
            parser_finish(self, mark, SYNTAX_KIND_SLASHDASH_ITEM);
            parser_skip_newlines(self);
            parser_eat_punct(self, TEXT(","));
            parser_skip_newlines(self);
            continue;
        }
        size_t field_start = self->pos;
        struct slice_syntax_span_pair name = {};
        TRY(parser_field_name(self, &name, error));
        parser_skip_newlines(self);
        if (parser_at_punct(self, TEXT("=")))
            return parser_err(
                self, TEXT("syntax-record-field-colon"),
                format("record update fields use `:`, not `=`: write `{}: <value>`", name.first), error);
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind == TOKEN_KIND_NEWLINE
            || (kind->kind == TOKEN_KIND_PUNCT && slice_in(kind->punct, ",", "}"))) {
            *error = (struct syntax_error){
                TEXT("syntax-record-field-colon"),
                format("record update fields require explicit `: value` (no field punning): write `{}: {}`",
                       name.first, name.first),
                name.second,
            };
            return false;
        }
        TRY(parser_expect_punct(self, TEXT(":"), &ignored, error));
        parser_skip_newlines(self);
        struct expr value = {};
        TRY(parser_expr(self, &value, error));
        deepest = deeper(deepest, self->last);
        struct expr arg = {EXPR_NAMED_ARG, .named_arg = {name.first, BOX(value), name.second}};
        parser_record_expression(self, field_start, &arg);
        PUSH(&fields, arg);
        parser_skip_newlines(self);
        if (!parser_eat_punct(self, TEXT(",")))
            break;
        parser_skip_newlines(self);
    }
    if (!parser_eat_punct(self, TEXT("}")))
        return parser_err(self, TEXT("syntax-expected"),
                          format("expected `,` or `}}` in record update, found {}",
                                 parser_describe(parser_peek_kind(self))),
                          error);
    if (fields.count == 0)
        return refuse_empty_update(with_span, error);
    self->last = deepest;
    *out = fields;
    return true;
}
