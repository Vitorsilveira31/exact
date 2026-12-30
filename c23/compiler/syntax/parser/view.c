// contract/syntax/src/parser/view.rs
#include "../syntax.h"

static bool parser_required_view(struct parser *self, struct syntax_span span, struct slice construct,
                                 struct ast_node_list *out, struct syntax_error *error);
static void parser_finish_node_if(struct parser *self,
                                  struct syntax_span_expr_ast_node_list_triple_list earlier,
                                  struct syntax_span_expr_ast_node_list_triple branch,
                                  struct ast_node_list otherwise, struct ast_node_list *out);
static bool parser_node_if_head(struct parser *self, struct expr *out, struct syntax_error *error);
static bool parser_node_if_else(struct parser *self, struct syntax_span span, struct ast_node_list *out,
                                struct syntax_error *error);

// The kind of the token `i` places in the stream, or null past its end.
static const struct token_kind *token_kind_at(const struct parser *self, size_t i) {
    return i < self->tokens.count ? &self->tokens.at[i].kind : nullptr;
}

static bool is_kind(const struct token_kind *kind, enum token_kind_kind want) {
    return kind && kind->kind == want;
}

static bool is_punct(const struct token_kind *kind, struct slice p) {
    return is_kind(kind, TOKEN_KIND_PUNCT) && slice_equal(kind->punct, p);
}

// view.rs:17-21
void parser_record_extent(struct parser *self, struct syntax_span span) {
    syntax_span_syntax_span_map_put(&self->names.extents, span,
                                    self->last_content_span.some ? self->last_content_span.value : span);
}

// view.rs:23-30
bool parser_view_block(struct parser *self, struct ast_node_list *out, struct syntax_error *error) {
    if (is_kind(parser_peek_kind(self), TOKEN_KIND_INDENT)) {
        parser_bump(self);
        return parser_view_rest(self, out, error);
    }
    *out = (struct ast_node_list){};
    return true;
}

// view.rs:32-48
bool parser_view_rest(struct parser *self, struct ast_node_list *out, struct syntax_error *error) {
    // Push into the destination directly to keep a large Node result off
    // each recursive frame.
    while (parser_block_more(self)) {
        if (parser_at_slashdash(self)) {
            TRY(parser_skip_slashdash_node(self, false, error));
            continue;
        }
        if (parser_at_ident(self, TEXT("let")) && is_kind(parser_peek2(self), TOKEN_KIND_IDENT)) {
            TRY(parser_view_rest_let(self, out, error));
            break;
        }
        TRY(parser_node(self, out, error));
    }
    return true;
}

// view.rs:50-60
static bool parser_required_view(struct parser *self, struct syntax_span span, struct slice construct,
                                 struct ast_node_list *out, struct syntax_error *error) {
    struct ast_node_list body = {};
    TRY(parser_view_block(self, &body, error));
    if (!body.count) {
        *error = (struct syntax_error){TEXT("syntax-empty-block"),
                                       format("`{}` needs a non-empty indented body", construct), span};
        return false;
    }
    *out = body;
    return true;
}

// view.rs:63-69
bool parser_node_children(struct parser *self, struct syntax_span span, struct ast_node_list *out,
                          struct syntax_error *error) {
    parser_bump(self);
    TRY(parser_newline(self, error));
    parser_record_extent(self, span);
    PUSH(out, ((struct ast_node){AST_NODE_CHILDREN, .children = {span}}));
    return true;
}

// view.rs:73-91
bool parser_node_if(struct parser *self, struct syntax_span span, struct ast_node_list *out,
                    struct syntax_error *error) {
    struct syntax_span_expr_ast_node_list_triple_list earlier = {};
    for (;;) {
        struct expr cond;
        TRY(parser_node_if_head(self, &cond, error));
        struct ast_node_list then = {};
        TRY(parser_required_view(self, span, TEXT("if"), &then, error));
        if (!parser_at_ident(self, TEXT("elif"))) {
            struct ast_node_list otherwise = {};
            if (parser_at_ident(self, TEXT("else")))
                TRY(parser_node_if_else(self, span, &otherwise, error));
            parser_finish_node_if(self, earlier,
                                  (struct syntax_span_expr_ast_node_list_triple){span, cond, then}, otherwise,
                                  out);
            return true;
        }
        PUSH(&earlier, ((struct syntax_span_expr_ast_node_list_triple){span, cond, then}));
        TRY(parser_enter_view_site(self, error));
        span = parser_peek(self)->span;
    }
}

// Keep Node construction off the stack while parsing nested bodies.
// view.rs:95-119
static void parser_finish_node_if(struct parser *self,
                                  struct syntax_span_expr_ast_node_list_triple_list earlier,
                                  struct syntax_span_expr_ast_node_list_triple branch,
                                  struct ast_node_list otherwise, struct ast_node_list *out) {
    for (;;) {
        parser_record_extent(self, branch.first);
        struct ast_node node = {AST_NODE_WHEN,
                                .when = {0, branch.second, branch.third, otherwise, branch.first}};
        struct syntax_span_expr_ast_node_list_triple *previous = POP(&earlier);
        if (!previous) {
            PUSH(out, node);
            return;
        }
        otherwise = LIST_OF(struct ast_node_list, node);
        branch = *previous;
    }
}

// view.rs:122-133
static bool parser_node_if_head(struct parser *self, struct expr *out, struct syntax_error *error) {
    parser_bump(self);
    TRY(parser_expr(self, out, error));
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `if ... { ... }` was retired in Contract Slate v1: write `if cond:` with an "
                 "indented body"),
            error);
    TRY(parser_eat_block_colon_newline(self, error));
    return true;
}

