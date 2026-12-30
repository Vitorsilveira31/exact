// contract/syntax/src/parser/expr.rs
#include "../syntax.h"

static bool parser_some_expression(struct parser *self, struct syntax_span span, struct expr *out,
                                   struct syntax_error *error);
static bool parser_match_expression(struct parser *self, struct syntax_span span, struct expr *out,
                                    struct syntax_error *error);
static bool parser_call_expression(struct parser *self, struct slice name, struct syntax_span span,
                                   struct expr *out, struct syntax_error *error);

// expr.rs:682-713
bool parser_primary_ident(struct parser *self, struct slice word, struct syntax_span span, struct expr *out,
                          struct syntax_error *error) {
    // `none(value=1)`: a reserved word names no shape (LLP 1088 D5).
    if (slice_in(word, "true", "false", "none") && parser_at_punct(self, TEXT("("))) {
        struct slice reserved =
            slice_replace(names_reserved_message(word), TEXT("; choose another name"), TEXT(""));
        *error = (struct syntax_error){TEXT("syntax-keyword-as-value"),
                                       format("{}, so it names no shape or function", reserved), span};
        return false;
    }
    if (slice_is(word, "true")) {
        *out = (struct expr){EXPR_BOOL, .bool_ = {true, span}};
        return true;
    }
    if (slice_is(word, "false")) {
        *out = (struct expr){EXPR_BOOL, .bool_ = {false, span}};
        return true;
    }
    if (slice_is(word, "none")) {
        *out = (struct expr){EXPR_NONE, .none = span};
        return true;
    }
    if (slice_is(word, "some"))
        return parser_some_expression(self, span, out, error);
    // A contextual keyword (`state`, `key`, `refresh`) reads as the
    // name it is here; a reserved one is never a value (LLP 1088 D5).
    if (slice_is(word, "parseId") && parser_at_punct(self, TEXT("<")))
        return parser_parse_id_expr(self, span, out, error);
    if (slice_is(word, "match"))
        return parser_match_expression(self, span, out, error);
    if (names_is_reserved(word)) {
        *error = (struct syntax_error){
            TEXT("syntax-keyword-as-value"),
            format("`{}` is reserved in Contract (it shapes an expression), so it is not a value", word),
            span};
        return false;
    }
    if (parser_eat_punct(self, TEXT("(")))
        return parser_call_expression(self, word, span, out, error);
    *out = (struct expr){EXPR_IDENT, .ident = {word, span}};
    return true;
}

// expr.rs:716-734
static bool parser_some_expression(struct parser *self, struct syntax_span span, struct expr *out,
                                   struct syntax_error *error) {
    struct syntax_span paren;
    TRY(parser_expect_punct(self, TEXT("("), &paren, error));
    struct expr value;
    TRY(parser_expr(self, &value, error));
    // `some(xs, x => …)`: the web's `Array.prototype.some`.
    if (parser_at_punct(self, TEXT(","))) {
        struct slice_option refusal = idioms_refusal(TEXT("some"));
        struct slice hint = refusal.some
                                ? refusal.value
                                : TEXT("use `xs.some(x => ...)` to test whether any element matches");
        return parser_err(self, TEXT("syntax-refused-idiom"), format("`some(x)` makes an option; {}", hint),
                          error);
    }
    TRY(parser_expect_punct(self, TEXT(")"), &paren, error));
    if (!parser_built(self, self->last, span, error))
        return false;
    *out = (struct expr){EXPR_SOME, .some = {BOX(value), span}};
    return true;
}

// expr.rs:737-745
static bool parser_match_expression(struct parser *self, struct syntax_span span, struct expr *out,
                                    struct syntax_error *error) {
    struct expr subject;
    TRY(parser_expr(self, &subject, error));
    size_t below = self->last;
    if (parser_at_punct(self, TEXT(":")))
        return parser_slate_indented_match_expr(self, subject, below, span, out, error);
    struct syntax_span brace;
    TRY(parser_expect_punct(self, TEXT("{"), &brace, error));
    return parser_braced_match_expr(self, subject, below, span, out, error);
}

// expr.rs:748-767
static bool parser_call_expression(struct parser *self, struct slice name, struct syntax_span span,
                                   struct expr *out, struct syntax_error *error) {
    size_t start = self->pos - 2;
    struct expr_list args = {};
    TRY(parser_call_args(self, &args, error));
    if ((idioms_is_method(name) || slice_is(name, "length")) && args.count) {
        struct slice message = idioms_method_form(name, args);
        struct migrate_edit_list edits = parser_method_edits(self, start, name, args.count);
        PUSH(&self->free, ((struct slice_syntax_error_migrate_edit_list_bool_tuple){
                              name, {TEXT("syntax-method-form"), message, span}, edits, self->in_block}));
    }
    if (!parser_built(self, self->last, span, error))
        return false;
    *out = (struct expr){EXPR_CALL, .call = {name, args, span}};
    return true;
}

