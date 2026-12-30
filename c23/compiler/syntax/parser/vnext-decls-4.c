// contract/syntax/src/parser/vnext_decls.rs
#include "../syntax.h"

static bool parser_looks_like_assert_scenario(const struct parser *self);
static bool parser_parse_assert_scenario(struct parser *self, struct cst_mark_option am,
                                         struct syntax_span span, struct syntax_error *error);
static bool parser_expr_for_assert(struct parser *self, struct expr *out, struct syntax_error *error);
static bool parser_parse_preview_provide(struct parser *self, struct ast_binding_list *out,
                                         struct syntax_error *error);

// Whether `k` is the punctuation `text`. A token that is missing (null) is not.
static bool kind_is_punct(const struct token_kind *k, const char *text) {
    return k && k->kind == TOKEN_KIND_PUNCT && slice_is(k->punct, text);
}

// vnext_decls.rs:1016-1035
bool parser_parse_assert_decl(struct parser *self, struct syntax_error *error) {
    struct cst_mark_option am = parser_mark(self);
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("assert"), &span, error));
    if (parser_looks_like_assert_scenario(self))
        return parser_parse_assert_scenario(self, am, span, error);
    struct expr lhs;
    TRY(parser_expr_for_assert(self, &lhs, error));
    struct expr_option rhs = {};
    if (parser_eat_punct(self, TEXT("==="))) {
        rhs.some = true;
        TRY(parser_expr(self, &rhs.value, error));
    }
    TRY(parser_newline(self, error));
    parser_finish(self, am, SYNTAX_KIND_ASSERT_DECL);
    PUSH(&name_spans_vnext_mut(&self->names)->asserts, {.lhs = lhs, .rhs = rhs, .span = span});
    return true;
}

// vnext_decls.rs:1039-1074
// Lookahead disambiguation for `assert Component(...) { ... }` / indented scenario block vs pure
// expression `assert Shape(...).field === ...` (`LLP 1223.002` D2).
static bool parser_looks_like_assert_scenario(const struct parser *self) {
    const struct token_kind *name = parser_peek_kind(self);
    if (name->kind != TOKEN_KIND_IDENT)
        return false;
    uint32_t first = slice_first(name->ident);
    if (!(first >= 'A' && first <= 'Z'))
        return false;
    if (!kind_is_punct(parser_peek2(self), "("))
        return false;
    size_t depth = 0;
    for (size_t i = self->pos + 1; i < self->tokens.count; i++) {
        const struct token_kind *kind = &self->tokens.at[i].kind;
        if (kind_is_punct(kind, "(")) {
            depth++;
        } else if (kind_is_punct(kind, ")")) {
            depth = depth > 0 ? depth - 1 : 0;
            if (depth == 0) {
                const struct token_kind *next =
                    i + 1 < self->tokens.count ? &self->tokens.at[i + 1].kind : nullptr;
                const struct token_kind *after =
                    i + 2 < self->tokens.count ? &self->tokens.at[i + 2].kind : nullptr;
                const struct token_kind *after2 =
                    i + 3 < self->tokens.count ? &self->tokens.at[i + 3].kind : nullptr;
                return kind_is_punct(next, "{")
                       || (kind_is_punct(next, ":") && after && after->kind == TOKEN_KIND_NEWLINE && after2
                           && after2->kind == TOKEN_KIND_INDENT)
                       || (next && next->kind == TOKEN_KIND_NEWLINE && after
                           && after->kind == TOKEN_KIND_INDENT);
            }
        } else if (kind->kind == TOKEN_KIND_EOF) {
            return false;
        }
    }
    return false;
}

// The steps of an `assert Component(...)` scenario being parsed, and the component they act on.
struct assert_scenario_steps {
    struct slice component;
    struct assert_step_list steps;
};

