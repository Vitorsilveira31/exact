// contract/syntax/src/parser/vnext.rs
#include "../syntax.h"

// vnext.rs:824-831
struct slice_option parser_boolean_attr(const struct parser *self, struct slice tag) {
    (void)self;
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind != TOKEN_KIND_IDENT)
        return (struct slice_option){};
    struct slice word = kind->ident;
    if (slice_is(word, "autofocus"))
        return (struct slice_option){true, TEXT("autofocus")};
    if (slice_is(word, "multiple") && slice_is(tag, "select"))
        return (struct slice_option){true, TEXT("multiple")};
    if (slice_is(word, "cluster") && slice_is(tag, "map-points"))
        return (struct slice_option){true, TEXT("cluster")};
    return (struct slice_option){};
}

// vnext.rs:834-853
struct ast_node parser_wrap_for_empty(const struct parser *self, struct expr list, struct ast_node each_node,
                                      struct ast_node_list empty_body, struct syntax_span span) {
    (void)self;
    struct expr length = {EXPR_CALL, .call = {TEXT("length"), LIST_OF(struct expr_list, list), span}};
    struct expr zero = {EXPR_NUMBER, .number = {0.0, span}};
    struct expr cond = {EXPR_BINARY, .binary = {BIN_OP_EQ, BOX(length), BOX(zero), span}};
    return (struct ast_node){.kind = AST_NODE_WHEN,
                             .when = {.tag = 0,
                                      .cond = cond,
                                      .then = empty_body,
                                      .otherwise = LIST_OF(struct ast_node_list, each_node),
                                      .span = span}};
}

// vnext.rs:856-867
bool parser_parse_view_let_header(struct parser *self, bool in_braces,
                                  struct slice_expr_syntax_span_triple *out, struct syntax_error *error) {
    parser_next(self); // `let`
    struct slice_syntax_span_pair id = {};
    TRY(parser_ident(self, &id, error));
    struct syntax_span equals;
    TRY(parser_expect_punct(self, TEXT("="), &equals, error));
    struct expr val = {};
    TRY(parser_expr(self, &val, error));
    if (in_braces)
        parser_eat_punct(self, TEXT(";"));
    else
        TRY(parser_newline(self, error));
    *out = (struct slice_expr_syntax_span_triple){id.first, val, id.second};
    return true;
}

// vnext.rs:871-923
bool parser_node_section(struct parser *self, bool in_braces, struct ast_node_list *out,
                         struct syntax_error *error) {
    (void)in_braces;
    struct syntax_span at_span;
    TRY(parser_expect_punct(self, TEXT("@"), &at_span, error));
    struct slice_syntax_span_pair name = {};
    TRY(parser_ident(self, &name, error));
    struct slice sec_name = name.first;
    struct syntax_span span = at_span;
    span.end_col = name.second.end_col;
    struct ast_attr_list attrs = {};
    if (parser_at_punct(self, TEXT("("))) {
        struct expr_list dummy_pos = {};
        TRY(parser_parse_paren_element_args(self, sec_name, &dummy_pos, &attrs, error));
    }
    struct expr_option when = {};
    if (parser_at_ident(self, TEXT("when"))) {
        parser_next(self);
        TRY(parser_expr(self, &when.value, error));
        when.some = true;
    }
    // Inline `for` directly after `@rows` or `@grid(...)`:
    // `@grid(columns=2) for p in items key=p.id:`
    struct ast_node_list body = {};
    if (parser_at_ident(self, TEXT("for"))) {
        struct syntax_span fspan = parser_peek(self)->span;
        TRY(parser_node_for(self, fspan, &body, error));
    } else if (parser_at_punct(self, TEXT("{"))) {
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `{ ... }` sections were retired in Contract Slate v1: use a trailing `:` and an "
                 "indented body"),
            error);
    } else {
        bool colon = parser_eat_block_colon(self);
        TRY(parser_newline(self, error));
        TRY(parser_view_block(self, &body, error));
        if (!colon && body.count == 0 && attrs.count == 0 && !when.some) {
            PUSH(out, ((struct ast_node){.kind = AST_NODE_SLOT, .slot = {{true, sec_name}, span}}));
            return true;
        }
    }
    PUSH(out, ((struct ast_node){
                  .kind = AST_NODE_SECTION,
                  .section = {.name = sec_name, .attrs = attrs, .when = when, .body = body, .span = span}}));
    return true;
}