// The token `k` places past the current one, or the last token when there is none.
static const struct token_kind *arrow_kind(const struct parser *self, size_t k) {
    size_t i = self->pos + k;
    size_t last = self->tokens.count - 1;
    return &self->tokens.at[i < last ? i : last].kind;
}

static bool arrow_name(const struct parser *self, size_t k) {
    return arrow_kind(self, k)->kind == TOKEN_KIND_IDENT;
}

static bool arrow_punct(const struct parser *self, size_t k, struct slice p) {
    const struct token_kind *kind = arrow_kind(self, k);
    return kind->kind == TOKEN_KIND_PUNCT && slice_equal(kind->punct, p);
}

// expr.rs:771-789
bool parser_arrow_ahead(const struct parser *self) {
    if (arrow_name(self, 0))
        return arrow_punct(self, 1, TEXT("=>"));
    if (!arrow_punct(self, 0, TEXT("(")))
        return false;
    size_t k = 1;
    if (arrow_name(self, k)) {
        k++;
        while (arrow_punct(self, k, TEXT(",")) && arrow_name(self, k + 1))
            k += 2;
    }
    return arrow_punct(self, k, TEXT(")")) && arrow_punct(self, k + 1, TEXT("=>"));
}

// expr.rs:791-806
bool parser_arrow_params(struct parser *self, struct slice_syntax_span_pair_list *out,
                         struct syntax_error *error) {
    *out = (struct slice_syntax_span_pair_list){};
    struct syntax_span ignored;
    if (parser_eat_punct(self, TEXT("("))) {
        while (!parser_at_punct(self, TEXT(")"))) {
            struct slice_syntax_span_pair param;
            TRY(parser_ident(self, &param, error));
            PUSH(out, param);
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
        TRY(parser_expect_punct(self, TEXT(")"), &ignored, error));
    } else {
        struct slice_syntax_span_pair param;
        TRY(parser_ident(self, &param, error));
        PUSH(out, param);
    }
    return parser_expect_punct(self, TEXT("=>"), &ignored, error);
}

// expr.rs:809-834
bool parser_arrow(struct parser *self, struct expr *out, struct syntax_error *error) {
    size_t start = self->pos;
    struct syntax_span span = parser_peek(self)->span;
    struct slice_syntax_span_pair_list pairs = {};
    TRY(parser_arrow_params(self, &pairs, error));
    struct slice_list params = {};
    EACH (pair, pairs)
        PUSH(&params, pair->first);
    struct expr body;
    TRY(parser_expr(self, &body, error));
    // `x => text x.name`: a view node where a value goes.
    if (body.kind == EXPR_IDENT && !parser_at_punct(self, TEXT(",")) && !parser_at_punct(self, TEXT(")"))) {
        *error = (struct syntax_error){
            TEXT("syntax-callback-view"),
            TEXT("a callback returns one value, not a view node: repeat children with `for x in xs key=x.id` "
                 "under their parent"),
            expr_span(&body)};
        return false;
    }
    if (!parser_built(self, self->last, span, error))
        return false;
    struct expr arrow = {EXPR_ARROW, .arrow = {params, BOX(body), span}};
    parser_record_expression(self, start, &arrow);
    *out = arrow;
    return true;
}

// Moves the text built so far into the parts as one text part, and empties the builder.
static void template_flush_text(struct template_part_list *parts, struct builder *text) {
    if (!text->length)
        return;
    struct builder taken = TAKE(text);
    PUSH(parts, ((struct template_part){TEMPLATE_PART_TEXT, .text = built(&taken)}));
}

// expr.rs:836-946
bool parser_template(struct parser *self, struct slice raw, struct syntax_span span, struct expr *out,
                     struct syntax_error *error) {
    struct template_part_list parts = {};
    size_t deepest = 0;
    struct builder text = {};
    size_t pos = 0;
    size_t len = raw.length;
    // Text decodes the escapes a `"…"` string does; `\${` is literal text.
    while (pos < len) {
        size_t start_chunk = pos;
        while (pos < len && raw.at[pos] != '\\'
               && !(raw.at[pos] == '$' && pos + 1 < len && raw.at[pos + 1] == '{'))
            pos++;
        if (pos > start_chunk)
            put(&text, slice_range(raw, (uint32_t)start_chunk, (uint32_t)pos));
        if (pos >= len)
            break;
        if (raw.at[pos] == '\\') {
            struct scalar_size_pair decoded = {};
            struct slice message;
            if (!lexer_escape(slice_from(raw, (uint32_t)(pos + 1)), &decoded, &message)) {
                uint32_t col = span.col + 1 + (uint32_t)pos;
                *error = (struct syntax_error){TEXT("syntax-bad-escape"), message,
                                               syntax_span_at(span.line, col, col, span.source_id)};
                return false;
            }
            put_code_point(&text, decoded.first);
            pos += 1 + decoded.second;
            continue;
        }
        struct slice after = slice_from(raw, (uint32_t)(pos + 2));
        struct size_option close = lexer_template_expr_end(after);
        if (!close.some) {
            *error = (struct syntax_error){TEXT("syntax-unterminated-template-expr"),
                                           TEXT("`${` never closes`}`"), span};
            return false;
        }
        size_t end = close.value;
        template_flush_text(&parts, &text);
        struct slice inner = slice_to(after, (uint32_t)end);
        // Leading spaces in an expression fragment are not file indentation.
        uint32_t leading = 0;
        while (leading < inner.length && inner.at[leading] == ' ')
            leading++;
        inner = slice_from(inner, leading);
        // `raw` starts after the backtick. Keep byte offsets through Unicode
        // prefixes, repeated interpolations, and recursively nested templates.
        uint32_t col = span.col + 1 + (uint32_t)(len - after.length + leading);
        struct syntax_span origin = syntax_span_at(span.line, col, col, span.source_id);
        struct lexer_token_list_raw_token_list_lex_error_list_triple lexed =
            lexer_lexer_tokenize_with_raw(inner, origin);
        if (FIRST(lexed.third)) {
            *error = syntax_error_from_lex_error(*FIRST(lexed.third));
            return false;
        }
        // Templates fit on one line, so a comment consumes the rest of the fragment.
        const struct raw_token *comment = LAST(lexed.second);
        if (comment && comment->kind == RAW_KIND_COMMENT) {
            *error = (struct syntax_error){
                TEXT("syntax-template-expr"),
                TEXT("a line comment cannot appear inside `${…}`. Use `/` to divide or move `//` outside the "
                     "template"),
                syntax_span_at(span.line, col + comment->start, col + comment->end, span.source_id)};
            return false;
        }
        // A template fragment ends at its closing brace, not the next file
        // line. In particular, `${}` must report that brace's position.
        struct lexer_token_list tokens = lexed.first;
        LAST(tokens)->span =
            syntax_span_at(span.line, col + inner.length, col + inner.length, span.source_id);
        struct parser sub = parser_new(tokens);
        sub.depth = self->depth;
        sub.view_depth = self->view_depth;
        sub.in_block = self->in_block;
        size_t mark = self->expression_ranges.count;
        SWAP(&self->expression_ranges, &sub.expression_ranges);
        struct expr value;
        struct syntax_error value_error;
        bool parsed = parser_expr(&sub, &value, &value_error);
        SWAP(&self->expression_ranges, &sub.expression_ranges);
        if (!parsed) {
            self->expression_ranges.count = mark;
            *error = value_error;
            return false;
        }
        EXTEND(&self->free, sub.free);
        EXTEND(&self->retired, sub.retired);
        EXTEND(&self->edits, sub.edits);
        EXTEND(&self->methods, sub.methods);
        if (sub.last > deepest)
            deepest = sub.last;
        const struct token_kind *next = parser_peek_kind(&sub);
        if (next->kind != TOKEN_KIND_NEWLINE && next->kind != TOKEN_KIND_EOF) {
            self->expression_ranges.count = mark;
            return parser_err(&sub, TEXT("syntax-template-expr"), TEXT("unexpected token in `${…}`"), error);
        }
        uint32_t duplicate = 0;
        if (!name_spans_extend(&self->names, sub.names, &duplicate))
            UNREACHABLE("interpolations declare no source units");
        PUSH(&parts, ((struct template_part){TEMPLATE_PART_EXPR, .expr = value}));
        pos += 2 + end + 1;
    }
    template_flush_text(&parts, &text);
    if (!parser_built(self, deepest, span, error))
        return false;
    *out = (struct expr){EXPR_TEMPLATE, .template = {parts, span}};
    return true;
}

// expr.rs:951-963
struct syntax_error expr_expected_expression(const struct token_kind *kind, struct syntax_span span) {
    // `press={() => add()}`: a JSX handler.
    struct slice hint = TEXT("");
    if (kind->kind == TOKEN_KIND_PUNCT && slice_is(kind->punct, "{"))
        hint =
            TEXT("; Contract has no `{…}`: a handler names an action (`press=add`, `press=add(item)`) and a "
                 "value is written directly (`width=10`)");
    return (struct syntax_error){TEXT("syntax-expected-expression"),
                                 format("expected an expression, found {}{}", parser_describe(kind), hint),
                                 span};
}
