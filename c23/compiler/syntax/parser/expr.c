// contract/syntax/src/parser/expr.rs
#include "../syntax.h"

enum : uint32_t { MAX_NESTING = 64 };

bool parser_refuse_update_operator(const struct parser *self, struct syntax_error *error);

static bool parser_ternary_goes_on(const struct parser *self, struct slice mark, struct syntax_error *error);

// The operator a punctuation token spells, with its precedence.
static bool binary_operator(const struct token_kind *kind, enum bin_op *op, uint8_t *prec) {
    static const struct binary_operator {
        struct slice punct;
        enum bin_op op;
        uint8_t prec;
    } OPERATORS[] = {
        {TEXT("||"), BIN_OP_OR, 1}, {TEXT("&&"), BIN_OP_AND, 2}, {TEXT("=="), BIN_OP_EQ, 3},
        {TEXT("!="), BIN_OP_NE, 3}, {TEXT("<"), BIN_OP_LT, 4},   {TEXT("<="), BIN_OP_LE, 4},
        {TEXT(">"), BIN_OP_GT, 4},  {TEXT(">="), BIN_OP_GE, 4},  {TEXT("+"), BIN_OP_ADD, 5},
        {TEXT("-"), BIN_OP_SUB, 5}, {TEXT("*"), BIN_OP_MUL, 6},  {TEXT("/"), BIN_OP_DIV, 6},
        {TEXT("%"), BIN_OP_REM, 6},
    };
    if (kind->kind != TOKEN_KIND_PUNCT)
        return false;
    for (size_t i = 0; i < sizeof OPERATORS / sizeof OPERATORS[0]; i++) {
        if (slice_equal(kind->punct, OPERATORS[i].punct)) {
            *op = OPERATORS[i].op;
            *prec = OPERATORS[i].prec;
            return true;
        }
    }
    return false;
}

// expr.rs:19-43
void parser_record_expression(struct parser *self, size_t start, struct expr *expr) {
    // `.toggle(x)` without a cap desugars to a `let`, which takes no id,
    // as the one inside a capped toggle's `slice` takes none.
    if (expr->kind == EXPR_LET || expr->kind == EXPR_TYPED)
        return;
    struct syntax_span_syntax_span_pair range = {self->tokens.at[start].span,
                                                 self->tokens.at[self->pos - 1].span};
    struct u32_option id = expr_expression_id(expr);
    if (id.some)
        self->expression_ranges.at[id.value - 1] = range;
    else {
        PUSH(&self->expression_ranges, range);
        expr_mark_expression(expr, self->expression_ranges.count);
    }
}

