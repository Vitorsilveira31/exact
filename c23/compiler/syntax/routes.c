// contract/syntax/src/routes.rs
#include "syntax.h"

static struct route_param_kind_ast routes_parse_param_kind(struct slice name);

// routes.rs:26-95
// Check each body once, including unused fragments. A call may precede its declaration.
bool routes_expansion_check(struct routes_expansion *self, struct routes_line_list lines,
                            struct syntax_span_option mount, size_t depth, struct syntax_error *error) {
    EACH (line, lines) {
        switch (line->kind) {
        case ROUTES_LINE_ROUTE: {
            struct route_decl *row = line->route.row;
            if (self->active.count) {
                if (row->tab || row->notfound || slice_starts(row->pattern, TEXT("/"))
                    || !row->pattern.length) {
                    struct slice at = {};
                    if (mount.some)
                        at = format(" mounted at {}", syntax_span_text(mount.value));
                    *error = routes_syntax_err(TEXT("syntax-expected"),
                                               format("use a relative child pattern in the fragment{}", at),
                                               row->span);
                    return false;
                }
                if (!mount.some)
                    PUSH(&self->unused_rows, route_decl_clone(row));
            }
            TRY(routes_expansion_check(self, line->route.lines, mount, depth + 1, error));
            break;
        }
        case ROUTES_LINE_CALL: {
            struct slice name = line->call.name;
            struct syntax_span span = line->call.span;
            struct syntax_span_routes_line_list_syntax_span_list_triple *fragment =
                slice_syntax_span_routes_line_list_syntax_span_list_triple_map_get(self->fragments, name);
            if (!fragment) {
                *error =
                    routes_syntax_err(TEXT("syntax-expected"),
                                      format("declare `fragment {}():` in this routes block", name), span);
                return false;
            }
            PUSH(&fragment->third, span);
            if (slice_set_has(self->checked, name))
                continue;
            struct syntax_span decl = fragment->first;
            struct routes_line_list body = fragment->second;
            if (slice_list_has(self->active, name)) {
                struct slice at = {};
                if (mount.some)
                    at = format(" and mounted at {}", syntax_span_text(mount.value));
                *error = routes_syntax_err(TEXT("syntax-fragment-cycle"),
                                           format("remove the recursive call to `{}` declared at {}{}", name,
                                                  syntax_span_text(decl), at),
                                           span);
                return false;
            }
            if (depth >= MAX_TREE_DEPTH) {
                *error = routes_syntax_err(TEXT("syntax-expected"),
                                           TEXT("shorten the chain of route fragments"), span);
                return false;
            }
            struct syntax_span_option inner =
                self->active.count ? mount : (struct syntax_span_option){true, span};
            PUSH(&self->active, name);
            TRY(routes_expansion_check(self, body, inner, depth + 1, error));
            POP(&self->active);
            slice_set_add(&self->checked, name);
            break;
        }
        case ROUTES_LINE_FRAGMENT:
        case ROUTES_LINE_REDIRECT:
            break;
        }
    }
    return true;
}

// routes.rs:97-145
bool routes_expansion_append(struct routes_expansion *self, struct routes_line_list lines,
                             struct size_option parent, struct syntax_span_option mount, size_t depth,
                             struct syntax_error *error) {
    EACH (line, lines) {
        switch (line->kind) {
        case ROUTES_LINE_FRAGMENT:
            continue;
        case ROUTES_LINE_REDIRECT:
            PUSH(&self->redirects, route_redirect_decl_clone(&line->redirect));
            break;
        case ROUTES_LINE_CALL: {
            struct syntax_span span = line->call.span;
            struct syntax_span_routes_line_list_syntax_span_list_triple *fragment =
                slice_syntax_span_routes_line_list_syntax_span_list_triple_map_get(self->fragments,
                                                                                   line->call.name);
            if (!fragment)
                UNREACHABLE("a called fragment is declared");
            if (depth >= MAX_TREE_DEPTH) {
                *error = routes_syntax_err(TEXT("syntax-expected"), TEXT("reduce route nesting"), span);
                return false;
            }
            struct syntax_span_option inner = mount.some ? mount : (struct syntax_span_option){true, span};
            TRY(routes_expansion_append(self, fragment->second, parent, inner, depth + 1, error));
            break;
        }
        case ROUTES_LINE_ROUTE: {
            struct route_decl row = route_decl_clone(line->route.row);
            row.parent = parent;
            row.mount = mount;
            if (mount.some && parent.some) {
                struct syntax_span at = mount.value;
                const struct route_decl *base = &self->rows.at[parent.value];
                if (base->notfound) {
                    *error = routes_syntax_err(
                        TEXT("syntax-expected"),
                        format("mount the fragment at {} under a named route", syntax_span_text(at)),
                        row.span);
                    return false;
                }
                // A short, acyclic sequence of repeated calls can double the table at every level.
                if (self->rows.count >= 8192) {
                    *error = routes_syntax_err(
                        TEXT("syntax-expected"),
                        format("reduce the fragment at {} to keep the route table within 8192 rows",
                               syntax_span_text(at)),
                        row.span);
                    return false;
                }
                row.name = format("{}.{}", base->name, row.name);
                row.pattern = format("{}/{}", slice_trim_end_of(base->pattern, TEXT("/")), row.pattern);
                struct route_path_param_decl_list merged =
                    route_path_param_decl_list_clone(base->path_params);
                EXTEND(&merged, row.path_params);
                row.path_params = merged;
            }
            size_t index = self->rows.count;
            PUSH(&self->rows, row);
            TRY(routes_expansion_append(self, line->route.lines, (struct size_option){true, index}, mount,
                                        depth + 1, error));
            break;
        }
        }
    }
    return true;
}

