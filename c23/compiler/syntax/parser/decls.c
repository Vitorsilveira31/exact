// contract/syntax/src/parser/decls.rs
#include "../syntax.h"

static struct type_expr decls_named_type(struct slice name, struct syntax_span span) {
    return (struct type_expr){TYPE_EXPR_NAMED, .named = {name, span}};
}

// The shape of `as remote X3RS`, read after `remote`.
static bool decls_remote_shape(struct parser *self, struct type_expr *out, struct syntax_error *error) {
    const struct token_kind *kind = parser_peek_kind(self);
    struct syntax_span pspan = parser_peek(self)->span;
    if (kind->kind != TOKEN_KIND_IDENT)
        return parser_err(self, TEXT("syntax-remote-profile"), TEXT("expected `X3RS` after `as remote`"),
                          error);
    if (!slice_is(kind->ident, "X3RS"))
        return parser_err(
            self, TEXT("syntax-remote-profile"),
            format("`as remote {}` is not allowed: a remote resource must declare `as remote X3RS`",
                   kind->ident),
            error);
    parser_bump(self);
    *out = decls_named_type(TEXT("string"), pspan);
    return true;
}

// The shape after `as`: `remote X3RS`, or `shape T`.
static bool decls_shape_after_as(struct parser *self, struct type_expr *out, struct syntax_error *error) {
    if (parser_at_ident(self, TEXT("remote"))) {
        parser_bump(self);
        return decls_remote_shape(self, out, error);
    }
    struct syntax_span skipped;
    TRY(parser_expect_word(self, TEXT("shape"), &skipped, error));
    return parser_type_expr(self, out, error);
}

// A clause of a resource. A paginated resource may continue its clauses on deeper lines.
static bool decls_clause(struct parser *self, struct slice word, bool paginated, bool *continued) {
    return paginated ? parser_clause_ahead(self, word, continued) : parser_at_ident(self, word);
}