// One line of an `assert Component(...)` block: a `do` or an `expect` step, added to the scenario.
static bool assert_step_item(void *context, struct parser *p, struct syntax_error *error) {
    struct assert_scenario_steps *scenario = context;
    if (parser_at_ident(p, TEXT("do"))) {
        struct syntax_span dspan = parser_next(p).span;
        struct slice_syntax_span_pair action;
        TRY(parser_ident(p, &action, error));
        struct expr_list args = {};
        if (parser_eat_punct(p, TEXT("("))) {
            while (!parser_at_punct(p, TEXT(")")) && parser_peek_kind(p)->kind != TOKEN_KIND_EOF) {
                struct expr arg;
                TRY(parser_expr(p, &arg, error));
                PUSH(&args, arg);
                if (!parser_eat_punct(p, TEXT(",")))
                    break;
            }
            struct syntax_span close;
            TRY(parser_expect_punct(p, TEXT(")"), &close, error));
        }
        TRY(parser_item_end(p, error));
        if (!p->disabled)
            PUSH(&scenario->steps, {.kind = ASSERT_STEP_DO, .do_ = {action.first, args, dspan}});
    } else if (parser_at_ident(p, TEXT("expect"))) {
        struct syntax_span espan = parser_next(p).span;
        struct expr lhs;
        TRY(parser_expr_for_assert(p, &lhs, error));
        struct expr_option rhs = {};
        if (parser_eat_punct(p, TEXT("==="))) {
            rhs.some = true;
            TRY(parser_expr(p, &rhs.value, error));
        }
        TRY(parser_item_end(p, error));
        if (!p->disabled)
            PUSH(&scenario->steps, {.kind = ASSERT_STEP_EXPECT, .expect = {lhs, rhs, espan}});
    } else {
        return parser_err(
            p, TEXT("syntax-expected"),
            format("expected `do <action>(...)` or `expect <expr>` inside `assert {}` scenario, found {}",
                   scenario->component, parser_describe(parser_peek_kind(p))),
            error);
    }
    return true;
}

// vnext_decls.rs:1076-1153
static bool parser_parse_assert_scenario(struct parser *self, struct cst_mark_option am,
                                         struct syntax_span span, struct syntax_error *error) {
    struct slice_syntax_span_pair ident;
    TRY(parser_ident(self, &ident, error));
    struct slice component = ident.first;
    struct expr_list dummy = {};
    struct ast_attr_list args = {};
    TRY(parser_parse_paren_element_args(self, component, &dummy, &args, error));
    if (dummy.count) {
        *error = (struct syntax_error){
            TEXT("syntax-expected"),
            format("`assert {}(...)` expects named `prop=expr` arguments, not positional arguments",
                   component),
            expr_span(&dummy.at[0]),
        };
        return false;
    }
    struct assert_scenario_steps scenario = {component, {}};
    TRY(parser_block_or_brace(self, assert_step_item, &scenario, error));
    parser_finish(self, am, SYNTAX_KIND_ASSERT_SCENARIO);
    PUSH(&name_spans_vnext_mut(&self->names)->assert_scenarios,
         {.component = component, .args = args, .steps = scenario.steps, .span = span});
    return true;
}

// vnext_decls.rs:1156-1162
// Parse LHS of `assert` stopping cleanly before `===`.
static bool parser_expr_for_assert(struct parser *self, struct expr *out, struct syntax_error *error) {
    bool prev = self->stop_before_strict_eq;
    self->stop_before_strict_eq = true;
    bool ok = parser_expr(self, out, error);
    self->stop_before_strict_eq = prev;
    return ok;
}

