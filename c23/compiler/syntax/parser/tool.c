// contract/syntax/src/parser/tool.rs
#include "../syntax.h"

static const struct slice CLAUSE_WORDS[] = {TEXT("returns"), TEXT("fails"), TEXT("available")};

// tool.rs:60-69: one clause, `returns EXPR`, `fails when EXPR` or `available when EXPR`; `out` is none when absent.
static bool tool_clause(struct parser *p, struct slice word, bool when, bool *continued,
                        struct expr_option *out, struct syntax_error *error) {
    *out = (struct expr_option){};
    if (!parser_clause_ahead(p, word, continued))
        return true;
    parser_next(p);
    if (when) {
        struct syntax_span when_span;
        TRY(parser_expect_word(p, TEXT("when"), &when_span, error));
    }
    struct expr value;
    TRY(parser_expr(p, &value, error));
    *out = (struct expr_option){true, value};
    return true;
}

// tool.rs:9-126
bool parser_tool(struct parser *self, struct ast_component *c, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("tool"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    const struct token_kind *kind = parser_peek_kind(self);
    enum consequence consequence;
    if (kind->kind == TOKEN_KIND_IDENT && slice_is(kind->ident, "reads"))
        consequence = CONSEQUENCE_READS;
    else if (kind->kind == TOKEN_KIND_IDENT && slice_is(kind->ident, "writes"))
        consequence = CONSEQUENCE_WRITES;
    else if (kind->kind == TOKEN_KIND_IDENT && slice_is(kind->ident, "destroys"))
        consequence = CONSEQUENCE_DESTROYS;
    else
        return parser_err(
            self, TEXT("syntax-tool-consequence"),
            format("a tool says what it does, `reads`, `writes` or `destroys`, after its name; found {}",
                   parser_describe(kind)),
            error);
    parser_next(self);
    bool additive = false, idempotent = false, closed = false;
    for (;;) {
        const struct token_kind *k = parser_peek_kind(self);
        bool *flag = nullptr;
        if (k->kind == TOKEN_KIND_IDENT && slice_is(k->ident, "additive"))
            flag = &additive;
        else if (k->kind == TOKEN_KIND_IDENT && slice_is(k->ident, "idempotent"))
            flag = &idempotent;
        else if (k->kind == TOKEN_KIND_IDENT && slice_is(k->ident, "closed"))
            flag = &closed;
        else
            break;
        if (*flag)
            return parser_err(self, TEXT("syntax-tool-modifier"), format("`{}` is written twice", k->ident),
                              error);
        *flag = true;
        parser_next(self);
    }
    if (additive && consequence != CONSEQUENCE_WRITES)
        return parser_err(self, TEXT("syntax-tool-modifier"),
                          TEXT("`additive` says how a tool writes: it follows `writes`"), error);
    const struct token_kind *description_kind = parser_peek_kind(self);
    if (description_kind->kind != TOKEN_KIND_STR)
        return parser_err(self, TEXT("syntax-tool-description"),
                          format("a tool's description is a string a caller reads, like `tool {} {} \"What "
                                 "it does.\" = action`",
                                 name, consequence_word(consequence)),
                          error);
    struct slice description = description_kind->str;
    parser_next(self);
    struct syntax_span eq_span;
    TRY(parser_expect_punct(self, TEXT("="), &eq_span, error));
    struct slice_syntax_span_pair action;
    TRY(parser_ident(self, &action, error));
    bool continued = false;
    struct expr_option returns, fails, available;
    TRY(tool_clause(self, TEXT("returns"), false, &continued, &returns, error));
    TRY(tool_clause(self, TEXT("fails"), true, &continued, &fails, error));
    TRY(tool_clause(self, TEXT("available"), true, &continued, &available, error));
    for (uint32_t i = 0; i < 3; i++)
        if (parser_at_ident(self, CLAUSE_WORDS[i]))
            return parser_err(
                self, TEXT("syntax-expected-newline"),
                format("`{}` is out of place: a tool's clauses go `returns …`, then `fails when …`, "
                       "then `available when …`, each at most once",
                       CLAUSE_WORDS[i]),
                error);
    TRY(parser_newline(self, error));
    if (continued) {
        const struct token_kind *k = parser_peek_kind(self);
        if (k->kind != TOKEN_KIND_DEDENT && k->kind != TOKEN_KIND_EOF)
            return parser_err(self, TEXT("syntax-expected"),
                              format("a tool's continued lines hold `returns …`, `fails when …` and "
                                     "`available when …`, in that order; found {}",
                                     parser_describe(k)),
                              error);
        if (k->kind == TOKEN_KIND_DEDENT)
            parser_next(self);
    }
    const struct expr_option *clauses[] = {&returns, &fails, &available};
    for (uint32_t i = 0; i < 3; i++) {
        if (clauses[i]->some) {
            struct ast_binding binding = {tool_derive(name, CLAUSE_WORDS[i]), expr_clone(&clauses[i]->value),
                                          span};
            PUSH(&c->derives, binding);
        }
    }
    struct tool tool_value = {
        .name = name,
        .consequence = consequence,
        .additive = additive,
        .idempotent = idempotent,
        .closed = closed,
        .description = description,
        .action = action,
        .returns = returns,
        .fails = fails,
        .available = available,
        .span = span,
    };
    PUSH(&c->tools, tool_value);
    return true;
}
