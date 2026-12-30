// contract/syntax/src/parser/theme.rs
#include "../syntax.h"

static bool parser_adjacent_theme_digits(const struct parser *self);
static bool theme_entry(void *context, struct parser *p, struct syntax_error *error);

// theme.rs:7-15
static bool parser_adjacent_theme_digits(const struct parser *self) {
    if (self->pos + 3 > self->tokens.count)
        return false;
    const struct lexer_token *name = &self->tokens.at[self->pos];
    const struct lexer_token *minus = name + 1;
    const struct lexer_token *digits = name + 2;
    return digits->kind.kind == TOKEN_KIND_NUMBER && name->span.line == digits->span.line
           && name->span.end_col == minus->span.col && minus->span.end_col == digits->span.col;
}

// theme.rs:21-54: one `name="colour"` line, pushed onto the entries.
static bool theme_entry(void *context, struct parser *p, struct syntax_error *error) {
    struct ast_attr_list *entries = context;
    const struct token_kind *kind = parser_peek_kind(p);
    const struct token_kind *next = parser_peek2(p);
    struct slice name = {};
    struct syntax_span at;
    if (kind->kind == TOKEN_KIND_IDENT && next->kind == TOKEN_KIND_PUNCT && slice_is(next->punct, "=")) {
        name = kind->ident;
        at = parser_next(p).span;
    } else if (kind->kind == TOKEN_KIND_IDENT && next->kind == TOKEN_KIND_PUNCT && slice_is(next->punct, "-")
               && parser_adjacent_theme_digits(p)) {
        struct slice digits = parser_number_spelling(p, p->tokens.at[p->pos + 2].span);
        return parser_err(
            p, TEXT("syntax-theme-entry"),
            format("In `{}-{}`, the hyphen reads as subtraction. A hyphen in an inline theme name must "
                   "precede a letter. Try `{}{}`.",
                   kind->ident, digits, kind->ident, digits),
            error);
    } else {
        return parser_err(p, TEXT("syntax-theme-entry"),
                          format("a theme line is `name=\"colour\"`: `brand=\"#c8102e\"`, "
                                 "`card=\"secondary-grouped-background\"`; found {}",
                                 parser_describe(kind)),
                          error);
    }
    parser_next(p);
    struct expr value;
    TRY(parser_expr(p, &value, error));
    if (value.kind != EXPR_STR) {
        *error = (struct syntax_error){
            TEXT("syntax-theme-entry"),
            format("`{}` in `theme` is a string literal, a colour as a row writes one: "
                   "`{}=\"light-dark(#d0e2f7, #27394f)\"`",
                   name, name),
            expr_span(&value),
        };
        return false;
    }
    TRY(parser_newline(p, error));
    struct ast_attr attr = {name, value, at, true};
    PUSH(entries, attr);
    return true;
}

// theme.rs:18-65
bool parser_theme(struct parser *self, struct ast_file *file, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("theme"), &span, error));
    TRY(parser_eat_block_colon_newline(self, error));
    struct ast_attr_list entries = {};
    TRY(parser_required_block(self, span, TEXT("theme"), theme_entry, &entries, error));
    for (uint32_t i = 0; i < entries.count; i++)
        for (uint32_t j = 0; j < i; j++)
            if (slice_equal(entries.at[j].name, entries.at[i].name))
                return parser_duplicate(TEXT("theme entry"), entries.at[i].name, entries.at[i].span,
                                        entries.at[j].span, error);
    if (file->theme.some)
        return parser_duplicate(TEXT("theme"), TEXT("theme"), span, file->theme.value.span, error);
    file->theme = (struct theme_decl_option){true, {entries, span}};
    return true;
}