// vnext_decls.rs:1166-1207
bool parser_parse_preview_decl(struct parser *self, struct syntax_error *error) {
    struct cst_mark_option pm = parser_mark(self);
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("preview"), &span, error));
    const struct token_kind *named = parser_peek_kind(self);
    if (named->kind != TOKEN_KIND_STR)
        return parser_err(self, TEXT("syntax-expected"),
                          TEXT("expected a quoted preview name, e.g. `preview \"Cart · Empty\"`"), error);
    struct slice name = named->str;
    parser_next(self);
    struct ast_attr_list options = {};
    if (parser_at_punct(self, TEXT("("))) {
        struct expr_list dummy = {};
        TRY(parser_parse_paren_element_args(self, TEXT("preview"), &dummy, &options, error));
    }
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(self, TEXT("syntax-legacy-brace-block"),
                          TEXT("braced `preview ... { ... }` was retired in Contract Slate v1: write "
                               "`preview \"Name\":` with an indented body"),
                          error);
    struct ast_binding_list provides = {};
    TRY(parser_eat_block_colon_newline(self, error));
    struct ast_node_list body = {};
    if (parser_peek_kind(self)->kind == TOKEN_KIND_INDENT) {
        parser_next(self);
        if (parser_at_ident(self, TEXT("provide")))
            TRY(parser_parse_preview_provide(self, &provides, error));
        TRY(parser_view_rest(self, &body, error));
    }
    parser_finish(self, pm, SYNTAX_KIND_PREVIEW_DECL);
    PUSH(&name_spans_vnext_mut(&self->names)->previews,
         {.name = name, .options = options, .provides = provides, .body = body, .span = span});
    return true;
}

// One binding of a `provide` block: `name = expr`.
static bool preview_provide_item(void *context, struct parser *p, struct syntax_error *error) {
    struct ast_binding_list *bindings = context;
    struct slice_syntax_span_pair name;
    TRY(parser_ident(p, &name, error));
    struct syntax_span equals;
    TRY(parser_expect_punct(p, TEXT("="), &equals, error));
    struct expr expr;
    TRY(parser_expr(p, &expr, error));
    TRY(parser_item_end(p, error));
    if (!p->disabled)
        PUSH(bindings, {.name = name.first, .expr = expr, .span = name.second});
    return true;
}

// vnext_decls.rs:1209-1226
static bool parser_parse_preview_provide(struct parser *self, struct ast_binding_list *out,
                                         struct syntax_error *error) {
    struct syntax_span provide;
    TRY(parser_expect_word(self, TEXT("provide"), &provide, error));
    struct ast_binding_list bindings = {};
    TRY(parser_block_or_brace(self, preview_provide_item, &bindings, error));
    struct slice_syntax_span_map seen = {};
    EACH (b, bindings) {
        bool fresh;
        struct syntax_span *first = slice_syntax_span_map_entry(&seen, b->name, &fresh);
        if (!fresh)
            return parser_duplicate(TEXT("provided name"), b->name, b->span, *first, error);
        *first = b->span;
    }
    *out = bindings;
    return true;
}

// One capability of `app ... uses [...]` that is disabled with `/-`: read it and keep nothing.
static bool app_slashdash_item(void *context, struct parser *p, struct syntax_error *error) {
    (void)context;
    struct slice_syntax_span_pair cap;
    TRY(parser_ident(p, &cap, error));
    if (slice_is(cap.first, "http")) {
        struct syntax_span open;
        TRY(parser_expect_punct(p, TEXT("("), &open, error));
        struct slice origin;
        TRY(parser_str_lit(p, TEXT("an origin URL"), &origin, error));
        struct syntax_span close;
        TRY(parser_expect_punct(p, TEXT(")"), &close, error));
    }
    return true;
}

