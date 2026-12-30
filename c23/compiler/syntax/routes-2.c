// contract/syntax/src/routes.rs
#include "syntax.h"

static bool route_fragment_item(void *context, struct parser *p, struct syntax_error *error);
static bool route_child(void *context, struct parser *p, struct syntax_error *error);

// The lines of a route body. `row` is null for a fragment body, which has no route of its own.
struct route_body {
    struct route_decl *row;
    struct routes_line_list children;
    size_t depth;
    bool fragment;
};

// Whether a token kind is the punctuation `p`.
static bool token_is_punct(const struct token_kind *kind, const char *p) {
    return kind->kind == TOKEN_KIND_PUNCT && slice_is(kind->punct, p);
}

// Whether a word starts with an ASCII capital letter.
static bool starts_upper(struct slice word) {
    uint32_t first = slice_first(word);
    return first >= 'A' && first <= 'Z';
}

// `n as u32`: saturates at both ends, and NaN gives 0.
static uint32_t saturating_u32(double n) {
    if (!(n > 0))
        return 0;
    return n >= 4294967295.0 ? UINT32_MAX : (uint32_t)n;
}

// `n as i64`: saturates at both ends.
static int64_t saturating_i64(double n) {
    if (n >= 9223372036854775807.0)
        return INT64_MAX;
    if (n <= -9223372036854775808.0)
        return INT64_MIN;
    return (int64_t)n;
}

// The text of a number: a whole number without its fraction (`n.fract() == 0.0`), else as Rust
// displays it. A whole number is tested without `trunc`: NaN and the infinities fail `n - n == 0.0`,
// and every double of 2^52 or more is whole.
static struct slice number_text(double n) {
    bool whole =
        n - n == 0.0 && (n >= 4503599627370496.0 || n <= -4503599627370496.0 || (double)(int64_t)n == n);
    return whole ? format("{}", saturating_i64(n)) : format("{}", n);
}