// vnext.rs:926-942
bool parser_node_with_style(struct parser *self, bool _in_braces, struct ast_node_list *out,
                            struct syntax_error *error) {
    (void)_in_braces;
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("with"), &span, error));
    struct syntax_span style_span;
    TRY(parser_expect_word(self, TEXT("style"), &style_span, error));
    struct expr_list positional = {};
    struct ast_attr_list attrs = {};
    TRY(parser_parse_paren_element_args(self, TEXT("view"), &positional, &attrs, error));
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `with style(...) { ... }` was retired in Contract Slate v1: write `with "
                 "style(...):` with an indented body"),
            error);
    TRY(parser_eat_block_colon_newline(self, error));
    struct ast_node_list body = {};
    TRY(parser_view_block(self, &body, error));
    PUSH(out, ((struct ast_node){.kind = AST_NODE_WITH_STYLE, .with_style = {attrs, body, span}}));
    return true;
}

// vnext.rs:946-994
bool parser_finalize_element(struct parser *self, struct slice word, bool paren_touching,
                             struct syntax_span span, struct expr_list positional, struct ast_attr_list attrs,
                             struct ast_node_list *children, struct ast_node_list *out,
                             struct syntax_error *error) {
    if (!(slice_is(word, "a") && !paren_touching && positional.count == 0 && attrs.count == 0
          && children->count == 0))
        word = vnext_canonical_html_tag(word);
    if (slice_in(word, "button", "link", "summary") && positional.count == 1) {
        if (self->view_depth >= 256)
            return parser_err(self, TEXT("syntax-view-depth"), TEXT("views nest more than 256 sites deep"),
                              error);
        struct expr first = positional.at[0];
        REMOVE(&positional, 0, 1);
        INSERT(children, 0,
               ((struct ast_node){.kind = AST_NODE_ELEMENT,
                                  .element = {.tag = TEXT("text"),
                                              .positional = LIST_OF(struct expr_list, first),
                                              .span = span}}));
    }
    struct slice tag;
    TRY(view_heading_tag(word, span, &attrs, &tag, error));
    TRY(states_check_children(attrs, *children, error));
    parser_record_extent(self, span);
    PUSH(out, ((struct ast_node){.kind = AST_NODE_ELEMENT,
                                 .element = {.tag = tag,
                                             .positional = positional,
                                             .attrs = attrs,
                                             .children = TAKE(children),
                                             .span = span,
                                             .instance = 0}}));
    return true;
}

// vnext.rs:997-1029
bool parser_parse_component_call_args(struct parser *self, struct ast_attr_list *out,
                                      struct syntax_error *error) {
    *out = (struct ast_attr_list){};
    while (!parser_at_punct(self, TEXT(")")) && parser_peek_kind(self)->kind != TOKEN_KIND_EOF) {
        bool disabled = false;
        if (parser_at_slashdash(self)) {
            parser_next(self);
            parser_next(self);
            disabled = true;
        }
        struct slice_syntax_span_pair field = {};
        TRY(parser_field_name(self, &field, error));
        struct slice name = field.first;
        struct syntax_span span = field.second;
        struct expr value = {};
        if (parser_eat_punct(self, TEXT("="))) {
            struct expr parsed = {};
            TRY(parser_expr(self, &parsed, error));
            TRY(parser_apply_physical_unit(self, parsed, &value, error));
        } else {
            // Prop shorthand: `ProductCard(card, testId, open)` => `card=card, ...`
            value = (struct expr){EXPR_IDENT, .ident = {name, span}};
        }
        if (!disabled)
            PUSH(out, ((struct ast_attr){.name = name, .value = value, .span = span, .written = true}));
        if (!parser_eat_punct(self, TEXT(",")))
            break;
    }
    struct syntax_span close;
    TRY(parser_expect_punct(self, TEXT(")"), &close, error));
    return true;
}

