// contract/syntax/src/parser/component.rs
#include "../syntax.h"

static bool parser_component_body(struct parser *self, struct slice keyword, struct ast_component *out,
                                  struct syntax_error *error);

// The `props` or `inject` list of a component, gathered by `parser_block_or_brace`.
struct component_params_collect {
    bool is_props;
    struct slice comp_name;
    struct syntax_ast_param_list list;
};

// The `provide` or `slot` bindings of a component, gathered by `parser_block_or_brace`.
struct component_bindings_collect {
    struct ast_binding_list list;
};

// A member of a `/-` slashdash item, read but not kept. `context` is the component.
static bool component_discard_props_item(void *context, struct parser *p, struct syntax_error *error) {
    (void)context;
    struct slice_syntax_span_pair name;
    if (!parser_ident(p, &name, error))
        return false;
    struct syntax_span colon;
    if (!parser_expect_punct(p, TEXT(":"), &colon, error))
        return false;
    struct type_expr ty;
    if (!parser_type_expr(p, &ty, error))
        return false;
    if (parser_eat_punct(p, TEXT("="))) {
        struct expr value;
        if (!parser_expr(p, &value, error))
            return false;
    }
    return parser_item_end(p, error);
}

// component.rs:110-147
static bool component_discard_member(void *context, struct parser *p, struct syntax_error *error) {
    const struct ast_component *c = context;
    struct ast_component dummy = ast_component_clone(c);
    const struct token_kind *k = parser_peek_kind(p);
    if (k->kind != TOKEN_KIND_IDENT)
        return parser_err(p, TEXT("syntax-expected-section"), TEXT("expected a component member after `/-`"),
                          error);
    struct slice w = k->ident;
    if (slice_in(w, "state", "derive", "resource", "mutation", "action", "task", "sequence", "tool"))
        return parser_member(p, &dummy, w, error);
    if (slice_is(w, "fragment"))
        return parser_parse_fragment_member(p, dummy.name, error);
    if (slice_is(w, "chrome"))
        return parser_parse_chrome_member(p, dummy.name, error);
    if (slice_is(w, "query")) {
        struct ast_binding binding;
        return parser_parse_query_member(p, &binding, error);
    }
    if (slice_in(w, "in", "in-out", "event", "out"))
        return parser_parse_directional_member(p, &dummy, w, error);
    if (slice_in(w, "props", "inject")) {
        parser_bump(p);
        return parser_block_or_brace(p, component_discard_props_item, nullptr, error);
    }
    parser_skip_member(p, p->pos);
    return true;
}

// One `name: type = default` line of a `props` or `inject` block.
static bool component_params_item(void *context, struct parser *p, struct syntax_error *error) {
    struct component_params_collect *ctx = context;
    struct slice_syntax_span_pair name;
    if (!parser_ident(p, &name, error))
        return false;
    struct syntax_span colon;
    if (!parser_expect_punct(p, TEXT(":"), &colon, error))
        return false;
    struct type_expr ty;
    if (!parser_type_expr(p, &ty, error))
        return false;
    if (ctx->is_props) {
        struct refinement_target target = {REFINEMENT_TARGET_PROP, .prop = {ctx->comp_name, name.first}};
        struct scalar_refinement_option refinement;
        if (!parser_parse_optional_refinement(p, target, &refinement, error))
            return false;
    }
    if (parser_eat_punct(p, TEXT("="))) {
        struct expr def;
        if (!parser_expr(p, &def, error))
            return false;
        struct slice_slice_pair key = {ctx->comp_name, name.first};
        slice_slice_pair_expr_map_put(&name_spans_vnext_mut(&p->names)->prop_defaults, key, def);
    }
    if (!parser_item_end(p, error))
        return false;
    struct syntax_ast_param param = {.name = name.first, .ty = {true, ty}, .span = name.second};
    if (!p->disabled)
        PUSH(&ctx->list, param);
    return true;
}

// One `name` or `name = expr` line of a `provide` or `slot` block.
static bool component_bindings_item(void *context, struct parser *p, struct syntax_error *error) {
    struct component_bindings_collect *ctx = context;
    size_t start = p->pos;
    struct slice_syntax_span_pair ident;
    if (!parser_ident(p, &ident, error))
        return false;
    struct slice name = ident.first;
    struct syntax_span span = ident.second;
    struct expr expr;
    if (parser_eat_punct(p, TEXT("="))) {
        if (!parser_expr(p, &expr, error))
            return false;
    } else {
        expr = (struct expr){EXPR_IDENT, .ident = {name, span}};
        parser_record_expression(p, start, &expr);
    }
    if (!parser_item_end(p, error))
        return false;
    struct ast_binding binding = {.name = name, .expr = expr, .span = span};
    if (!p->disabled)
        PUSH(&ctx->list, binding);
    return true;
}