// expr.rs:45-86
bool parser_state_literal(struct parser *self, struct expr *out, struct syntax_error *error) {
    size_t start = self->pos;
    struct syntax_span span = parser_peek(self)->span;
    TRY(parser_nest(self, error));
    const struct token_kind *kind = parser_peek_kind(self);
    struct syntax_span punct_span;
    struct expr value = {};
    if (kind->kind == TOKEN_KIND_NUMBER || (kind->kind == TOKEN_KIND_PUNCT && slice_is(kind->punct, "-"))) {
        double number;
        TRY(parser_step_number(self, TEXT("a literal number"), &number, error));
        value = (struct expr){EXPR_NUMBER, .number = {number, span}};
    } else if (kind->kind == TOKEN_KIND_IDENT && slice_is(kind->ident, "some")) {
        parser_next(self);
        TRY(parser_expect_punct(self, TEXT("("), &punct_span, error));
        struct expr inner = {};
        TRY(parser_state_literal(self, &inner, error));
        TRY(parser_expect_punct(self, TEXT(")"), &punct_span, error));
        value = (struct expr){EXPR_SOME, .some = {BOX(inner), span}};
    } else if (kind->kind == TOKEN_KIND_PUNCT && slice_is(kind->punct, "[")) {
        parser_next(self);
        struct expr_list items = {};
        while (!parser_at_punct(self, TEXT("]"))) {
            struct expr item = {};
            TRY(parser_state_literal(self, &item, error));
            PUSH(&items, item);
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
        TRY(parser_expect_punct(self, TEXT("]"), &punct_span, error));
        value = (struct expr){EXPR_LIST, .list = {items, span}};
    } else if (kind->kind == TOKEN_KIND_STR
               || (kind->kind == TOKEN_KIND_IDENT && slice_in(kind->ident, "true", "false", "none"))) {
        TRY(parser_primary(self, &value, error));
    } else {
        return parser_err(self, TEXT("syntax-expected-step"),
                          TEXT("expected a number, string, bool, none, some(literal) or list of literals"),
                          error);
    }
    self->depth--;
    parser_record_expression(self, start, &value);
    *out = value;
    return true;
}

// expr.rs:88-93
bool parser_expr(struct parser *self, struct expr *out, struct syntax_error *error) {
    TRY(parser_nest(self, error));
    bool ok = parser_ternary(self, out, error);
    self->depth--;
    return ok;
}

// expr.rs:97-109
bool parser_built(struct parser *self, size_t below, struct syntax_span span, struct syntax_error *error) {
    self->last = below + 1;
    if (self->last > MAX_TREE_DEPTH) {
        *error = (struct syntax_error){
            TEXT("syntax-expression-depth"),
            format("this expression is more than {} operations deep: split it into `derive`s",
                   MAX_TREE_DEPTH),
            span,
        };
        return false;
    }
    return true;
}

// expr.rs:111-121
bool parser_nest(struct parser *self, struct syntax_error *error) {
    self->depth++;
    if (self->depth > MAX_NESTING) {
        self->depth--;
        return parser_err(
            self, TEXT("syntax-expression-depth"),
            format("expressions nest more than {} deep here: name the inner ones with `derive`", MAX_NESTING),
            error);
    }
    return true;
}

// expr.rs:123-167
bool parser_ternary(struct parser *self, struct expr *out, struct syntax_error *error) {
    size_t start = self->pos;
    struct cst_mark_option m = parser_mark(self);
    struct expr cond = {};
    TRY(parser_binary(self, 0, &cond, error));
    // vNext: `x ?? d` nullish coalescing over `option<T>` (`LLP 1218.000` D2, `1223.000` D1).
    while (parser_eat_punct(self, TEXT("??"))) {
        size_t below = self->last;
        struct expr rhs = {};
        TRY(parser_binary(self, 0, &rhs, error));
        struct syntax_span span = expr_span(&cond);
        TRY(parser_built(self, below > self->last ? below : self->last, span, error));
        cond = parser_build_nullish_coalesce(self, cond, rhs, span);
        parser_record_expression(self, start, &cond);
    }
    if (parser_eat_punct(self, TEXT("?"))) {
        size_t below = self->last;
        TRY(parser_ternary_goes_on(self, TEXT("?"), error));
        struct expr a = {};
        TRY(parser_expr(self, &a, error));
        below = below > self->last ? below : self->last;
        // A ternary broken over lines outside brackets: the
        // next line starts with its `:`.
        const struct token_kind *next = nullptr;
        for (size_t i = self->pos; i < self->tokens.count; i++) {
            const struct token_kind *kind = &self->tokens.at[i].kind;
            if (kind->kind != TOKEN_KIND_NEWLINE && kind->kind != TOKEN_KIND_INDENT) {
                next = kind;
                break;
            }
        }
        const struct token_kind *peeked = parser_peek_kind(self);
        if ((peeked->kind == TOKEN_KIND_NEWLINE || peeked->kind == TOKEN_KIND_INDENT) && next
            && next->kind == TOKEN_KIND_PUNCT && slice_is(next->punct, ":")) {
            return parser_err(
                self, TEXT("syntax-expected"),
                TEXT("the ternary's `:` is on the next line, and a line ends an expression outside "
                     "brackets: wrap the whole ternary in parentheses, as in "
                     "`let label = (done\n      ? \"Done\"\n      : \"Open\")`"),
                error);
        }
        struct syntax_span colon;
        TRY(parser_expect_punct(self, TEXT(":"), &colon, error));
        TRY(parser_ternary_goes_on(self, TEXT(":"), error));
        struct expr b = {};
        TRY(parser_expr(self, &b, error));
        struct syntax_span span = expr_span(&cond);
        TRY(parser_built(self, below > self->last ? below : self->last, span, error));
        struct expr ternary = {EXPR_TERNARY, .ternary = {BOX(cond), BOX(a), BOX(b), span}};
        parser_record_expression(self, start, &ternary);
        parser_finish(self, m, SYNTAX_KIND_TERNARY_EXPR);
        *out = ternary;
        return true;
    }
    *out = cond;
    return true;
}

// expr.rs:170-182
// Refuse a line that ends at a ternary's `mark`.
static bool parser_ternary_goes_on(const struct parser *self, struct slice mark, struct syntax_error *error) {
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind != TOKEN_KIND_NEWLINE && kind->kind != TOKEN_KIND_EOF)
        return true;
    return parser_err(self, TEXT("syntax-expected-expression"),
                      format("the line ends after the ternary's `{}`, and a line ends an expression outside "
                             "brackets: wrap the whole ternary in parentheses, as in "
                             "`let label = (done\n      ? \"Done\"\n      : \"Open\")`",
                             mark),
                      error);
}