// routes.rs:353-616
bool parser_route_line(struct parser *self, size_t depth, bool fragment, struct routes_line *out,
                       struct syntax_error *error) {
    if (depth >= MAX_TREE_DEPTH)
        return parser_err(self, TEXT("syntax-expected"), TEXT("reduce route nesting"), error);
    if (depth == 0 && parser_at_ident(self, TEXT("fragment"))
        && parser_peek2(self)->kind == TOKEN_KIND_IDENT) {
        struct syntax_span span = parser_next(self).span;
        struct slice name;
        struct syntax_span ignored;
        TRY(parser_named_ident(self, span, &name, error));
        TRY(parser_expect_punct(self, TEXT("("), &ignored, error));
        TRY(parser_expect_punct(self, TEXT(")"), &ignored, error));
        struct route_body body = {};
        TRY(parser_required_block_or_brace(self, span, TEXT("fragment"), route_fragment_item, &body, error));
        *out = (struct routes_line){.kind = ROUTES_LINE_FRAGMENT, .fragment = {name, span, body.children}};
        return true;
    }
    if (token_is_punct(parser_peek2(self), "(")) {
        if (depth == 0)
            return parser_err(self, TEXT("syntax-expected"),
                              TEXT("call a route fragment under a parent route"), error);
        struct slice_syntax_span_pair pair;
        TRY(parser_ident(self, &pair, error));
        parser_next(self);
        struct syntax_span ignored;
        TRY(parser_expect_punct(self, TEXT(")"), &ignored, error));
        TRY(parser_item_end(self, error));
        *out = (struct routes_line){.kind = ROUTES_LINE_CALL, .call = {pair.first, pair.second}};
        return true;
    }
    if (parser_at_ident(self, TEXT("redirect"))) {
        if (fragment)
            return parser_err(self, TEXT("syntax-route-redirect"),
                              TEXT("declare redirects outside route fragments"), error);
        struct syntax_span span = parser_peek(self)->span;
        parser_next(self);
        struct slice raw_from;
        TRY(parser_str_lit(self, TEXT("a redirect source pattern"), &raw_from, error));
        struct slice_route_path_param_decl_list_pair normalized;
        TRY(routes_normalize_typed_pattern(raw_from, span, &normalized, error));
        if (!parser_at_punct(self, TEXT("->"))) {
            *error = routes_syntax_err(TEXT("syntax-route-redirect"),
                                       TEXT("expected `-> <targetRoute>` after redirect pattern"),
                                       parser_peek(self)->span);
            return false;
        }
        parser_next(self);
        struct slice to_route;
        TRY(parser_route_target(self, span, &to_route, error));
        uint32_t status = 302;
        struct ast_attr_list attrs = {};
        struct expr_list positional = {};
        TRY(parser_attr_line(self, &positional, &attrs, true, (struct slice_syntax_span_pair_option){},
                             error));
        EACH (a, attrs) {
            if (!slice_is(a->name, "status")) {
                *error = routes_syntax_err(TEXT("syntax-route-redirect"),
                                           format("unknown field `{}` on `redirect`", a->name), a->span);
                return false;
            }
            if (a->value.kind != EXPR_NUMBER) {
                *error = routes_syntax_err(
                    TEXT("syntax-route-redirect"),
                    TEXT("`status=` on `redirect` takes an HTTP status number (301, 302, 307, 308)"),
                    a->span);
                return false;
            }
            status = saturating_u32(a->value.number.value);
        }
        TRY(parser_item_end(self, error));
        *out =
            (struct routes_line){.kind = ROUTES_LINE_REDIRECT,
                                 .redirect = {normalized.first, normalized.second, to_route, status, span}};
        return true;
    }

    struct syntax_span span = parser_peek(self)->span;
    bool tab = parser_at_ident(self, TEXT("tab"));
    if (tab)
        parser_next(self);
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    bool notfound = slice_is(name, "notfound") && !tab;
    struct slice pattern = {};
    struct route_path_param_decl_list path_params = {};
    if (!notfound) {
        struct slice raw;
        TRY(parser_str_lit(self, TEXT("a route pattern"), &raw, error));
        struct slice_route_path_param_decl_list_pair normalized;
        TRY(routes_normalize_typed_pattern(raw, span, &normalized, error));
        pattern = normalized.first;
        path_params = normalized.second;
    }
    // Optional route-scoped typed query params: `?edit: bool = false & sort: string = "relevance"`
    struct route_query_param_decl_list query_params = {};
    TRY(parser_parse_route_query_params(self, &query_params, error));
    // Optional presentation / split modifiers (`split`, `modal`, `fullscreen`, `modal-on-compact`,
    // `modalOnCompact`, or `inspector`). Duplicate `split` or presentation modifiers are refused here,
    // while `split modal` reaches type-checking (`route-split-modal`, `LLP 1212.000` D2, `LLP 1212.002` D1).
    bool split = false;
    struct slice_option presentation = {};
    for (;;) {
        const struct token_kind *kind = parser_peek_kind(self);
        const struct token_kind *k2 = parser_peek2(self);
        if (kind->kind != TOKEN_KIND_IDENT)
            break;
        struct slice w = kind->ident;
        if (slice_is(w, "split") && !token_is_punct(k2, "=")) {
            if (split) {
                *error = routes_syntax_err(TEXT("syntax-route-presentation"),
                                           format("duplicate `split` modifier on route `{}`", name),
                                           parser_peek(self)->span);
                return false;
            }
            split = true;
            parser_next(self);
        } else if (slice_in(w, "modal", "fullscreen", "modal-on-compact", "modalOnCompact", "inspector")
                   && !token_is_punct(k2, "=")) {
            struct slice word = slice_is(w, "modalOnCompact") ? TEXT("modal-on-compact") : w;
            if (presentation.some) {
                *error = routes_syntax_err(TEXT("syntax-route-presentation"),
                                           format("route `{}` cannot combine presentation `{}` with `{}`",
                                                  name, presentation.value, word),
                                           parser_peek(self)->span);
                return false;
            }
            // An inspector attaches beside its parent's screen.
            if (slice_is(word, "inspector") && depth == 0) {
                *error =
                    routes_syntax_err(TEXT("syntax-route-presentation"),
                                      format("nest `inspector` route `{}` under the route it inspects", name),
                                      parser_peek(self)->span);
                return false;
            }
            presentation = (struct slice_option){true, word};
            parser_next(self);
        } else {
            break;
        }
    }
    // Optional screen component binding (UpperCamelCase identifier, not `name=value`).
    struct slice_option component = {};
    if (parser_peek_kind(self)->kind == TOKEN_KIND_IDENT && starts_upper(parser_peek_kind(self)->ident)
        && !token_is_punct(parser_peek2(self), "=")) {
        struct slice_syntax_span_pair pair;
        TRY(parser_ident(self, &pair, error));
        component = (struct slice_option){true, pair.first};
    }
    // `name=value` policy and route fields, as attributes. An UpperCamelCase screen component may also
    // follow them (`article "/articles/:slug" render=build pages=... ArticlePage`, `LLP 1235` D1/D5).
    struct ast_attr_list fields = {};
    struct expr_list positionals = {};
    TRY(parser_attr_line(self, &positionals, &fields, false, (struct slice_syntax_span_pair_option){},
                         error));
    EACH (pos, positionals) {
        if (!component.some && pos->kind == EXPR_IDENT && starts_upper(pos->ident.name)) {
            component = (struct slice_option){true, pos->ident.name};
            continue;
        }
        *error =
            routes_syntax_err(TEXT("syntax-expected"),
                              TEXT("unexpected positional expression on route line; expected `name=value` "
                                   "attributes or a screen component name"),
                              expr_span(pos));
        return false;
    }
    struct route_decl row_value = {
        .name = name,
        .pattern = pattern,
        .tab = tab,
        .notfound = notfound,
        .split = split,
        .presentation_written = presentation.some,
        .presentation = presentation,
        .component = component,
        .path_params = path_params,
        .query_params = query_params,
        .fields = fields,
        .span = span,
    };
    struct route_decl *row = BOX(row_value);
    // Optional leading clauses (`?query`, `name=value`, `when ... else redirect`) strictly before any child
    // routes or `redirect` rows (`LLP 1212.002` D1, `1223.000` D2).
    struct route_body body = {row, {}, depth, fragment};
    if (parser_at_punct(self, TEXT("{"))) {
        TRY(parser_block_or_brace(self, route_child, &body, error));
    } else {
        parser_eat_block_colon(self);
        TRY(parser_item_end(self, error));
        if (parser_peek_kind(self)->kind == TOKEN_KIND_INDENT)
            TRY(parser_block(self, route_child, &body, error));
    }
    *out = (struct routes_line){.kind = ROUTES_LINE_ROUTE, .route = {row, body.children}};
    return true;
}

