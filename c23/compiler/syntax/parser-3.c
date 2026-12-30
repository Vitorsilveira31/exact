// contract/syntax/src/parser.rs
#include "syntax.h"

static bool parser_stmt_inner(struct parser *self, struct syntax_span action, struct stmt *out,
                              struct syntax_error *error);

// parser.rs:943-1001
bool parser_literal_line(struct parser *self, struct slice owner, struct ast_attr_list *out,
                         struct syntax_error *error) {
    struct ast_attr_list attrs = {};
    for (;;) {
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind == TOKEN_KIND_NEWLINE || kind->kind == TOKEN_KIND_EOF
            || (kind->kind == TOKEN_KIND_PUNCT && slice_in(kind->punct, "}", ";")))
            break;
        const struct token_kind *next = parser_peek2(self);
        struct slice aname = {};
        struct syntax_span aspan = {};
        if (kind->kind == TOKEN_KIND_IDENT && next->kind == TOKEN_KIND_PUNCT && slice_is(next->punct, "=")) {
            aname = kind->ident;
            aspan = parser_bump(self);
        } else if (kind->kind == TOKEN_KIND_IDENT && next->kind == TOKEN_KIND_PUNCT
                   && slice_is(next->punct, ":")) {
            // CSS's `background-color: "…"`: the row it meant,
            // rewritten (LLP 1088 D7.4).
            struct slice n = kind->ident;
            size_t last = self->tokens.count - 1;
            size_t at = self->pos + 2 < last ? self->pos + 2 : last;
            const struct token_kind *value_kind = &self->tokens.at[at].kind;
            struct slice value = TEXT("…");
            if (value_kind->kind == TOKEN_KIND_STR)
                value = format("{:?}", value_kind->str);
            else if (value_kind->kind == TOKEN_KIND_NUMBER)
                value = format("{}", value_kind->number);
            return parser_err(
                self, TEXT("syntax-expected-attr"),
                format("`{}:` is CSS's declaration; a line of `{}` is `attr=literal`: write `{}={}`", n,
                       owner, n, value),
                error);
        } else {
            struct slice found = parser_describe(kind);
            return parser_err(self, TEXT("syntax-expected-attr"),
                              format("expected `attr=literal` in `{}`, found {}", owner, found), error);
        }
        TRY(parser_check_property_owner(aname, aspan, owner, error));
        parser_bump(self);
        struct expr value = {};
        TRY(parser_attr_value(self, &value, error));
        TRY(parser_apply_physical_unit(self, value, &value, error));
        TRY(parser_unquoted_unit(self, aname, &value, error));
        // A `timeline`'s name is a constant too (LLP 1055.002 D2).
        bool timeline =
            slice_in(aname, "animation-timeline", "animationTimeline") && value.kind == EXPR_IDENT;
        if (!timeline && !(value.kind == EXPR_NUMBER || value.kind == EXPR_STR || value.kind == EXPR_BOOL)) {
            *error = (struct syntax_error){TEXT("contract-style-literal"),
                                           format("`{}` in `{}` must be a literal: a style is constant, and "
                                                  "a node's own attribute may compute",
                                                  aname, owner),
                                           aspan};
            return false;
        }
        parser_record_extent(self, aspan);
        PUSH(&attrs, ((struct ast_attr){aname, value, aspan, true}));
    }
    TRY(parser_item_end(self, error));
    *out = attrs;
    return true;
}