// view.rs:136-163
static bool parser_node_if_else(struct parser *self, struct syntax_span span, struct ast_node_list *out,
                                struct syntax_error *error) {
    struct syntax_span else_span = parser_bump(self);
    if (parser_at_ident(self, TEXT("if")))
        return parser_err(self, TEXT("syntax-legacy-else-if"),
                          TEXT("`else if` was retired in Contract Slate v1: write `elif <cond>:`"), error);
    if (parser_at_ident(self, TEXT("when"))) {
        struct ast_node_list otherwise = {};
        size_t first = self->retired.count;
        size_t first_edit = self->edits.count;
        struct syntax_span when_span = parser_peek(self)->span;
        TRY(parser_node(self, &otherwise, error));
        self->retired.at[first].id = TEXT("syntax-else-keyword");
        self->edits.at[first_edit] = migrate_edit_new(else_span, when_span, TEXT("elif"));
        *out = otherwise;
        return true;
    }
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `else { ... }` was retired in Contract Slate v1: write `else:` with an "
                 "indented body"),
            error);
    parser_eat_block_colon(self);
    TRY(parser_after_else(self, TEXT("if"), error));
    return parser_required_view(self, span, TEXT("else"), out, error);
}

// view.rs:164-171
bool parser_view_key(struct parser *self, struct expr_option *out, struct syntax_error *error) {
    if (!parser_at_ident(self, VIEW_KEY)) {
        *out = (struct expr_option){};
        return true;
    }
    parser_bump(self);
    TRY(parser_expect_punct(self, TEXT("="), &(struct syntax_span){}, error));
    struct expr value;
    TRY(parser_expr(self, &value, error));
    *out = (struct expr_option){true, value};
    return true;
}

// view.rs:175-247
bool parser_node_for(struct parser *self, struct syntax_span span, struct ast_node_list *out,
                     struct syntax_error *error) {
    parser_bump(self);
    struct slice var;
    TRY(parser_named_ident(self, span, &var, error));
    struct slice_option index = {};
    if (parser_at_punct(self, TEXT(","))) {
        parser_bump(self);
        struct syntax_span var_span = name_spans_name(&self->names, span);
        TRY(parser_named_ident(self, span, &index.value, error));
        index.some = true;
        syntax_span_syntax_span_map_put(&self->names.names, name_spans_name(&self->names, span), var_span);
    }
    TRY(parser_expect_word(self, TEXT("in"), &(struct syntax_span){}, error));
    struct expr list;
    TRY(parser_expr(self, &list, error));
    // @ref LLP 1116.014 D1 — the edit, with the variable the author named. The
    // parser knows no item type, so the field is described, not named.
    struct expr key;
    struct expr_option explicit_key = {};
    TRY(parser_view_key(self, &explicit_key, error));
    if (explicit_key.some) {
        key = explicit_key.value;
    } else {
        struct expr_option implicit_key = parser_implicit_collection_key(self, &list, var, span);
        if (!implicit_key.some)
            return parser_err(self, TEXT("syntax-expected"),
                              format("add `key={}.<its id field>`, a field no two items share: a `for` keeps "
                                     "each row's state by its key",
                                     var),
                              error);
        key = implicit_key.value;
    }
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `for ... { ... }` was retired in Contract Slate v1: write `for ...:` with an "
                 "indented body"),
            error);
    TRY(parser_eat_block_colon_newline(self, error));
    struct ast_node_list body = {};
    TRY(parser_view_block(self, &body, error));
    struct ast_node each_node = {AST_NODE_EACH, .each = {0, var, index, expr_clone(&list), key, body, span}};
    const struct token_kind *after_empty = parser_peek2(self);
    bool has_empty_clause = parser_at_ident(self, TEXT("empty"))
                            && ((is_punct(after_empty, TEXT(":"))
                                 && is_kind(token_kind_at(self, self->pos + 2), TOKEN_KIND_NEWLINE)
                                 && is_kind(token_kind_at(self, self->pos + 3), TOKEN_KIND_INDENT))
                                || (is_kind(after_empty, TOKEN_KIND_NEWLINE)
                                    && is_kind(token_kind_at(self, self->pos + 2), TOKEN_KIND_INDENT)));
    if (has_empty_clause) {
        parser_bump(self);
        TRY(parser_eat_block_colon_newline(self, error));
        struct ast_node_list empty_body = {};
        TRY(parser_view_block(self, &empty_body, error));
        parser_record_extent(self, span);
        PUSH(out, parser_wrap_for_empty(self, list, each_node, empty_body, span));
    } else {
        parser_record_extent(self, span);
        PUSH(out, each_node);
    }
    return true;
}

// view.rs:249-267
bool parser_node_match(struct parser *self, struct syntax_span span, struct ast_node_list *out,
                       struct syntax_error *error) {
    struct expr subject_value;
    TRY(parser_node_match_head(self, &subject_value, error));
    struct expr_option subject = {true, subject_value};
    struct match_pattern_ast_node_list_syntax_span_triple_list cases = {};
    if (is_kind(parser_peek_kind(self), TOKEN_KIND_INDENT)) {
        struct cst_mark_option block = parser_mark(self);
        parser_bump(self);
        while (parser_block_more(self)) {
            if (parser_at_slashdash(self)) {
                TRY(parser_skip_slashdash_case(self, span, error));
                continue;
            }
            TRY(parser_node_match_case(self, span, &cases, error));
            struct ast_node_list body = {};
            TRY(parser_view_block(self, &body, error));
            LAST(cases)->second = body;
        }
        parser_finish(self, block, SYNTAX_KIND_INDENT_BLOCK);
    }
    return parser_finish_node_match(self, &subject, cases, span, out, error);
}
