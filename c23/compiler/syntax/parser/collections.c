// contract/syntax/src/parser/collections.rs
#include "../syntax.h"

static const struct slice_option_bool_pair ORDER_DIRECTIONS_1[] = {
    {{}, false}, {{true, TEXT("asc")}, false}, {{true, TEXT("desc")}, true}};
const struct slice_option_bool_pair_list ORDER_DIRECTIONS = {(void *)ORDER_DIRECTIONS_1, 3, 0};

static struct slice_slice_option_pair_option parser_collection_keys(const struct parser *self,
                                                                    struct slice name, bool origin);
static bool parser_write_continuation_error(const struct parser *self, struct syntax_error *error);

// The additional forms are admitted by their rows' words (`CollectionForm`); `,` separates two key
// fields inside a composite key's parentheses.
// collections.rs:10-10
const struct slice TUPLE = TEXT("(");

static bool token_word(const struct lexer_token *token, struct slice word) {
    return token->kind.kind == TOKEN_KIND_IDENT && slice_equal(token->kind.ident, word);
}

static bool token_punct(const struct token_kind *kind, struct slice punct) {
    return kind->kind == TOKEN_KIND_PUNCT && slice_equal(kind->punct, punct);
}

static struct expr implicit_member(struct slice item, struct syntax_span span, struct slice field,
                                   struct syntax_span at) {
    return (struct expr){EXPR_MEMBER,
                         .member = {BOX((struct expr){EXPR_IDENT, .ident = {item, span}}), field, at}};
}

// collections.rs:16-40
struct expr_option parser_implicit_collection_key(struct parser *self, const struct expr *list,
                                                  struct slice item, struct syntax_span span) {
    if (list->kind != EXPR_IDENT)
        return (struct expr_option){};
    struct slice name = list->ident.name;
    struct syntax_span at = list->ident.span;
    struct slice_slice_option_pair_option keys = parser_collection_keys(self, name, false);
    if (!keys.some)
        return (struct expr_option){};
    if (!self->names.collections)
        self->names.collections = NEW(struct collection_syntax);
    PUSH(&self->names.collections->reads, at);
    struct syntax_span tok = syntax_span_token(at);
    struct expr key = implicit_member(item, span, keys.value.first, tok);
    if (!keys.value.second.some)
        return (struct expr_option){true, key};
    struct expr second = implicit_member(item, span, keys.value.second.value, tok);
    struct expr_list fields = LIST_OF(struct expr_list, key, second);
    return (struct expr_option){true, {EXPR_CALL, .call = {COMPOSITE_KEY, fields, tok}}};
}

// collections.rs:42-49
bool parser_at_write(const struct parser *self) {
    if (!parser_at_ident(self, TEXT("write")))
        return false;
    const struct token_kind *next = parser_peek2(self);
    if (next->kind != TOKEN_KIND_IDENT || names_is_reserved(next->ident))
        return false;
    if (self->pos + 2 >= self->tokens.count)
        return false;
    const struct token_kind *third = &self->tokens.at[self->pos + 2].kind;
    return token_punct(third, TEXT(".")) || token_punct(third, TEXT("="));
}

// collections.rs:51-115
static struct slice_slice_option_pair_option parser_collection_keys(const struct parser *self,
                                                                    struct slice name, bool origin) {
    if (self->names.collections) {
        EACH (decl, self->names.collections->declarations) {
            if (!slice_equal(decl->name, name))
                continue;
            if (origin && decl->served.some)
                return (struct slice_slice_option_pair_option){};
            return (struct slice_slice_option_pair_option){
                true, {decl->key, {decl->second_key.some, decl->second_key.value.first}}};
        }
    }
    // The declaration can follow the view that reads it.
    const struct lexer_token *tokens = self->tokens.at + self->pos;
    size_t count = self->tokens.count - self->pos;
    for (size_t i = 0; i + 7 <= count; i++) {
        const struct lexer_token *word = &tokens[i], *target = &tokens[i + 1], *colon = &tokens[i + 2];
        const struct lexer_token *shape = &tokens[i + 3];
        if (word->span.col != 1 || !token_word(word, TEXT("collection")) || !token_word(target, name)
            || !token_punct(&colon->kind, TEXT(":")) || shape->kind.kind != TOKEN_KIND_IDENT)
            continue;
        bool implicit;
        size_t skip;
        if (token_punct(&tokens[i + 4].kind, TEXT(":")) && tokens[i + 5].kind.kind == TOKEN_KIND_NEWLINE
            && tokens[i + 6].kind.kind == TOKEN_KIND_INDENT) {
            implicit = true;
            skip = 3;
        } else if (tokens[i + 4].kind.kind == TOKEN_KIND_NEWLINE
                   && tokens[i + 5].kind.kind == TOKEN_KIND_INDENT) {
            implicit = true;
            skip = 2;
        } else {
            implicit = false;
            skip = 0;
        }
        size_t at = i + 4 + skip;
        if (count - at < 3)
            return (struct slice_slice_option_pair_option){};
        const struct lexer_token *key = &tokens[at], *field = &tokens[at + 1], *authority = &tokens[at + 2];
        if (!token_word(key, TEXT("key")))
            continue;
        if (field->kind.kind == TOKEN_KIND_IDENT) {
            if (origin && !implicit && !token_word(authority, TEXT("origin")))
                return (struct slice_slice_option_pair_option){};
            return (struct slice_slice_option_pair_option){true, {field->kind.ident, {}}};
        }
        if (!origin && token_punct(&field->kind, TUPLE)) {
            if (i + 10 > count)
                return (struct slice_slice_option_pair_option){};
            const struct lexer_token *a = &tokens[i + 6], *comma = &tokens[i + 7];
            const struct lexer_token *b = &tokens[i + 8], *close = &tokens[i + 9];
            if (a->kind.kind == TOKEN_KIND_IDENT && b->kind.kind == TOKEN_KIND_IDENT
                && token_punct(&comma->kind, COLLECTIONS_PAIR) && token_punct(&close->kind, TEXT(")")))
                return (struct slice_slice_option_pair_option){true, {a->kind.ident, {true, b->kind.ident}}};
        }
    }
    return (struct slice_slice_option_pair_option){};
}

