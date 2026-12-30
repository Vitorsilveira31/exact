// contract/syntax/src/parser/component.rs
#include "../syntax.h"

// component.rs:425-474
bool parser_member(struct parser *self, struct ast_component *c, struct slice w, struct syntax_error *error) {
    if (slice_in(w, "state", "derive")) {
        struct syntax_span span = parser_bump(self);
        struct slice name;
        TRY(parser_named_ident(self, span, &name, error));
        // @ref LLP 1116.015 D2 — `state x: T = …` declares the type.
        struct type_expr_option declared = {};
        if (slice_is(w, "state") && parser_eat_punct(self, TEXT(":"))) {
            struct type_expr ty;
            TRY(parser_type_expr(self, &ty, error));
            struct refinement_target target = {REFINEMENT_TARGET_STATE, .state = {c->name, name}};
            struct scalar_refinement_option refinement = {};
            TRY(parser_parse_optional_refinement(self, target, &refinement, error));
            declared = (struct type_expr_option){true, ty};
        } else {
            TRY(parser_type_annotation(self, w, name, TEXT(":"), error));
        }
        struct syntax_span equals;
        TRY(parser_expect_punct(self, TEXT("="), &equals, error));
        TRY(parser_on_its_line(self, w, error));
        struct expr expr;
        TRY(parser_expr(self, &expr, error));
        bool none = expr.kind == EXPR_NONE;
        TRY(parser_type_annotation(self, w, name, none ? TEXT("as none") : TEXT("as"), error));
        struct syntax_span_option persist = {};
        TRY(parser_persist_word(self, w, name, &persist, error));
        TRY(parser_item_end(self, error));
        if (persist.some)
            PUSH(&c->persist, {name, persist.value});
        if (declared.some)
            expr = (struct expr){EXPR_TYPED, .typed = {BOX(expr), declared.value, span}};
        struct ast_binding b = {name, expr, span};
        if (slice_is(w, "state"))
            PUSH(&c->states, b);
        else
            PUSH(&c->derives, b);
    } else if (slice_is(w, "resource")) {
        struct resource_decl r;
        TRY(parser_resource(self, &r, error));
        PUSH(&c->resources, r);
    } else if (slice_is(w, "mutation")) {
        struct mutation_decl m;
        TRY(parser_mutation(self, &c->actions, &m, error));
        PUSH(&c->mutations, m);
    } else if (slice_is(w, "action")) {
        struct ast_action a;
        TRY(parser_action(self, c->name, &a, error));
        PUSH(&c->actions, a);
    } else if (slice_is(w, "task")) {
        struct task t;
        TRY(parser_task(self, &t, error));
        PUSH(&c->tasks, t);
    } else if (slice_is(w, "tool")) {
        TRY(parser_tool(self, c, error));
    } else {
        struct sequence s;
        TRY(parser_sequence(self, &s, error));
        PUSH(&c->sequences, s);
    }
    return true;
}

// component.rs:479-506
void parser_skip_member(struct parser *self, size_t start) {
    size_t failed = self->pos;
    size_t depth = 0;
    size_t i = start;
    while (i < self->tokens.count) {
        enum token_kind_kind kind = self->tokens.at[i].kind.kind;
        if (kind == TOKEN_KIND_EOF)
            break;
        if (kind == TOKEN_KIND_INDENT)
            depth++;
        else if (kind == TOKEN_KIND_DEDENT && depth == 0)
            break;
        else if (kind == TOKEN_KIND_DEDENT)
            depth--;
        else if (kind != TOKEN_KIND_NEWLINE && depth == 0 && i > start && i >= failed) {
            enum token_kind_kind before = self->tokens.at[i - 1].kind.kind;
            if (before == TOKEN_KIND_NEWLINE || before == TOKEN_KIND_DEDENT)
                break;
        }
        i++;
    }
    self->pos = i;
    parser_refresh_last_content(self);
}