// vnext_decls.rs:1230-1294
bool parser_parse_app_decl(struct parser *self, struct syntax_error *error) {
    struct cst_mark_option am = parser_mark(self);
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("app"), &span, error));
    struct slice root;
    TRY(parser_named_ident(self, span, &root, error));
    struct app_capability_list capabilities = {};
    if (parser_at_ident(self, TEXT("uses"))) {
        parser_next(self);
        struct syntax_span punct;
        TRY(parser_expect_punct(self, TEXT("["), &punct, error));
        while (!parser_at_punct(self, TEXT("]")) && parser_peek_kind(self)->kind != TOKEN_KIND_EOF) {
            if (parser_at_slashdash(self)) {
                struct cst_mark_option sm = parser_mark(self);
                parser_next(self);
                TRY(parser_discarding_unit(self, app_slashdash_item, nullptr, error));
                parser_finish(self, sm, SYNTAX_KIND_SLASHDASH_ITEM);
                if (!parser_eat_punct(self, TEXT(",")))
                    break;
                continue;
            }
            struct slice_syntax_span_pair cap;
            TRY(parser_ident(self, &cap, error));
            if (slice_is(cap.first, "http")) {
                TRY(parser_expect_punct(self, TEXT("("), &punct, error));
                const struct token_kind *kind = parser_peek_kind(self);
                if (kind->kind != TOKEN_KIND_STR)
                    return parser_err(self, TEXT("syntax-expected"),
                                      TEXT("`http(...)` expects a quoted origin URL, e.g. "
                                           "`http(\"https://notes.example\")`"),
                                      error);
                struct slice origin = kind->str;
                parser_next(self);
                TRY(parser_expect_punct(self, TEXT(")"), &punct, error));
                PUSH(&capabilities, {.kind = APP_CAPABILITY_HTTP, .http = {origin, cap.second}});
            } else if (slice_is(cap.first, "routes")) {
                PUSH(&capabilities, {.kind = APP_CAPABILITY_ROUTES, .routes = cap.second});
            } else if (slice_is(cap.first, "timers")) {
                PUSH(&capabilities, {.kind = APP_CAPABILITY_TIMERS, .timers = cap.second});
            } else if (slice_is(cap.first, "storage")) {
                PUSH(&capabilities, {.kind = APP_CAPABILITY_STORAGE, .storage = cap.second});
            } else {
                PUSH(&capabilities, {.kind = APP_CAPABILITY_NAMED, .named = {cap.first, cap.second}});
            }
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
        TRY(parser_expect_punct(self, TEXT("]"), &punct, error));
    }
    TRY(parser_newline(self, error));
    parser_finish(self, am, SYNTAX_KIND_APP_DECL);
    struct v_next_syntax *vn = name_spans_vnext_mut(&self->names);
    if (vn->app.some)
        return parser_duplicate(TEXT("app"), root, span, vn->app.value.span, error);
    vn->app = (struct app_decl_option){true, {.root = root, .capabilities = capabilities, .span = span}};
    return true;
}

// vnext_decls.rs:1299-1348
bool parser_parse_data_decl(struct parser *self, struct syntax_error *error) {
    struct cst_mark_option dm = parser_mark(self);
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("data"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct syntax_span colon;
    TRY(parser_expect_punct(self, TEXT(":"), &colon, error));
    struct type_expr ty;
    TRY(parser_type_expr(self, &ty, error));
    struct refinement_target target = {.kind = REFINEMENT_TARGET_DATA, .data = {name}};
    struct scalar_refinement_option refinement;
    TRY(parser_parse_optional_refinement(self, target, &refinement, error));
    struct slice path = {};
    struct expr_option inline_expr = {};
    struct syntax_span path_span;
    if (parser_eat_punct(self, TEXT("="))) {
        struct expr expr;
        TRY(parser_expr(self, &expr, error));
        path_span = expr_span(&expr);
        inline_expr = (struct expr_option){true, expr};
    } else {
        struct syntax_span from;
        TRY(parser_expect_word(self, TEXT("from"), &from, error));
        path_span = parser_peek(self)->span;
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind != TOKEN_KIND_STR)
            return parser_err(self, TEXT("syntax-expected-path"),
                              format("expected a relative file path in quotes after `from`, found {}",
                                     parser_describe(kind)),
                              error);
        path = kind->str;
        parser_next(self);
    }
    TRY(parser_newline(self, error));
    parser_finish(self, dm, SYNTAX_KIND_DATA_DECL);
    struct v_next_syntax *vn = name_spans_vnext_mut(&self->names);
    EACH (d, vn->data_decls)
        if (slice_equal(d->name, name))
            return parser_duplicate(TEXT("data"), name, span, d->span, error);
    PUSH(&vn->data_decls, {.name = name,
                           .ty = ty,
                           .path = path,
                           .inline_expr = inline_expr,
                           .span = span,
                           .path_span = path_span,
                           .loaded = {}});
    return true;
}