// decls.rs:12-161
bool parser_mutation(struct parser *self, struct ast_action_list *actions, struct mutation_decl *out,
                     struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("mutation"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct type_expr shape = {TYPE_EXPR_INFER, .infer = span};
    if (parser_at_ident(self, TEXT("as"))) {
        parser_bump(self);
        TRY(decls_shape_after_as(self, &shape, error));
    }
    bool continued = false;
    // @ref LLP 1092 D1, LLP 1161.000 D1 — keywords only here: every
    // send of the mutation waits for the one before it, or none waits.
    enum ast_mutation_mode mode = AST_MUTATION_MODE_NEWEST;
    if (parser_clause_ahead(self, TEXT("queue"), &continued))
        mode = AST_MUTATION_MODE_QUEUE;
    else if (parser_clause_ahead(self, TEXT("parallel"), &continued))
        mode = AST_MUTATION_MODE_PARALLEL;
    if (mode != AST_MUTATION_MODE_NEWEST)
        parser_bump(self);
    struct slice_syntax_span_pair_list refreshes = {};
    if (parser_clause_ahead(self, TEXT("refreshes"), &continued)) {
        parser_bump(self);
        for (;;) {
            struct slice_syntax_span_pair ident;
            TRY(parser_ident(self, &ident, error));
            PUSH(&refreshes, ident);
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
    }
    if (refreshes.count) {
        const struct token_kind *next = parser_peek_kind(self);
        if (next->kind == TOKEN_KIND_IDENT
            && !slice_in(next->ident, "queue", "parallel", "refreshes", "then", "on"))
            return parser_err(self, TEXT("syntax-expected-newline"),
                              TEXT("separate refreshed resources with commas: `refreshes board, feed`"),
                              error);
    }
    struct slice_syntax_span_pair_option then = {};
    if (parser_clause_ahead(self, TEXT("then"), &continued)) {
        struct syntax_span then_span = parser_bump(self);
        struct slice then_name;
        TRY(parser_named_ident(self, then_span, &then_name, error));
        then = (struct slice_syntax_span_pair_option){true, {then_name, then_span}};
    }
    if (parser_at_ident(self, TEXT("else")))
        return parser_err(
            self, TEXT("syntax-expected-newline"),
            TEXT("mutations do not take an `else` fallback: only `resource` declares `else <placeholder>`; "
                 "check `pending(m)` or `failure(m)` in the view instead"),
            error);
    // A clause out of order (such as `refreshes cards queue`), or both modes.
    static const struct slice OUT_OF_PLACE[] = {TEXT("queue"), TEXT("parallel"), TEXT("refreshes"),
                                                TEXT("then")};
    for (size_t i = 0; i < sizeof OUT_OF_PLACE / sizeof OUT_OF_PLACE[0]; i++) {
        if (parser_at_ident(self, OUT_OF_PLACE[i]))
            return parser_err(
                self, TEXT("syntax-expected-newline"),
                format("`{}` is out of place: a mutation's clauses go `as shape T`, then "
                       "`queue` or `parallel`, then `refreshes a, b`, then `then action`, each at most once",
                       OUT_OF_PLACE[i]),
                error);
    }
    struct slice_syntax_span_pair_option failed = {};
    if (parser_clause_ahead(self, TEXT("on"), &continued)) {
        struct syntax_span at = parser_bump(self);
        struct syntax_span skipped;
        TRY(parser_expect_word(self, TEXT("failed"), &skipped, error));
        TRY(parser_expect_punct(self, TEXT("("), &skipped, error));
        struct slice_syntax_span_pair binding;
        TRY(parser_ident(self, &binding, error));
        struct slice param = binding.first;
        struct syntax_span binder = binding.second;
        struct syntax_ast_param_list params = {};
        struct syntax_ast_param failure = {param, {true, decls_named_type(TEXT("Failure"), binder)}, binder};
        PUSH(&params, failure);
        if (parser_eat_punct(self, TEXT(","))) {
            struct slice_syntax_span_pair second;
            TRY(parser_ident(self, &second, error));
            if (slice_equal(second.first, params.at[0].name))
                return parser_duplicate(TEXT("action parameter"), second.first, second.second, binder, error);
            struct syntax_ast_param extra = {second.first, {}, second.second};
            PUSH(&params, extra);
        }
        TRY(parser_expect_punct(self, TEXT(")"), &skipped, error));
        struct requires_clause_list_stmt_list_pair body;
        TRY(parser_action_body(self, at, &body, error));
        struct slice handler = format("@failed:{}", name);
        struct ast_action action = {
            .name = handler,
            .params = params,
            .requires = body.first,
            .body = body.second,
            .span = at,
        };
        PUSH(actions, action);
        failed = (struct slice_syntax_span_pair_option){true, {handler, at}};
    } else {
        TRY(parser_newline(self, error));
    }
    if (continued) {
        enum token_kind_kind kind = parser_peek_kind(self)->kind;
        if (kind != TOKEN_KIND_DEDENT && kind != TOKEN_KIND_EOF)
            return parser_err(
                self, TEXT("syntax-expected"),
                format("a mutation's continued lines hold `queue` or `parallel`, `refreshes …`, "
                       "`then …` and `on failed(e)`, in that order; found {}",
                       parser_describe(parser_peek_kind(self))),
                error);
        if (kind == TOKEN_KIND_DEDENT)
            parser_bump(self);
    }
    *out = (struct mutation_decl){
        .name = name,
        .shape = shape,
        .mode = mode,
        .refreshes = refreshes,
        .then = then,
        .failed = failed,
        .span = span,
    };
    return true;
}

// decls.rs:163-365
bool parser_resource(struct parser *self, struct resource_decl *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("resource"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct syntax_span skipped;
    TRY(parser_expect_punct(self, TEXT("="), &skipped, error));
    struct slice source;
    TRY(parser_parse_source_target(self, span, &source, error));
    TRY(parser_expect_punct(self, TEXT("("), &skipped, error));
    struct expr_list args = {};
    TRY(parser_call_args(self, &args, error));
    struct resource_each_option each = {};
    if (parser_at_ident(self, TEXT("for"))) {
        struct syntax_span at = parser_bump(self);
        struct slice item;
        TRY(parser_named_ident(self, at, &item, error));
        TRY(parser_expect_word(self, TEXT("in"), &skipped, error));
        struct expr list;
        TRY(parser_expr(self, &list, error));
        struct expr_option key = {};
        if (parser_at_ident(self, TEXT("key"))) {
            parser_bump(self);
            TRY(parser_expect_punct(self, TEXT("="), &skipped, error));
            struct expr key_value;
            TRY(parser_expr(self, &key_value, error));
            key = (struct expr_option){true, key_value};
        }
        if (parser_at_ident(self, TEXT("with")))
            return parser_err(
                self, TEXT("syntax-resource-for-with"),
                TEXT("a resource over a list takes no `with`: write the context among the call's arguments"),
                error);
        each = (struct resource_each_option){true, {item, list, key, at}};
    }
    // @ref LLP 1027.005 D1/D6 — context remains ordinary source arguments.
    struct size_option identity = {};
    if (parser_at_ident(self, TEXT("with"))) {
        parser_bump(self);
        identity = (struct size_option){true, args.count};
        for (;;) {
            struct expr context;
            TRY(parser_expr(self, &context, error));
            PUSH(&args, context);
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
    }
    bool continued = false;
    struct resource_pages_option pages = {};
    if (parser_clause_ahead(self, TEXT("pages"), &continued)) {
        if (each.some)
            return parser_pages_for_error(self, error);
        if (identity.some)
            return parser_err(
                self, TEXT("syntax-resource-pages-with"),
                TEXT("remove `with` from a paginated resource. Put query inputs in the source call"), error);
        struct resource_pages paged;
        TRY(parser_resource_pages(self, &continued, &paged, error));
        pages = (struct resource_pages_option){true, paged};
    }
    // @ref LLP 1161.002 D1 — asked only while the condition holds.
    struct expr_option gate = {};
    if (decls_clause(self, TEXT("when"), pages.some, &continued)) {
        if (each.some)
            return parser_err(self, TEXT("syntax-resource-for-when"),
                              TEXT("a resource over a list takes no `when`: its list already leaves out what "
                                   "it should not ask"),
                              error);
        parser_bump(self);
        struct expr condition;
        TRY(parser_expr(self, &condition, error));
        gate = (struct expr_option){true, condition};
    }
    struct type_expr shape = {TYPE_EXPR_INFER, .infer = span};
    if (decls_clause(self, TEXT("as"), pages.some, &continued)) {
        parser_bump(self);
        TRY(decls_shape_after_as(self, &shape, error));
    }
    // @ref LLP 1048.003 D6 — what shows until the source answers.
    struct placeholder_option placeholder = {};
    if (decls_clause(self, TEXT("else"), pages.some, &continued)) {
        if (pages.some)
            return parser_err(
                self, TEXT("syntax-resource-pages-else"),
                TEXT("remove `else` from a paginated resource. Its unloaded value is an empty list"), error);
        if (each.some)
            return parser_err(self, TEXT("syntax-resource-for-else"),
                              TEXT("a resource over a list takes no `else`: each element shows its shape's "
                                   "zero until its answer"),
                              error);
        parser_bump(self);
        struct syntax_span at = parser_peek(self)->span;
        // `else []`, `else ""`: a value, where a call goes.
        if (parser_peek_kind(self)->kind != TOKEN_KIND_IDENT)
            return parser_err(
                self, TEXT("syntax-placeholder-call"),
                TEXT("a resource's `else` is a call: `else empty()` is its shape's zero (`[]` for a list, "
                     "`\"\"` for text), with `field=constant` overrides for a record, or `else "
                     "source(values…)`"),
                error);
        struct slice placeholder_source;
        TRY(parser_source_ident(self, at, &placeholder_source, error));
        TRY(parser_expect_punct(self, TEXT("("), &skipped, error));
        struct expr_list placeholder_args = {};
        TRY(parser_call_args(self, &placeholder_args, error));
        placeholder = (struct placeholder_option){true, {placeholder_source, placeholder_args, at}};
    }
    // @ref LLP 1156.005 D4 — an answer the device's store never keeps.
    bool transient = decls_clause(self, TEXT("transient"), pages.some, &continued);
    if (transient)
        parser_bump(self);
    bool keep = decls_clause(self, TEXT("keep"), pages.some, &continued);
    if (keep)
        TRY(parser_resource_keep(self, pages.some, error));
    if (!gate.some && decls_clause(self, TEXT("when"), pages.some, &continued)) {
        if (each.some)
            return parser_err(self, TEXT("syntax-resource-for-when"),
                              TEXT("a resource over a list takes no `when`: its list already leaves out what "
                                   "it should not ask"),
                              error);
        parser_bump(self);
        struct expr condition;
        TRY(parser_expr(self, &condition, error));
        gate = (struct expr_option){true, condition};
        if (!keep && decls_clause(self, TEXT("keep"), pages.some, &continued)) {
            TRY(parser_resource_keep(self, pages.some, error));
            keep = true;
        }
    }
    if (pages.some && parser_clause_ahead(self, TEXT("for"), &continued))
        return parser_pages_for_error(self, error);
    TRY(parser_newline(self, error));
    if (continued) {
        if (parser_peek_kind(self)->kind != TOKEN_KIND_DEDENT)
            return parser_err(self, TEXT("syntax-expected"),
                              TEXT("expected the end of the resource declaration. Place each clause once in "
                                   "declaration order"),
                              error);
        parser_bump(self);
    }
    *out = (struct resource_decl){
        .name = name,
        .source = source,
        .args = args,
        .identity = identity,
        .shape = shape,
        .placeholder = placeholder,
        .each = each,
        .pages = pages,
        .transient = transient,
        .keep = keep,
        .gate = gate,
        .tests_idle = false,
        .span = span,
    };
    return true;
}