// Whether `w`, at the start of a line, declares a section of a component's body.
static bool component_is_section(const struct parser *self, struct slice w) {
    if (slice_is(w, "slot"))
        return parser_peek2(self)->kind != TOKEN_KIND_IDENT;
    return slice_in(w, "bind", "props", "inject", "provide", "view", "params", "parts");
}

// component.rs:12-33
bool parser_component(struct parser *self, struct ast_component *out, struct syntax_error *error) {
    size_t from = self->hidden.count;
    struct ast_component c = {};
    if (!parser_component_body(self, TEXT("component"), &c, error))
        return false;
    if (!c.members.lines.count) {
        uint32_t last = c.span.line;
        for (size_t i = self->pos; i-- > 0;) {
            const struct lexer_token *t = &self->tokens.at[i];
            if (t->kind.kind != TOKEN_KIND_NEWLINE && t->kind.kind != TOKEN_KIND_INDENT
                && t->kind.kind != TOKEN_KIND_DEDENT && t->kind.kind != TOKEN_KIND_EOF) {
                last = t->span.line;
                break;
            }
        }
        for (size_t i = from; i < self->hidden.count; i++)
            self->hidden.at[i].lines = (struct u32_u32_pair_option){true, {c.span.line, last}};
    }
    *out = c;
    return true;
}

// component.rs:37-39
bool parser_members_block(struct parser *self, struct ast_component *out, struct syntax_error *error) {
    return parser_component_body(self, TEXT("members"), out, error);
}