// vnext.rs:1033-1079
bool parser_parse_component_inline_params(struct parser *self, struct slice comp_name,
                                          struct syntax_ast_param_list *out, struct syntax_error *error) {
    *out = (struct syntax_ast_param_list){};
    if (!parser_eat_punct(self, TEXT("(")))
        return true;
    while (!parser_at_punct(self, TEXT(")")) && parser_peek_kind(self)->kind != TOKEN_KIND_EOF) {
        // Optional `@slot?: view` named slot declaration inside inline header.
        if (parser_eat_punct(self, TEXT("@"))) {
            struct slice_syntax_span_pair slot = {};
            TRY(parser_ident(self, &slot, error));
            bool required = !parser_eat_punct(self, TEXT("?"));
            if (parser_eat_punct(self, TEXT(":"))) {
                struct slice_syntax_span_pair view_type = {};
                TRY(parser_ident(self, &view_type, error));
            }
            v_next_syntax_declare_slot(name_spans_vnext_mut(&self->names), comp_name, slot.first, required);
            if (!parser_eat_punct(self, TEXT(",")))
                break;
            continue;
        }
        struct slice_syntax_span_pair id = {};
        TRY(parser_ident(self, &id, error));
        struct slice pname = id.first;
        struct syntax_span pspan = id.second;
        struct syntax_span colon;
        TRY(parser_expect_punct(self, TEXT(":"), &colon, error));
        struct type_expr ty = {};
        TRY(parser_type_expr(self, &ty, error));
        struct scalar_refinement_option refinement = {};
        struct refinement_target target = {.kind = REFINEMENT_TARGET_PROP,
                                           .prop = {.component = comp_name, .prop = pname}};
        TRY(parser_parse_optional_refinement(self, target, &refinement, error));
        if (parser_eat_punct(self, TEXT("="))) {
            struct expr default_expr = {};
            TRY(parser_expr(self, &default_expr, error));
            slice_slice_pair_expr_map_put(&name_spans_vnext_mut(&self->names)->prop_defaults,
                                          (struct slice_slice_pair){comp_name, pname}, default_expr);
        }
        PUSH(out, ((struct syntax_ast_param){.name = pname, .ty = {true, ty}, .span = pspan}));
        if (!parser_eat_punct(self, TEXT(",")))
            break;
    }
    struct syntax_span close;
    TRY(parser_expect_punct(self, TEXT(")"), &close, error));
    return true;
}

// vnext.rs:1082-1148
bool parser_parse_directional_member(struct parser *self, struct ast_component *c, struct slice kw,
                                     struct syntax_error *error) {
    struct syntax_span span = parser_next(self).span;
    if (slice_is(kw, "in-out")) {
        *error = (struct syntax_error){TEXT("syntax-no-two-way-binding"),
                                       TEXT("`in-out` two-way bindings violate single-owner state: declare "
                                            "`in` prop plus an `event` callback "
                                            "instead"),
                                       span};
        return false;
    }
    if (slice_is(kw, "in")) {
        struct slice_syntax_span_pair id = {};
        TRY(parser_ident(self, &id, error));
        struct slice pname = id.first;
        struct syntax_span pspan = id.second;
        struct syntax_span colon;
        TRY(parser_expect_punct(self, TEXT(":"), &colon, error));
        struct type_expr ty = {};
        TRY(parser_type_expr(self, &ty, error));
        struct scalar_refinement_option refinement = {};
        struct refinement_target target = {.kind = REFINEMENT_TARGET_PROP,
                                           .prop = {.component = c->name, .prop = pname}};
        TRY(parser_parse_optional_refinement(self, target, &refinement, error));
        if (parser_eat_punct(self, TEXT("="))) {
            struct expr def = {};
            TRY(parser_expr(self, &def, error));
            slice_slice_pair_expr_map_put(&name_spans_vnext_mut(&self->names)->prop_defaults,
                                          (struct slice_slice_pair){c->name, pname}, def);
        }
        TRY(parser_item_end(self, error));
        PUSH(&c->props, ((struct syntax_ast_param){.name = pname, .ty = {true, ty}, .span = pspan}));
        return true;
    }
    if (slice_is(kw, "event")) {
        struct slice_syntax_span_pair id = {};
        TRY(parser_ident(self, &id, error));
        struct slice ename = id.first;
        struct syntax_span espan = id.second;
        struct syntax_span open;
        TRY(parser_expect_punct(self, TEXT("("), &open, error));
        struct type_expr_list param_tys = {};
        while (!parser_at_punct(self, TEXT(")")) && parser_peek_kind(self)->kind != TOKEN_KIND_EOF) {
            if (parser_peek_kind(self)->kind == TOKEN_KIND_IDENT
                && parser_peek2(self)->kind == TOKEN_KIND_PUNCT && slice_is(parser_peek2(self)->punct, ":")) {
                parser_next(self);
                parser_next(self);
            }
            struct type_expr param = {};
            TRY(parser_type_expr(self, &param, error));
            PUSH(&param_tys, param);
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
        struct syntax_span close;
        TRY(parser_expect_punct(self, TEXT(")"), &close, error));
        TRY(parser_item_end(self, error));
        struct type_expr action = {.kind = TYPE_EXPR_ACTION,
                                   .action = {.params = {true, param_tys}, .span = espan}};
        PUSH(&c->props, ((struct syntax_ast_param){.name = ename, .ty = {true, action}, .span = espan}));
        return true;
    }
    if (slice_is(kw, "out")) {
        *error = (struct syntax_error){TEXT("syntax-no-out-member"),
                                       TEXT("`out` has been retired: use `derive` for internal computed "
                                            "values, or an `event` / `action(...)` "
                                            "callback prop to notify a parent"),
                                       span};
        return false;
    }
    UNREACHABLE("parser_parse_directional_member: other keyword");
}
