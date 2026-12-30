// contract/syntax/src/parser/vnext_decls.rs
#include "../syntax.h"

static bool parser_parse_fn_if_expr(struct parser *self, struct slice kw, struct expr *out,
                                    struct syntax_error *error);

// vnext_decls.rs:14-62
bool parser_parse_fragment_member(struct parser *self, struct slice comp_name, struct syntax_error *error) {
    struct cst_mark_option fm = parser_mark(self);
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("fragment"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct syntax_ast_param_list params = {};
    struct syntax_span ignored;
    if (parser_eat_punct(self, TEXT("("))) {
        while (!parser_at_punct(self, TEXT(")")) && parser_peek_kind(self)->kind != TOKEN_KIND_EOF) {
            struct slice_syntax_span_pair param;
            TRY(parser_ident(self, &param, error));
            struct type_expr_option ty = {};
            if (parser_eat_punct(self, TEXT(":"))) {
                TRY(parser_type_expr(self, &ty.value, error));
                ty.some = true;
            }
            PUSH(&params, {param.first, ty, param.second});
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
        TRY(parser_expect_punct(self, TEXT(")"), &ignored, error));
    }
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(self, TEXT("syntax-legacy-brace-block"),
                          TEXT("braced `fragment ... { ... }` was retired in Contract Slate v1: "
                               "write `fragment name(...):` with an indented body"),
                          error);
    TRY(parser_eat_block_colon_newline(self, error));
    struct ast_node_list body = {};
    TRY(parser_view_block(self, &body, error));
    struct slice_slice_pair key = {comp_name, name};
    struct v_next_syntax *vn = name_spans_vnext_mut(&self->names);
    struct fragment_decl *first = slice_slice_pair_fragment_decl_map_get(vn->fragments, key);
    if (first)
        return parser_duplicate(TEXT("fragment"), name, span, first->span, error);
    slice_slice_pair_fragment_decl_map_put(&vn->fragments, key,
                                           (struct fragment_decl){name, params, body, span});
    parser_finish(self, fm, SYNTAX_KIND_FRAGMENT_DECL);
    return true;
}

// vnext_decls.rs:75-105
static bool parser_chrome_field(void *context, struct parser *p, struct syntax_error *error) {
    struct chrome_decl *chrome = context;
    struct slice_syntax_span_pair key;
    TRY(parser_ident(p, &key, error));
    struct syntax_span ignored;
    TRY(parser_expect_punct(p, TEXT("="), &ignored, error));
    if (slice_is(key.first, "scroll-edge")) {
        struct slice_syntax_span_pair value;
        TRY(parser_ident(p, &value, error));
        if (!slice_is(value.first, "primary")) {
            *error = (struct syntax_error){TEXT("syntax-chrome-value"),
                                           TEXT("`scroll-edge` expects `primary`"), value.second};
            return false;
        }
        chrome->scroll_edge_primary = true;
    } else {
        struct expr_option *field = nullptr;
        if (slice_is(key.first, "title"))
            field = &chrome->title;
        else if (slice_is(key.first, "tab-bar"))
            field = &chrome->tab_bar;
        else if (slice_is(key.first, "bar"))
            field = &chrome->bar;
        else {
            *error = (struct syntax_error){
                TEXT("syntax-chrome-field"),
                format("unknown `chrome` field `{}`: expected `title`, `tab-bar`, `bar`, or `scroll-edge`",
                       key.first),
                key.second};
            return false;
        }
        struct expr value;
        TRY(parser_expr(p, &value, error));
        *field = (struct expr_option){true, value};
    }
    return parser_item_end(p, error);
}

// vnext_decls.rs:65-112
bool parser_parse_chrome_member(struct parser *self, struct slice comp_name, struct syntax_error *error) {
    struct cst_mark_option cm = parser_mark(self);
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("chrome"), &span, error));
    struct chrome_decl chrome = {.span = span};
    TRY(parser_block_or_brace(self, parser_chrome_field, &chrome, error));
    parser_finish(self, cm, SYNTAX_KIND_CHROME_BLOCK);
    slice_chrome_decl_map_put(&name_spans_vnext_mut(&self->names)->chrome, comp_name, chrome);
    return true;
}