// expr.rs:184-278
bool parser_binary(struct parser *self, uint8_t min_prec, struct expr *out, struct syntax_error *error) {
    size_t start = self->pos;
    struct expr left = {};
    TRY(parser_unary(self, &left, error));
    size_t depth = self->last;
    for (;;) {
        if (3 >= min_prec && parser_at_ident(self, TEXT("is"))) {
            const struct token_kind *after = parser_peek2(self);
            if (after->kind == TOKEN_KIND_IDENT
                && slice_in(after->ident, "Ok", "Failed", "Pending", "Idle")) {
                struct expr_option is_expr = {};
                TRY(parser_try_outcome_is(self, left, &is_expr, error));
                if (!is_expr.some)
                    UNREACHABLE("a checked `is` outcome test was not parsed");
                struct syntax_span span = expr_span(&is_expr.value);
                TRY(parser_built(self, depth, span, error));
                depth = self->last;
                left = is_expr.value;
                parser_record_expression(self, start, &left);
                continue;
            }
        }
        const struct token_kind *peeked = parser_peek_kind(self);
        if (parser_at_punct(self, TEXT("/-"))) {
            // A braced match can omit the comma before the next case.
            const struct token_kind *after = parser_peek2(self);
            if (after->kind == TOKEN_KIND_IDENT && slice_is(after->ident, "case"))
                break;
            return parser_err(
                self, TEXT("syntax-slashdash-placement"),
                TEXT("`/-` disables a whole declaration, member, view node, or list item — not a "
                     "binary operand"),
                error);
        }
        if (peeked->kind == TOKEN_KIND_PUNCT && slice_in(peeked->punct, "===", "!==")) {
            bool strict_eq = slice_is(peeked->punct, "===");
            if (strict_eq && self->stop_before_strict_eq)
                break;
            if (3 < min_prec)
                break;
            struct slice loose = strict_eq ? TEXT("==") : TEXT("!=");
            return parser_err(
                self, TEXT("syntax-refused-idiom"),
                format("Contract has no `{}`: write `{}`, which compares lists and records by value",
                       peeked->punct, loose),
                error);
        }
        if (peeked->kind == TOKEN_KIND_IDENT) {
            if (slice_is(peeked->ident, "or") && 1 >= min_prec)
                return parser_err(self, TEXT("syntax-legacy-boolean-op"),
                                  TEXT("`or` was retired in Contract Slate v1: write `||`"), error);
            if (slice_is(peeked->ident, "and") && 2 >= min_prec)
                return parser_err(self, TEXT("syntax-legacy-boolean-op"),
                                  TEXT("`and` was retired in Contract Slate v1: write `&&`"), error);
        }
        enum bin_op op;
        uint8_t prec;
        if (!binary_operator(peeked, &op, &prec))
            break;
        if (prec < min_prec)
            break;
        if (op == BIN_OP_DIV && parser_at_slashdash(self))
            break;
        if (op == BIN_OP_REM && parser_at_percent_unit(self, &left))
            break;
        parser_next(self);
        struct expr right = {};
        TRY(parser_binary(self, prec + 1, &right, error));
        struct syntax_span span = expr_span(&left);
        TRY(parser_built(self, depth > self->last ? depth : self->last, span, error));
        depth = self->last;
        left = (struct expr){EXPR_BINARY, .binary = {op, BOX(left), BOX(right), span}};
        parser_record_expression(self, start, &left);
    }
    self->last = depth;
    *out = left;
    return true;
}

// expr.rs:280-325
bool parser_unary(struct parser *self, struct expr *out, struct syntax_error *error) {
    TRY(parser_refuse_update_operator(self, error));
    enum un_op op;
    if (parser_at_punct(self, TEXT("-")))
        op = UN_OP_NEG;
    else if (parser_at_punct(self, TEXT("!")))
        op = UN_OP_NOT;
    else if (parser_at_ident(self, TEXT("not")))
        return parser_err(self, TEXT("syntax-legacy-boolean-op"),
                          TEXT("`not` was retired in Contract Slate v1: write `!`"), error);
    else
        return parser_postfix(self, out, error);
    size_t start = self->pos;
    struct syntax_span span = parser_next(self).span;
    // Fold `-8px` / `-300ms` directly into a signed physical unit string (`LLP 1223.000` D1).
    if (op == UN_OP_NEG) {
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind == TOKEN_KIND_UNIT) {
            double number = kind->unit.value;
            struct slice unit = kind->unit.unit;
            struct syntax_span unit_span = parser_next(self).span;
            struct syntax_span full_span = span;
            full_span.end_col = unit_span.line == span.line ? unit_span.end_col : span.end_col;
            self->last = 1;
            struct expr str = {EXPR_STR,
                               .str = {format("{}{}", vnext_format_unit_number(-number), unit), full_span}};
            parser_record_expression(self, start, &str);
            *out = str;
            return true;
        }
    }
    TRY(parser_nest(self, error));
    struct expr operand = {};
    bool parsed = parser_unary(self, &operand, error);
    self->depth--;
    if (!parsed)
        return false;
    TRY(parser_built(self, self->last, span, error));
    struct expr unary = {EXPR_UNARY, .unary = {op, BOX(operand), span}};
    parser_record_expression(self, start, &unary);
    *out = unary;
    return true;
}