// parser.rs:1003-1054
bool parser_action(struct parser *self, struct slice comp_name, struct ast_action *out,
                   struct syntax_error *error) {
    struct syntax_span span = {};
    TRY(parser_expect_word(self, TEXT("action"), &span, error));
    struct slice name = {};
    TRY(parser_named_ident(self, span, &name, error));
    struct syntax_ast_param_list params = {};
    if (parser_eat_punct(self, TEXT("("))) {
        while (!parser_at_punct(self, TEXT(")"))) {
            struct slice_syntax_span_pair ident = {};
            TRY(parser_ident(self, &ident, error));
            struct slice pname = ident.first;
            struct syntax_span pspan = ident.second;
            EACH (p, params)
                if (slice_equal(p->name, pname))
                    return parser_duplicate(TEXT("action parameter"), pname, pspan, p->span, error);
            struct type_expr_option ty = {};
            if (parser_eat_punct(self, TEXT(":"))) {
                struct type_expr written = {};
                TRY(parser_type_expr(self, &written, error));
                struct refinement_target target = {REFINEMENT_TARGET_ACTION_PARAM,
                                                   .action_param = {comp_name, name, pname}};
                struct scalar_refinement_option refinement = {};
                TRY(parser_parse_optional_refinement(self, target, &refinement, error));
                ty = (struct type_expr_option){true, written};
            }
            PUSH(&params, {pname, ty, pspan});
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
        struct syntax_span close = {};
        TRY(parser_expect_punct(self, TEXT(")"), &close, error));
    }
    // @ref LLP 1035.005.000 D1 — the body is the one statement of effects.
    if (parser_at_ident(self, TEXT("writes")))
        return parser_err(
            self, TEXT("syntax-writes-clause"),
            format("`{}`'s effects are inferred from its body: delete the `writes` clause", name), error);
    struct requires_clause_list_stmt_list_pair body = {};
    TRY(parser_action_body(self, span, &body, error));
    *out = (struct ast_action){name, params, body.first, body.second, span};
    return true;
}

// parser.rs:1056-1068
bool parser_stmt(struct parser *self, struct syntax_span action, struct stmt *out,
                 struct syntax_error *error) {
    enum : size_t { MAX_STMT_DEPTH = 64 };
    if (self->stmt_depth >= MAX_STMT_DEPTH)
        return parser_err(self, TEXT("syntax-statement-depth"),
                          format("statements nest more than {} levels deep", MAX_STMT_DEPTH), error);
    self->stmt_depth++;
    bool result = parser_stmt_inner(self, action, out, error);
    self->stmt_depth--;
    return result;
}

// parser.rs:1070-1169
static bool parser_stmt_inner(struct parser *self, struct syntax_span action, struct stmt *out,
                              struct syntax_error *error) {
    if (parser_at_ident(self, TEXT("if")))
        return parser_stmt_if(self, action, out, error);
    if (parser_at_ident(self, TEXT("match")))
        return parser_stmt_match(self, action, out, error);
    if (parser_at_write(self))
        return parser_collection_write(self, action, out, error);
    // `send` is a keyword only where the send statement starts: `send`
    // then a name. Elsewhere (`send = x`, `send(x)`, a prop or state
    // named `send`) it is an ordinary name.
    if (parser_at_ident(self, TEXT("send")) && parser_peek2(self)->kind == TOKEN_KIND_IDENT) {
        struct syntax_span span = {};
        TRY(parser_expect_word(self, TEXT("send"), &span, error));
        struct slice target = {};
        TRY(parser_named_ident(self, span, &target, error));
        struct syntax_span equals = {};
        TRY(parser_expect_punct(self, TEXT("="), &equals, error));
        struct slice source = {};
        TRY(parser_parse_source_target(self, span, &source, error));
        struct syntax_span open = {};
        TRY(parser_expect_punct(self, TEXT("("), &open, error));
        struct expr_list args = {};
        TRY(parser_call_args(self, &args, error));
        if (slice_is(source, "commitTextRange"))
            TRY(parser_range_args(self, args, span, &args, error));
        struct expr_option key = {};
        TRY(parser_view_key(self, &key, error));
        TRY(parser_item_end(self, error));
        *out = (struct stmt){.kind = STMT_SEND, .send = {target, source, args, key, span}};
        return true;
    }
    // Resource verbs remain ordinary names in assignments and calls.
    if (parser_peek2(self)->kind == TOKEN_KIND_IDENT) {
        bool more = parser_at_ident(self, TEXT("more"));
        bool retry = parser_at_ident(self, TEXT("retry"));
        if (more || retry || parser_at_ident(self, TEXT("refresh"))) {
            struct syntax_span span = parser_bump(self);
            struct slice target = {};
            TRY(parser_named_ident(self, span, &target, error));
            TRY(parser_item_end(self, error));
            if (more)
                *out = (struct stmt){.kind = STMT_MORE, .more = {target, span}};
            else if (retry)
                *out = (struct stmt){.kind = STMT_RETRY, .retry = {target, span}};
            else
                *out = (struct stmt){.kind = STMT_REFRESH, .refresh = {target, span}};
            return true;
        }
    }
    // @ref LLP 1035.005.000 D2 — `let` starts a statement only before a
    // name, as `send` does; `let = x` assigns a state named `let`.
    if (parser_at_ident(self, TEXT("let")) && parser_peek2(self)->kind == TOKEN_KIND_IDENT) {
        parser_bump(self);
        struct slice_syntax_span_pair ident = {};
        TRY(parser_ident(self, &ident, error));
        struct syntax_span equals = {};
        TRY(parser_expect_punct(self, TEXT("="), &equals, error));
        struct expr value = {};
        TRY(parser_expr(self, &value, error));
        TRY(parser_item_end(self, error));
        *out = (struct stmt){.kind = STMT_LET, .let = {ident.first, value, ident.second}};
        return true;
    }
    struct slice_syntax_span_pair ident = {};
    TRY(parser_ident(self, &ident, error));
    struct slice name = ident.first;
    struct syntax_span span = ident.second;
    if (parser_eat_punct(self, TEXT("="))) {
        struct expr value = {};
        TRY(parser_expr(self, &value, error));
        parser_record_extent(self, span);
        TRY(parser_item_end(self, error));
        *out = (struct stmt){.kind = STMT_ASSIGN, .assign = {name, value, span}};
        return true;
    }
    if (slice_contains(name, TEXT("-")) && parser_eat_punct(self, TEXT("."))) {
        struct slice_syntax_span_pair part = {};
        TRY(parser_ident(self, &part, error));
        name = format("{}.{}", name, part.first);
    }
    if (parser_eat_punct(self, TEXT("("))) {
        struct expr_list args = {};
        TRY(parser_call_args(self, &args, error));
        TRY(parser_item_end(self, error));
        *out = (struct stmt){.kind = STMT_COMMAND, .command = {name, args, span}};
        return true;
    }
    // A bare name is most often a call of another action written without
    // its parentheses.
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind == TOKEN_KIND_NEWLINE || kind->kind == TOKEN_KIND_DEDENT || kind->kind == TOKEN_KIND_EOF
        || (kind->kind == TOKEN_KIND_PUNCT && slice_in(kind->punct, "}", ";"))) {
        *error = (struct syntax_error){TEXT("syntax-expected-statement"),
                                       format("write `{}()` to call the action or command `{}`; a name alone "
                                              "is not a statement (`{} = expr` "
                                              "assigns a state)",
                                              name, name, name),
                                       span};
        return false;
    }
    return parser_err(
        self, TEXT("syntax-expected-statement"),
        TEXT("expected `slot = expr`, `let name = expr`, a call of an action or command `name(args)`, "
             "`send mutation = source(args)`, `refresh resource`, `more resource`, `retry resource`, "
             "`if cond`, or `match option`"),
        error);
}