// routes.rs:362
static bool route_fragment_item(void *context, struct parser *p, struct syntax_error *error) {
    struct route_body *body = context;
    struct routes_line line;
    TRY(parser_route_line(p, 1, true, &line, error));
    if (!p->disabled)
        PUSH(&body->children, line);
    return true;
}

// routes.rs:556-605
static bool route_child(void *context, struct parser *p, struct syntax_error *error) {
    struct route_body *body = context;
    struct route_decl *row = body->row;
    struct syntax_span line_span = parser_peek(p)->span;
    if (parser_at_punct(p, TEXT("?"))) {
        if (body->children.count) {
            *error = routes_syntax_err(TEXT("syntax-route-clause-order"),
                                       TEXT("indented `?query` clauses must appear before child routes"),
                                       line_span);
            return false;
        }
        TRY(parser_parse_route_query_params(p, &row->query_params, error));
        return parser_item_end(p, error);
    }
    if (parser_at_continuation(p)) {
        if (body->children.count) {
            *error = routes_syntax_err(
                TEXT("syntax-route-clause-order"),
                TEXT("indented `field=value` route clauses must appear before child routes"), line_span);
            return false;
        }
        struct expr_list positional = {};
        struct ast_attr_list extra = {};
        TRY(parser_attr_line(p, &positional, &extra, true, (struct slice_syntax_span_pair_option){}, error));
        TRY(parser_item_end(p, error));
        EACH (a, extra) {
            bool duplicate = false;
            EACH (prev, row->fields)
                duplicate |= slice_equal(prev->name, a->name);
            if (duplicate) {
                *error = routes_syntax_err(
                    TEXT("syntax-duplicate-attr"),
                    format("duplicate `{}=` attribute on route `{}`", a->name, row->name), a->span);
                return false;
            }
            PUSH(&row->fields, *a);
        }
        return true;
    }
    if (parser_at_ident(p, TEXT("when"))) {
        if (body->children.count) {
            *error =
                routes_syntax_err(TEXT("syntax-route-clause-order"),
                                  TEXT("route `when` guards must appear before child routes"), line_span);
            return false;
        }
        return parser_parse_route_guard_line(p, row, error);
    }
    struct routes_line child;
    TRY(parser_route_line(p, body->depth + 1, body->fragment, &child, error));
    PUSH(&body->children, child);
    return true;
}

// routes.rs:618-659
bool parser_parse_query_default(struct parser *self, struct syntax_span span, struct slice *out,
                                struct syntax_error *error) {
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind == TOKEN_KIND_STR) {
        *out = kind->str;
        parser_next(self);
        return true;
    }
    if (kind->kind == TOKEN_KIND_NUMBER) {
        double n = kind->number;
        parser_next(self);
        *out = number_text(n);
        return true;
    }
    if (token_is_punct(kind, "-")) {
        parser_next(self);
        kind = parser_peek_kind(self);
        if (kind->kind != TOKEN_KIND_NUMBER) {
            *error = routes_syntax_err(TEXT("syntax-route-query"),
                                       TEXT("expected a numeric default after `-`"), span);
            return false;
        }
        double n = kind->number;
        parser_next(self);
        *out = format("-{}", number_text(n));
        return true;
    }
    if (kind->kind == TOKEN_KIND_IDENT) {
        *out = kind->ident;
        parser_next(self);
        return true;
    }
    *error = routes_syntax_err(
        TEXT("syntax-route-query"),
        TEXT("expected a literal default value (`\"...\"`, number, `true`, `false`, or enum variant)"), span);
    return false;
}