// routes.rs:148-154
struct syntax_error routes_syntax_err(struct slice id, struct slice message, struct syntax_span span) {
    return (struct syntax_error){id, message, span};
}

// routes.rs:156-164
static struct route_param_kind_ast routes_parse_param_kind(struct slice name) {
    if (slice_is(name, "string"))
        return (struct route_param_kind_ast){ROUTE_PARAM_KIND_AST_TEXT};
    if (slice_is(name, "uint"))
        return (struct route_param_kind_ast){ROUTE_PARAM_KIND_AST_SAFE_UINT};
    if (slice_is(name, "int"))
        return (struct route_param_kind_ast){ROUTE_PARAM_KIND_AST_SAFE_INT};
    if (slice_is(name, "bool"))
        return (struct route_param_kind_ast){ROUTE_PARAM_KIND_AST_BOOL};
    return (struct route_param_kind_ast){ROUTE_PARAM_KIND_AST_ENUM, .enum_ = name};
}

// routes.rs:168-212
bool routes_normalize_typed_pattern(struct slice raw, struct syntax_span span,
                                    struct slice_route_path_param_decl_list_pair *out,
                                    struct syntax_error *error) {
    if (!slice_contains(raw, TEXT(":"))) {
        *out = (struct slice_route_path_param_decl_list_pair){raw, {}};
        return true;
    }
    struct builder normalized = {};
    struct route_path_param_decl_list typed = {};
    bool leading_slash = slice_starts(raw, TEXT("/"));
    bool first = true;
    struct slice_list segments = slice_split(raw, TEXT("/"));
    EACH (seg, segments) {
        if (first && leading_slash && !seg->length) {
            first = false;
            continue;
        }
        first = false;
        if (leading_slash || normalized.length)
            put_byte(&normalized, '/');
        struct slice rest;
        if (slice_strip_prefix(*seg, TEXT(":"), &rest)) {
            struct slice param_name, raw_ty;
            if (slice_split_once(rest, TEXT(":"), &param_name, &raw_ty)) {
                param_name = slice_trim(param_name);
                raw_ty = slice_trim(raw_ty);
                if (!param_name.length || !raw_ty.length) {
                    *error = routes_syntax_err(
                        TEXT("syntax-route-param"),
                        format("malformed typed route parameter `{}`: expected `:name: type`", *seg), span);
                    return false;
                }
                put_byte(&normalized, ':');
                put(&normalized, param_name);
                struct route_path_param_decl param = {
                    .name = param_name, .kind = routes_parse_param_kind(raw_ty), .span = span};
                PUSH(&typed, param);
                continue;
            }
        }
        put(&normalized, *seg);
    }
    if (!normalized.length && leading_slash)
        put_byte(&normalized, '/');
    *out = (struct slice_route_path_param_decl_list_pair){built(&normalized), typed};
    return true;
}

// Reads one line of the routes block and pushes it into the list in `context`.
static bool routes_route_line_item(void *context, struct parser *p, struct syntax_error *error) {
    struct routes_line_list *lines = context;
    struct routes_line line;
    if (!parser_route_line(p, 0, false, &line, error))
        return false;
    if (!p->disabled)
        PUSH(lines, line);
    return true;
}

// routes.rs:215-256
bool parser_routes_decl(struct parser *self, struct routes_decl *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("routes"), &span, error));
    struct slice slot;
    TRY(parser_named_ident(self, span, &slot, error));
    struct ast_attr_list fields = {};
    TRY(parser_attr_line(self, &(struct expr_list){}, &fields, true, (struct slice_syntax_span_pair_option){},
                         error));
    struct routes_line_list lines = {};
    TRY(parser_block_or_brace(self, routes_route_line_item, &lines, error));
    struct routes_expansion expansion = {};
    EACH (line, lines) {
        if (line->kind == ROUTES_LINE_FRAGMENT) {
            bool fresh;
            struct syntax_span_routes_line_list_syntax_span_list_triple *entry =
                slice_syntax_span_routes_line_list_syntax_span_list_triple_map_entry(
                    &expansion.fragments, line->fragment.name, &fresh);
            if (!fresh)
                return parser_duplicate(TEXT("route fragment"), line->fragment.name, line->fragment.span,
                                        entry->first, error);
            *entry = (struct syntax_span_routes_line_list_syntax_span_list_triple){
                line->fragment.span, line->fragment.lines, {}};
        }
    }
    TRY(routes_expansion_check(&expansion, lines, (struct syntax_span_option){}, 0, error));
    EACH (line, lines) {
        if (line->kind == ROUTES_LINE_FRAGMENT && !slice_set_has(expansion.checked, line->fragment.name)) {
            PUSH(&expansion.active, line->fragment.name);
            TRY(routes_expansion_check(&expansion, line->fragment.lines, (struct syntax_span_option){}, 0,
                                       error));
            POP(&expansion.active);
            slice_set_add(&expansion.checked, line->fragment.name);
        }
    }
    TRY(routes_expansion_append(&expansion, lines, (struct size_option){}, (struct syntax_span_option){}, 0,
                                error));
    struct slice_syntax_span_syntax_span_list_pair_map fragments = {};
    EACH (e, expansion.fragments)
        slice_syntax_span_syntax_span_list_pair_map_put(
            &fragments, e->key, (struct syntax_span_syntax_span_list_pair){e->value.first, e->value.third});
    *out = (struct routes_decl){
        .slot = slot,
        .fields = fields,
        .rows = expansion.rows,
        .fragments = fragments,
        .unused_rows = expansion.unused_rows,
        .redirects = expansion.redirects,
        .span = span,
    };
    return true;
}

