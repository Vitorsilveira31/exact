// contract/syntax/src/parser/source_decl.rs
#include "../syntax.h"

static bool parser_source_line(struct parser *self, struct source_line *out, struct syntax_error *error);

// The item that the block of a `source` reads: one line, pushed onto the lines.
static bool parser_source_line_item(void *context, struct parser *self, struct syntax_error *error) {
    struct source_line line = {};
    TRY(parser_source_line(self, &line, error));
    struct source_line_list *lines = context;
    if (!self->disabled)
        PUSH(lines, line);
    return true;
}

// source_decl.rs:8-74
bool parser_source_decl(struct parser *self, struct source_decl *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("source"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct syntax_span open;
    TRY(parser_expect_punct(self, TEXT("("), &open, error));
    struct syntax_ast_param_list params = {};
    while (!parser_at_punct(self, TEXT(")"))) {
        struct slice_syntax_span_pair ident = {};
        TRY(parser_ident(self, &ident, error));
        EACH (first, params)
            if (slice_equal(first->name, ident.first))
                return parser_duplicate(TEXT("source parameter"), ident.first, ident.second, first->span,
                                        error);
        struct syntax_span colon;
        TRY(parser_expect_punct(self, TEXT(":"), &colon, error));
        struct type_expr ty = {};
        TRY(parser_type_expr(self, &ty, error));
        PUSH(&params, ((struct syntax_ast_param){ident.first, {true, ty}, ident.second}));
        if (!parser_eat_punct(self, TEXT(",")))
            break;
    }
    struct syntax_span close;
    TRY(parser_expect_punct(self, TEXT(")"), &close, error));
    enum source_profile profile = SOURCE_PROFILE_SHAPE;
    struct type_expr shape = {};
    if (parser_eat_punct(self, TEXT("->"))) {
        TRY(parser_type_expr(self, &shape, error));
    } else {
        struct syntax_span as;
        TRY(parser_expect_word(self, TEXT("as"), &as, error));
        if (parser_at_ident(self, TEXT("remote"))) {
            parser_next(self);
            struct syntax_span pspan = parser_peek(self)->span;
            const struct token_kind *kind = parser_peek_kind(self);
            if (kind->kind == TOKEN_KIND_IDENT && slice_is(kind->ident, "X3RS")) {
                parser_next(self);
                profile = SOURCE_PROFILE_REMOTE_X3RS;
                shape = (struct type_expr){TYPE_EXPR_NAMED, .named = {TEXT("string"), pspan}};
            } else if (kind->kind == TOKEN_KIND_IDENT) {
                return parser_err(
                    self, TEXT("syntax-remote-profile"),
                    format("`as remote {}` is not allowed: a remote source must declare `as remote X3RS` "
                           "(`X3WD` is sandboxed-only)",
                           kind->ident),
                    error);
            } else {
                return parser_err(self, TEXT("syntax-remote-profile"),
                                  TEXT("expected `X3RS` after `as remote`"), error);
            }
        } else {
            TRY(parser_expect_word(self, TEXT("shape"), &as, error));
            TRY(parser_type_expr(self, &shape, error));
        }
    }
    struct source_line_list lines = {};
    TRY(parser_required_block_or_brace(self, span, TEXT("source"), parser_source_line_item, &lines, error));
    *out = (struct source_decl){.name = name,
                                .params = params,
                                .profile = profile,
                                .shape = shape,
                                .lines = lines,
                                .streamed = false,
                                .span = span};
    return true;
}

// source_decl.rs:77-111
// One line: a key, then its words, retaining their authored kinds.
static bool parser_source_line(struct parser *self, struct source_line *out, struct syntax_error *error) {
    struct slice_syntax_span_pair ident = {};
    TRY(parser_ident(self, &ident, error));
    struct slice key = ident.first;
    struct syntax_span span = ident.second;
    struct source_word_list words = {};
    for (;;) {
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind == TOKEN_KIND_STR) {
            PUSH(&words, ((struct source_word){.kind = SOURCE_WORD_QUOTED, .quoted = kind->str}));
        } else if (kind->kind == TOKEN_KIND_IDENT) {
            PUSH(&words, ((struct source_word){.kind = SOURCE_WORD_BARE, .bare = kind->ident}));
        } else if (kind->kind == TOKEN_KIND_NUMBER) {
            struct slice spelling = parser_number_spelling(self, parser_peek(self)->span);
            PUSH(&words, ((struct source_word){.kind = SOURCE_WORD_NUMBER, .number = spelling}));
        } else if (kind->kind == TOKEN_KIND_PUNCT && slice_is(kind->punct, "-")
                   && slice_is(key, "max-pages")) {
            PUSH(&words, ((struct source_word){.kind = SOURCE_WORD_BARE, .bare = TEXT("-")}));
        } else if (kind->kind == TOKEN_KIND_NEWLINE || kind->kind == TOKEN_KIND_EOF
                   || kind->kind == TOKEN_KIND_DEDENT
                   || (kind->kind == TOKEN_KIND_PUNCT && slice_in(kind->punct, "}", ";"))) {
            break;
        } else {
            return parser_err(
                self, TEXT("syntax-source-line"),
                format("a `source`'s line is a key and its words in quotes (`url \"https://…\"`, "
                       "`header \"Accept\" \"text/csv\"`), found {}",
                       parser_describe(kind)),
                error);
        }
        parser_next(self);
    }
    if (parser_peek_kind(self)->kind != TOKEN_KIND_DEDENT)
        TRY(parser_item_end(self, error));
    *out = (struct source_line){key, words, span};
    return true;
}