// component.rs:41-422
static bool parser_component_body(struct parser *self, struct slice keyword, struct ast_component *out,
                                  struct syntax_error *error) {
    struct cst_mark_option cm = parser_mark(self);
    bool block = slice_is(keyword, "members");
    struct syntax_span span;
    if (!parser_expect_word(self, keyword, &span, error))
        return false;
    // Reset with each top-level declaration.
    self->in_block = block;
    struct slice name;
    if (!parser_named_ident(self, span, &name, error))
        return false;
    struct syntax_ast_param_list inline_props = {};
    if (!block && !parser_parse_component_inline_params(self, name, &inline_props, error))
        return false;
    bool has_inline_slots = false;
    const struct v_next_syntax *vnext = name_spans_vnext(&self->names);
    if (vnext) {
        struct named_slot_list *slots = slice_named_slot_list_map_get(vnext->named_slots, name);
        has_inline_slots = slots && slots->count > 0;
    }
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `{ ... }` component bodies were retired in Contract Slate v1: write `component "
                 "Name:` with an indented body"),
            error);
    if (!parser_eat_block_colon_newline(self, error))
        return false;
    struct ast_component c = {.name = name, .props = inline_props, .slot = has_inline_slots, .span = span};
    if (parser_peek_kind(self)->kind != TOKEN_KIND_INDENT)
        return parser_err(self, TEXT("syntax-empty-component"), TEXT("a component needs a body"), error);
    parser_bump(self);
    struct slice_slice_syntax_span_triple_option binding = {};
    struct slice_syntax_span_pair_list sections = {};
    for (;;) {
        const struct token_kind *k = parser_peek_kind(self);
        if (k->kind == TOKEN_KIND_DEDENT) {
            parser_bump(self);
            break;
        }
        if (k->kind == TOKEN_KIND_EOF)
            break;
        if (k->kind == TOKEN_KIND_NEWLINE || (k->kind == TOKEN_KIND_PUNCT && slice_is(k->punct, ";"))) {
            parser_bump(self);
            continue;
        }
        if (k->kind == TOKEN_KIND_PUNCT && slice_is(k->punct, "/-")) {
            struct cst_mark_option sm = parser_mark(self);
            parser_bump(self);
            if (!parser_discarding_unit(self, component_discard_member, &c, error))
                return false;
            parser_finish(self, sm, SYNTAX_KIND_SLASHDASH_ITEM);
            continue;
        }
        if (k->kind == TOKEN_KIND_IDENT) {
            struct slice w = k->ident;
            bool section = component_is_section(self, w);
            if (block && (section || slice_is(w, "members")))
                return parser_err(self, TEXT("syntax-members-section"),
                                  format("a `members` block holds `state`, `derive`, `resource`, "
                                         "`mutation`, `action`, `task` and `sequence`; write `{}` in "
                                         "the component's own body",
                                         w),
                                  error);
            if (section) {
                struct syntax_span section_span = parser_peek(self)->span;
                EACH (s, sections)
                    if (slice_equal(s->first, w))
                        return parser_duplicate(TEXT("component section"), w, section_span, s->second, error);
                struct slice_syntax_span_pair entry = {w, section_span};
                PUSH(&sections, entry);
            }
            if (slice_is(w, "bind")) {
                struct syntax_span bind_span = parser_bump(self);
                struct slice_syntax_span_pair value;
                if (!parser_ident(self, &value, error))
                    return false;
                struct syntax_span equals;
                if (!parser_expect_punct(self, TEXT("="), &equals, error))
                    return false;
                struct slice_syntax_span_pair edit;
                if (!parser_ident(self, &edit, error))
                    return false;
                if (!parser_newline(self, error))
                    return false;
                binding = (struct slice_slice_syntax_span_triple_option){
                    true, {value.first, edit.first, bind_span}};
            } else if (slice_in(w, "props", "inject")) {
                bool is_props = slice_is(w, "props");
                parser_bump(self);
                struct component_params_collect ctx = {.is_props = is_props, .comp_name = c.name};
                if (!parser_block_or_brace(self, component_params_item, &ctx, error))
                    return false;
                if (is_props)
                    EXTEND(&c.props, ctx.list);
                else
                    c.injects = ctx.list;
            } else if (slice_in(w, "provide", "slot")) {
                // @ref LLP 1035.005.000 D9 — one binding per line; a bare name provides the in-scope value
                // of that name.
                bool slot = slice_is(w, "slot");
                parser_bump(self);
                if (slot) {
                    c.slot = true;
                    if (parser_peek_kind(self)->kind == TOKEN_KIND_IDENT) {
                        struct slice_syntax_span_pair slot_name;
                        if (!parser_ident(self, &slot_name, error))
                            return false;
                        v_next_syntax_declare_slot(name_spans_vnext_mut(&self->names), c.name,
                                                   slot_name.first, false);
                        if (!parser_newline(self, error))
                            return false;
                        continue;
                    }
                    c.unnamed_slot = true;
                    if (!parser_at_punct(self, TEXT(":")) && !parser_at_punct(self, TEXT("{"))
                        && parser_peek2(self)->kind != TOKEN_KIND_INDENT) {
                        if (!parser_newline(self, error))
                            return false;
                        continue;
                    }
                }
                struct ast_binding_list *bindings = slot ? &c.exposes : &c.provides;
                struct component_bindings_collect ctx = {};
                if (!parser_block_or_brace(self, component_bindings_item, &ctx, error))
                    return false;
                struct slice_syntax_span_map provided = {};
                EACH (b, ctx.list) {
                    const struct syntax_span *first = slice_syntax_span_map_get(provided, b->name);
                    if (first)
                        return parser_duplicate(TEXT("provided name"), b->name, b->span, *first, error);
                    slice_syntax_span_map_put(&provided, b->name, b->span);
                    PUSH(bindings, *b);
                }
            } else if (slice_is(w, "in")) {
                if (!parser_parse_directional_member(self, &c, TEXT("in"), error))
                    return false;
            } else if (slice_is(w, "in-out")) {
                if (!parser_parse_directional_member(self, &c, TEXT("in-out"), error))
                    return false;
            } else if (slice_is(w, "event")) {
                if (!parser_parse_directional_member(self, &c, TEXT("event"), error))
                    return false;
            } else if (slice_is(w, "out")) {
                if (!parser_parse_directional_member(self, &c, TEXT("out"), error))
                    return false;
            } else if (slice_is(w, "fragment")) {
                if (!parser_parse_fragment_member(self, c.name, error))
                    return false;
            } else if (slice_is(w, "chrome")) {
                if (!parser_parse_chrome_member(self, c.name, error))
                    return false;
            } else if (slice_is(w, "query")) {
                struct ast_binding query;
                if (!parser_parse_query_member(self, &query, error))
                    return false;
                PUSH(&c.derives, query);
            } else if (slice_is(w, "members")) {
                // @ref LLP 1091.002 D1 — the loader splices the file's members in where this line stands.
                struct syntax_span members_span = parser_bump(self);
                const struct token_kind *path_kind = parser_peek_kind(self);
                if (path_kind->kind != TOKEN_KIND_STR)
                    return parser_err(self, TEXT("syntax-expected-path"),
                                      TEXT("expected the members file's path in quotes, like `members "
                                           "\"./composer.contract\"`"),
                                      error);
                struct slice path = path_kind->str;
                parser_bump(self);
                if (!parser_newline(self, error))
                    return false;
                struct splice at = splice_after(&c);
                struct members_line line = {path, at, members_span};
                PUSH(&c.members.lines, line);
            } else if (slice_is(w, "params")) {
                if (!parser_params_section(self, &c.params.list, error))
                    return false;
            } else if (slice_is(w, "parts")) {
                if (!parser_parts_section(self, &c.anatomy.parts, error))
                    return false;
            } else if (slice_is(w, "view")) {
                parser_bump(self);
                if (parser_at_punct(self, TEXT("{")))
                    return parser_err(
                        self, TEXT("syntax-legacy-brace-block"),
                        TEXT("braced `view { ... }` was retired in Contract Slate v1: write `view:` "
                             "with an indented body"),
                        error);
                if (!parser_eat_block_colon_newline(self, error))
                    return false;
                if (!parser_view_block(self, &c.view, error))
                    return false;
                // `part=` is the anatomy's, never a node's (LLP 1139 D2).
                c.anatomy.marks = anatomy_take_marks(&c.view);
            } else if (slice_in(w, "always", "after", "never")) {
                struct property_decl decl;
                if (!parser_property_decl(self, &decl, error))
                    return false;
                PUSH(&c.properties, decl);
            } else if (slice_is(w, "requires")) {
                struct requires_clause clause;
                if (!parser_requires_clause(self, &clause, error))
                    return false;
                PUSH(&c.requires, clause);
            } else if (slice_in(w, "state", "derive", "resource", "mutation", "action", "task", "sequence",
                                "tool")) {
                size_t start = self->pos;
                struct syntax_error member_error;
                if (!parser_member(self, &c, w, &member_error)) {
                    if (!self->recover) {
                        *error = member_error;
                        return false;
                    }
                    if (start + 1 < self->tokens.count
                        && self->tokens.at[start + 1].kind.kind == TOKEN_KIND_IDENT) {
                        struct hidden h = {
                            .name = self->tokens.at[start + 1].kind.ident,
                            .kind = w,
                            .component = {true, c.name},
                        };
                        PUSH(&self->hidden, h);
                    }
                    PUSH(&self->recovered, member_error);
                    parser_skip_member(self, start);
                }
            } else if (slice_is(w, "contract")) {
                // @ref LLP 1035.005.000 D8 — accepted assertion text that compiled to nothing promised
                // more than a comment.
                return parser_err(
                    self, TEXT("syntax-contract-block"),
                    TEXT("a component's `contract` section is not part of Contract: write the assertions "
                         "as `test` blocks in `app.test.contract`"),
                    error);
            } else if (slice_in(w, "timer", "interval")) {
                size_t end = self->tokens.count;
                for (size_t i = self->pos; i < self->tokens.count; i++) {
                    if (self->tokens.at[i].kind.kind == TOKEN_KIND_NEWLINE) {
                        end = i;
                        break;
                    }
                }
                return parser_err(self, TEXT("syntax-unknown-section"),
                                  names_timer_hint(w, SUBLIST(self->tokens, self->pos + 1, end)), error);
            } else {
                return parser_err(self, TEXT("syntax-unknown-section"),
                                  format("unknown section `{}`{}", w, names_section_hint(w)), error);
            }
            continue;
        }
        // A one-line declaration continued on an indented line (a resource's `else` under it).
        if (k->kind == TOKEN_KIND_INDENT && parser_peek2(self)->kind == TOKEN_KIND_IDENT
            && slice_in(parser_peek2(self)->ident, "else", "then", "refreshes", "as")) {
            struct slice w = parser_peek2(self)->ident;
            struct slice example =
                slice_is(w, "else")
                    ? TEXT(" (like `resource tasks = loadTasks() as shape Task[] else empty()`)")
                    : TEXT("");
            return parser_err(
                self, TEXT("syntax-expected-section"),
                format("`{} …` is indented under the line above, and a declaration is one line: join "
                       "them{}",
                       w, example),
                error);
        }
        struct slice found = parser_describe(k);
        struct ast_component_syntax_error_result_option continued =
            parser_continued_expression_ast_component(self, TEXT("syntax-expected-section"));
        if (continued.some) {
            if (!continued.value.ok) {
                *error = continued.value.error;
                return false;
            }
            *out = continued.value.value;
            return true;
        }
        return parser_err(self, TEXT("syntax-expected-section"),
                          format("expected a section, found {}", found), error);
    }
    if (binding.some) {
        struct binding_pair pair;
        if (!ast_component_binding_pair(&c, binding.value.first, binding.value.second, binding.value.third,
                                        &pair, error))
            return false;
        c.binding = BOX(pair);
    }
    parser_finish(self, cm, SYNTAX_KIND_COMPONENT_DECL);
    *out = c;
    return true;
}