// Whether the next token is the punctuation `p`.
static bool routes_peek_punct(const struct parser *self, struct slice p) {
    struct token_kind kind = {TOKEN_KIND_PUNCT, .punct = p};
    return token_kind_equal(parser_peek_kind(self), &kind);
}

// routes.rs:258-302
bool parser_parse_route_query_params(struct parser *self, struct route_query_param_decl_list *query_params,
                                     struct syntax_error *error) {
    if (!routes_peek_punct(self, TEXT("?")))
        return true;
    parser_next(self);
    for (;;) {
        struct syntax_span qspan = parser_peek(self)->span;
        struct slice qname;
        TRY(parser_named_ident(self, qspan, &qname, error));
        struct route_param_kind_ast kind = {ROUTE_PARAM_KIND_AST_TEXT};
        if (routes_peek_punct(self, TEXT(":"))) {
            parser_next(self);
            struct slice ty_word;
            TRY(parser_named_ident(self, qspan, &ty_word, error));
            kind = routes_parse_param_kind(ty_word);
        }
        bool identity = false;
        if (parser_at_ident(self, TEXT("identity"))) {
            parser_next(self);
            identity = true;
        }
        struct slice_option default_value = {};
        if (routes_peek_punct(self, TEXT("="))) {
            parser_next(self);
            struct slice text;
            TRY(parser_parse_query_default(self, qspan, &text, error));
            default_value = (struct slice_option){true, text};
        }
        if (!identity && parser_at_ident(self, TEXT("identity"))) {
            parser_next(self);
            identity = true;
        }
        struct route_query_param_decl param = {
            .name = qname,
            .kind = kind,
            .default_value = default_value,
            .identity = identity,
            .span = qspan,
        };
        PUSH(query_params, param);
        if (!routes_peek_punct(self, TEXT("&")))
            break;
        parser_next(self);
    }
    return true;
}

// routes.rs:304-314
bool parser_route_target(struct parser *self, struct syntax_span owner, struct slice *out,
                         struct syntax_error *error) {
    struct slice_syntax_span_pair ident;
    TRY(parser_ident(self, &ident, error));
    struct slice name = ident.first;
    struct syntax_span span = ident.second;
    while (parser_eat_punct(self, TEXT("."))) {
        struct slice_syntax_span_pair part;
        TRY(parser_ident(self, &part, error));
        name = format("{}.{}", name, part.first);
        span.end_col = part.second.end_col;
    }
    syntax_span_syntax_span_map_put(&self->names.names, owner, span);
    *out = name;
    return true;
}

// routes.rs:316-351
bool parser_parse_route_guard_line(struct parser *self, struct route_decl *row, struct syntax_error *error) {
    struct syntax_span span = parser_peek(self)->span;
    parser_next(self);
    struct expr condition;
    TRY(parser_expr(self, &condition, error));
    if (!parser_at_ident(self, TEXT("else"))) {
        *error = routes_syntax_err(TEXT("syntax-route-guard"),
                                   TEXT("expected `else redirect <targetRoute>` after `when <condition>`"),
                                   parser_peek(self)->span);
        return false;
    }
    parser_next(self);
    if (!parser_at_ident(self, TEXT("redirect"))) {
        *error = routes_syntax_err(TEXT("syntax-route-guard"),
                                   TEXT("expected `redirect <targetRoute>` after `else` in route guard"),
                                   parser_peek(self)->span);
        return false;
    }
    parser_next(self);
    struct slice redirect_to;
    TRY(parser_route_target(self, span, &redirect_to, error));
    TRY(parser_item_end(self, error));
    if (row->guard.some) {
        *error =
            routes_syntax_err(TEXT("syntax-route-guard"),
                              TEXT("a route may declare at most one `when ... else redirect` guard"), span);
        return false;
    }
    row->guard = (struct route_guard_decl_option){true, {condition, redirect_to, span}};
    return true;
}