// Refine an ordinary expression refusal when its receiver names a local collection.
// collections.rs:118-145
struct syntax_error parser_view_write_error(const struct parser *self, struct syntax_error error,
                                            struct slice_syntax_span_pair_option element, size_t start,
                                            bool first) {
    if (!element.some || !slice_is(element.value.first, "write"))
        return error;
    struct syntax_span span = element.value.second;
    if (!first || !slice_is(error.id, "syntax-method-call"))
        return error;
    if (start > self->pos || self->pos - start != 3)
        return error;
    const struct lexer_token *target = &self->tokens.at[start], *dot = &self->tokens.at[start + 1];
    const struct lexer_token *operation = &self->tokens.at[start + 2];
    if (token_punct(&dot->kind, TEXT(".")) && operation->kind.kind == TOKEN_KIND_IDENT
        && collections_point_operation(operation->kind.ident).some && target->kind.kind == TOKEN_KIND_IDENT
        && parser_collection_keys(self, target->kind.ident, true).some)
        return (struct syntax_error){TEXT("syntax-write-outside-action"),
                                     TEXT("put the collection write inside an action"), span};
    return error;
}

// collections.rs:147-197
bool parser_collection_write(struct parser *self, struct syntax_span action, struct stmt *out,
                             struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("write"), &span, error));
    struct slice_syntax_span_pair first;
    TRY(parser_ident(self, &first, error));
    struct slice_syntax_span_pair_option result = {};
    struct slice_syntax_span_pair target = first;
    if (parser_eat_punct(self, TEXT("="))) {
        result = (struct slice_syntax_span_pair_option){true, first};
        TRY(parser_ident(self, &target, error));
    }
    struct syntax_span dot;
    TRY(parser_expect_punct(self, TEXT("."), &dot, error));
    const struct token_kind *kind = parser_peek_kind(self);
    struct collection_op_option op = {};
    if (kind->kind == TOKEN_KIND_IDENT)
        op = collections_point_operation(kind->ident);
    if (!op.some)
        return parser_err(self, TEXT("syntax-collection-operation"),
                          TEXT("use `add`, `put`, `set` or `remove`"), error);
    struct slice_syntax_span_pair operation;
    TRY(parser_ident(self, &operation, error));
    struct syntax_span open;
    TRY(parser_expect_punct(self, TEXT("("), &open, error));
    struct expr_list args = {};
    TRY(parser_call_args(self, &args, error));
    if (parser_at_ident(self, TEXT("then")) || parser_at_ident(self, TEXT("else")))
        return parser_write_continuation_error(self, error);
    TRY(parser_newline(self, error));
    const struct token_kind *next = parser_peek_kind(self);
    if (next->kind == TOKEN_KIND_INDENT) {
        const struct token_kind *after = parser_peek2(self);
        if (after->kind == TOKEN_KIND_IDENT
            && (slice_is(after->ident, "then") || slice_is(after->ident, "else"))) {
            (void)parser_next(self);
            return parser_write_continuation_error(self, error);
        }
    }
    parser_record_extent(self, span);
    struct slice name = format("{}.{}", target.first, operation.first);
    if (!self->names.collections)
        self->names.collections = NEW(struct collection_syntax);
    syntax_span_collection_write_map_put(&self->names.collections->writes, span,
                                         (struct collection_write){
                                             .action = action,
                                             .target = target.first,
                                             .target_span = target.second,
                                             .op = op.value,
                                             .op_span = operation.second,
                                             .result = result,
                                         });
    // Reuse the call-shaped argument tree so expansion can substitute arguments.
    *out = (struct stmt){.kind = STMT_COMMAND, .command = {name, args, span}};
    return true;
}

// collections.rs:199-204
static bool parser_write_continuation_error(const struct parser *self, struct syntax_error *error) {
    return parser_err(self, TEXT("syntax-write-continuation"),
                      TEXT("read a named write's status with `pending(result)` or `failed(result)` after "
                           "`write result = …`"),
                      error);
}