// vnext_decls.rs:116-191
bool parser_parse_query_member(struct parser *self, struct ast_binding *out, struct syntax_error *error) {
    struct cst_mark_option qm = parser_mark(self);
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("query"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct syntax_span ignored;
    TRY(parser_expect_punct(self, TEXT("="), &ignored, error));
    bool continued = false;
    if (!parser_clause_ahead(self, TEXT("from"), &continued))
        return parser_err(self, TEXT("syntax-expected"), TEXT("expected `from <var> in <source>` in `query`"),
                          error);
    parser_next(self); // `from`
    struct slice_syntax_span_pair var;
    TRY(parser_ident(self, &var, error));
    TRY(parser_expect_word(self, TEXT("in"), &ignored, error));
    struct expr value;
    TRY(parser_expr(self, &value, error));

    if (parser_clause_ahead(self, TEXT("where"), &continued)) {
        struct syntax_span wspan = parser_next(self).span;
        struct expr pred;
        TRY(parser_expr(self, &pred, error));
        struct expr predicate = {EXPR_ARROW,
                                 .arrow = {LIST_OF(struct slice_list, var.first), BOX(pred), wspan}};
        value = (struct expr){EXPR_CALL,
                              .call = {TEXT("filter"), LIST_OF(struct expr_list, value, predicate), wspan}};
    }
    if (parser_clause_ahead(self, TEXT("order"), &continued)) {
        struct syntax_span ospan = parser_next(self).span;
        TRY(parser_expect_word(self, TEXT("by"), &ignored, error));
        struct expr key_expr;
        TRY(parser_expr(self, &key_expr, error));
        bool desc = false;
        if (parser_at_ident(self, TEXT("desc"))) {
            parser_next(self);
            desc = true;
        } else if (parser_at_ident(self, TEXT("asc"))) {
            parser_next(self);
        }
        struct expr by = {EXPR_ARROW, .arrow = {LIST_OF(struct slice_list, var.first), BOX(key_expr), ospan}};
        struct expr_list sort_args = LIST_OF(struct expr_list, value, by);
        if (desc)
            PUSH(&sort_args, {EXPR_STR, .str = {TEXT("desc"), ospan}});
        value = (struct expr){EXPR_CALL, .call = {TEXT("sortBy"), sort_args, ospan}};
    }
    if (parser_clause_ahead(self, TEXT("limit"), &continued)) {
        struct syntax_span lspan = parser_next(self).span;
        struct expr lim;
        TRY(parser_expr(self, &lim, error));
        struct expr zero = {EXPR_NUMBER, .number = {0.0, lspan}};
        value = (struct expr){EXPR_CALL,
                              .call = {TEXT("slice"), LIST_OF(struct expr_list, value, zero, lim), lspan}};
    }
    TRY(parser_item_end(self, error));
    if (continued && parser_peek_kind(self)->kind == TOKEN_KIND_DEDENT)
        parser_next(self);
    parser_finish(self, qm, SYNTAX_KIND_QUERY_DECL);
    *out = (struct ast_binding){name, value, span};
    return true;
}

// vnext_decls.rs:205-212
static bool parser_skip_grouped_name(void *context, struct parser *p, struct syntax_error *error) {
    (void)context;
    struct slice_syntax_span_pair ignored;
    TRY(parser_ident(p, &ignored, error));
    if (parser_at_ident(p, TEXT("as"))) {
        parser_next(p);
        TRY(parser_ident(p, &ignored, error));
    }
    return true;
}

// vnext_decls.rs:194-243
bool parser_parse_grouped_use_names(struct parser *self, struct syntax_span span, struct use_name_list *out,
                                    struct syntax_error *error) {
    struct syntax_span ignored;
    TRY(parser_expect_punct(self, TEXT("{"), &ignored, error));
    struct use_name_list names = {};
    while (true) {
        parser_skip_newlines(self);
        if (parser_at_punct(self, TEXT("}")) || parser_peek_kind(self)->kind == TOKEN_KIND_EOF)
            break;
        if (parser_at_slashdash(self)) {
            struct cst_mark_option sm = parser_mark(self);
            parser_next(self);
            TRY(parser_discarding_unit(self, parser_skip_grouped_name, nullptr, error));
            parser_finish(self, sm, SYNTAX_KIND_SLASHDASH_ITEM);
            parser_skip_newlines(self);
            if (!parser_eat_punct(self, TEXT(",")))
                break;
            continue;
        }
        struct slice_syntax_span_pair name;
        TRY(parser_ident(self, &name, error));
        if (!names.count)
            syntax_span_syntax_span_map_put(&self->names.names, span, name.second);
        struct slice_option alias = {};
        if (parser_at_ident(self, TEXT("as"))) {
            parser_next(self);
            struct slice_syntax_span_pair alias_name;
            TRY(parser_ident(self, &alias_name, error));
            alias = (struct slice_option){true, alias_name.first};
        }
        PUSH(&names, {name.first, alias, name.second});
        parser_skip_newlines(self);
        if (!parser_eat_punct(self, TEXT(",")))
            break;
    }
    parser_skip_newlines(self);
    TRY(parser_expect_punct(self, TEXT("}"), &ignored, error));
    *out = names;
    return true;
}

// vnext_decls.rs:247-282
bool parser_parse_indented_fn_body(struct parser *self, struct expr *out, struct syntax_error *error) {
    struct ast_binding_list lets = {};
    while (parser_at_ident(self, TEXT("let")) && parser_peek2(self)->kind == TOKEN_KIND_IDENT) {
        parser_next(self); // `let`
        struct slice_syntax_span_pair name;
        TRY(parser_ident(self, &name, error));
        struct syntax_span ignored;
        TRY(parser_expect_punct(self, TEXT("="), &ignored, error));
        struct expr value;
        TRY(parser_expr(self, &value, error));
        TRY(parser_newline(self, error));
        PUSH(&lets, {name.first, value, name.second});
    }
    struct expr body;
    if (parser_at_ident(self, TEXT("if"))) {
        TRY(parser_parse_fn_if_expr(self, TEXT("if"), &body, error));
    } else {
        TRY(parser_expr(self, &body, error));
        const struct token_kind *next = parser_peek_kind(self);
        if (next->kind != TOKEN_KIND_DEDENT && next->kind != TOKEN_KIND_EOF)
            TRY(parser_newline(self, error));
    }
    if (parser_peek_kind(self)->kind != TOKEN_KIND_DEDENT)
        return parser_err(self, TEXT("syntax-expected-expression"),
                          TEXT("a `fn`'s body is `let` bindings followed by one result expression"), error);
    parser_next(self); // Dedent
    EACH_BACK (binding, lets)
        body = (struct expr){EXPR_LET, .let = {binding->name, BOX(binding->expr), BOX(body), binding->span}};
    *out = body;
    return true;
}

// vnext_decls.rs:286-333
// Parse an indented `if` / `elif` / `else` expression inside a `fn` body, desugaring directly to
// `Expr::Ternary` (`LLP 1254.000` D1).
static bool parser_parse_fn_if_expr(struct parser *self, struct slice kw, struct expr *out,
                                    struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, kw, &span, error));
    struct expr cond;
    TRY(parser_expr(self, &cond, error));
    TRY(parser_eat_block_colon_newline(self, error));
    if (parser_peek_kind(self)->kind != TOKEN_KIND_INDENT) {
        *error = (struct syntax_error){TEXT("syntax-empty-block"),
                                       format("`{}` expression needs an indented body", kw), span};
        return false;
    }
    parser_next(self); // Indent
    struct expr then_expr;
    TRY(parser_parse_indented_fn_body(self, &then_expr, error));
    parser_skip_newlines(self);
    struct expr else_expr;
    if (parser_at_ident(self, TEXT("elif"))) {
        TRY(parser_parse_fn_if_expr(self, TEXT("elif"), &else_expr, error));
    } else if (parser_at_ident(self, TEXT("else"))) {
        struct syntax_span else_span = parser_next(self).span;
        if (parser_at_ident(self, TEXT("if")))
            return parser_err(self, TEXT("syntax-legacy-else-if"),
                              TEXT("`else if` was retired in Contract Slate v1: write `elif <cond>:`"),
                              error);
        TRY(parser_eat_block_colon_newline(self, error));
        if (parser_peek_kind(self)->kind != TOKEN_KIND_INDENT) {
            *error = (struct syntax_error){TEXT("syntax-empty-block"),
                                           TEXT("`else` expression needs an indented body"), else_span};
            return false;
        }
        parser_next(self); // Indent
        TRY(parser_parse_indented_fn_body(self, &else_expr, error));
    } else {
        *error =
            (struct syntax_error){TEXT("syntax-expected"),
                                  TEXT("an `if` expression inside `fn` requires a final `else:` arm"), span};
        return false;
    }
    *out = (struct expr){EXPR_TERNARY, .ternary = {BOX(cond), BOX(then_expr), BOX(else_expr), span}};
    return true;
}