// parser.rs:1173-1181
bool parser_enter_view_site(struct parser *self, struct syntax_error *error) {
    // The compiler accepts at most 256 nested sites. Refuse before constructing
    // a deeper AST: all later compiler passes recursively walk this tree.
    if (self->view_depth >= 256)
        return parser_err(self, TEXT("syntax-view-depth"), TEXT("views nest more than 256 sites deep"),
                          error);
    self->view_depth++;
    return true;
}

// parser.rs:1183-1190
bool parser_node(struct parser *self, struct ast_node_list *out, struct syntax_error *error) {
    // Restore the caller's depth even if an `elif` entered more sites.
    size_t depth = self->view_depth;
    TRY(parser_enter_view_site(self, error));
    bool result = parser_node_inner(self, out, error);
    self->view_depth = depth;
    return result;
}

// parser.rs:1192-1299
bool parser_node_inner(struct parser *self, struct ast_node_list *out, struct syntax_error *error) {
    if (parser_at_slashdash(self))
        return parser_skip_slashdash_node(self, false, error);
    if (parser_at_punct(self, TEXT("@")))
        return parser_node_section(self, false, out, error);
    if (parser_at_punct(self, TEXT("?")))
        return parser_node_hole(self, out, error);
    if (parser_at_state(self))
        return parser_err(self, TEXT("syntax-state"),
                          TEXT("a state part (`:disabled`) goes under its node, before the node's children"),
                          error);
    struct syntax_span span = parser_peek(self)->span;
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind != TOKEN_KIND_IDENT) {
        struct slice found = format("expected a view node, found {}", parser_describe(kind));
        if (parser_at_punct(self, TEXT(":")))
            found = format(
                "{}; an element's `:` ends its own first line. After attributes on lines of their own, "
                "write its children on the next lines, indented like those attributes, with no `:` between",
                found);
        return parser_err(self, TEXT("syntax-expected-node"), found, error);
    }
    struct slice word = kind->ident;
    if (parser_at_continuation(self))
        return parser_err(
            self, TEXT("syntax-continuation-indent"),
            format("`{}=` continues an element's attributes only on a line indented deeper than the "
                   "element's; a child begins with a tag or component name",
                   word),
            error);
    const struct token_kind *after = parser_peek2(self);
    // @ref LLP 1035.005.000 D9 — `provide` is a component section;
    // the nested view form, whose scope was its subtree, is gone.
    if (slice_is(word, "provide")) {
        struct slice name = after->kind == TOKEN_KIND_IDENT ? after->ident : TEXT("name");
        return parser_err(self, TEXT("syntax-provide-in-view"),
                          format("`provide` is a component section, not a view node: write `provide` "
                                 "beside `props` and `inject`, with `{} = …` (or `{}` alone, "
                                 "for the value of that name) indented under it; it reaches the "
                                 "component's whole view",
                                 name, name),
                          error);
    }
    if (slice_is(word, "empty"))
        return parser_node_empty(self, span, out, error);
    if (slice_is(word, "with") && after->kind == TOKEN_KIND_IDENT && slice_is(after->ident, "style"))
        return parser_node_with_style(self, false, out, error);
    if (slice_is(word, "children"))
        return parser_node_children(self, span, out, error);
    if (slice_is(word, "if"))
        return parser_node_if(self, span, out, error);
    if (slice_is(word, "for"))
        return parser_node_for(self, span, out, error);
    // @ref LLP 1116.015 D1 — the view's former words, refused with the edit.
    if (slice_is(word, "when")) {
        parser_retired_view(self, span, TEXT("if"));
        return parser_node_if(self, span, out, error);
    }
    if (slice_is(word, "each")) {
        parser_retired_view(self, span, TEXT("for"));
        return parser_node_for(self, span, out, error);
    }
    if (slice_is(word, "match"))
        return parser_node_match(self, span, out, error);
    if (slice_in(word, "else", "case"))
        return parser_err(self, TEXT("syntax-stray-keyword"), names_stray(word), error);
    if (slice_in(word, "map", "filter") && after->kind == TOKEN_KIND_PUNCT && slice_is(after->punct, "("))
        return parser_err(
            self, TEXT("syntax-map-view"),
            format("`{}` makes a value, not view nodes: repeat children with `for x in xs key=x.id`", word),
            error);
    // `xs.map(x => …)` as a view line: the JSX habit, as a method call.
    if (after->kind == TOKEN_KIND_PUNCT && slice_is(after->punct, ".")
        && self->pos + 2 < self->tokens.count) {
        const struct token_kind *method = &self->tokens.at[self->pos + 2].kind;
        if (method->kind == TOKEN_KIND_IDENT && slice_in(method->ident, "map", "filter", "forEach"))
            return parser_err(
                self, TEXT("syntax-map-view"),
                format("`{}.map(…)` makes a value, not view nodes: repeat children with `for x in {} "
                       "key=x.id`",
                       word, word),
                error);
    }
    uint32_t first = slice_first(word);
    bool is_component = first != NONE && is_uppercase(first);
    if (is_component)
        return parser_node_use(self, word, span, out, error);
    return parser_node_element(self, word, span, out, error);
}

// parser.rs:1302-1315
struct slice parser_describe(const struct token_kind *k) {
    switch (k->kind) {
    case TOKEN_KIND_IDENT:
        return format("`{}`", k->ident);
    case TOKEN_KIND_NUMBER:
        return format("number {}", k->number);
    case TOKEN_KIND_UNIT:
        return format("unit `{}{}`", k->unit.value, k->unit.unit);
    case TOKEN_KIND_STR:
        return TEXT("a string");
    case TOKEN_KIND_TEMPLATE:
        return TEXT("a template string");
    case TOKEN_KIND_PUNCT:
        return format("`{}`", k->punct);
    case TOKEN_KIND_NEWLINE:
        return TEXT("end of line");
    case TOKEN_KIND_INDENT:
        return TEXT("an indented block");
    case TOKEN_KIND_DEDENT:
        return TEXT("the end of a block");
    case TOKEN_KIND_EOF:
        return TEXT("end of file");
    }
    UNREACHABLE("every token kind is listed");
}
