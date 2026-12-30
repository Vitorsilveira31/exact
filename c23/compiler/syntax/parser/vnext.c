// contract/syntax/src/parser/vnext.rs
#include "../syntax.h"

static struct syntax_error parser_nested_optional(struct parser *self, const struct type_expr *ty,
                                                  struct syntax_span start, struct syntax_span suffix);
static bool parser_parse_signed_number(struct parser *self, double *out, struct syntax_error *error);

// vnext.rs:22-28
struct slice vnext_format_unit_number(double n) {
    if (n - trunc(n) == 0.0 && fabs(n) < 1e15)
        return format("{}", (int64_t)n);
    return format("{}", n);
}

// vnext.rs:31-47
bool vnext_has_positional_slot(struct slice tag) {
    return slice_in(tag, "text", "button", "link", "a", "image", "img", "h1", "h2", "h3", "h4", "h5", "h6");
}

// vnext.rs:50-57
struct slice vnext_canonical_html_tag(struct slice word) {
    if (slice_is(word, "a"))
        return TEXT("link");
    if (slice_is(word, "img"))
        return TEXT("image");
    if (slice_is(word, "div"))
        return TEXT("view");
    return word;
}

// vnext.rs:60-69
bool vnext_once(struct ast_attr_list attrs, struct slice name, struct syntax_span span,
                struct syntax_error *error) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name))
            return inline_err(TEXT("syntax-duplicate-attr"),
                              format("attribute `{}` appears twice on the same element", name), span, error);
    return true;
}

// vnext.rs:73-75
bool parser_at_slashdash(const struct parser *self) {
    return parser_at_punct(self, TEXT("/-"));
}

// The slashdash item's node is parsed and discarded.
static bool parser_discard_slashdash_node(void *context, struct parser *p, struct syntax_error *error) {
    (void)context;
    struct ast_node_list discarded = {};
    return parser_node(p, &discarded, error);
}

// vnext.rs:80-90
bool parser_skip_slashdash_node(struct parser *self, bool _in_braces, struct syntax_error *error) {
    (void)_in_braces;
    struct cst_mark_option sm = parser_mark(self);
    parser_next(self);
    bool ok = parser_discarding_unit(self, parser_discard_slashdash_node, nullptr, error);
    parser_finish(self, sm, SYNTAX_KIND_SLASHDASH_ITEM);
    return ok;
}

// vnext.rs:94-100
bool parser_node_hole(struct parser *self, struct ast_node_list *out, struct syntax_error *error) {
    struct syntax_span span = parser_next(self).span;
    PUSH(&name_spans_vnext_mut(&self->names)->holes, span);
    TRY(parser_newline(self, error));
    PUSH(out, (struct ast_node){AST_NODE_HOLE, .hole = span});
    return true;
}

// vnext.rs:104-109
bool parser_node_empty(struct parser *self, struct syntax_span span, struct ast_node_list *out,
                       struct syntax_error *error) {
    parser_next(self);
    TRY(parser_newline(self, error));
    PUSH(out, (struct ast_node){AST_NODE_EMPTY, .empty = span});
    return true;
}

// vnext.rs:113-131
bool parser_view_rest_let(struct parser *self, struct ast_node_list *out, struct syntax_error *error) {
    if (self->view_depth >= 256)
        return parser_err(self, TEXT("syntax-view-depth"), TEXT("views nest more than 256 sites deep"),
                          error);
    self->view_depth++;
    struct slice_expr_syntax_span_triple header = {};
    struct ast_node_list body = {};
    bool ok =
        parser_parse_view_let_header(self, false, &header, error) && parser_view_rest(self, &body, error);
    self->view_depth--;
    if (ok)
        PUSH(out, (struct ast_node){AST_NODE_LET, .let = {header.first, header.second, body, header.third}});
    return ok;
}

// vnext.rs:134-154
bool parser_parse_action_type(struct parser *self, struct syntax_span span, struct type_expr *out,
                              struct syntax_error *error) {
    if (!parser_eat_punct(self, TEXT("("))) {
        *out = (struct type_expr){TYPE_EXPR_ACTION, .action = {{}, span}};
        return true;
    }
    struct type_expr_list params = {};
    while (!parser_at_punct(self, TEXT(")"))) {
        // Optional parameter name label: `action(handle: string)` or `action(string)`.
        if (parser_peek_kind(self)->kind == TOKEN_KIND_IDENT) {
            const struct token_kind *next = parser_peek2(self);
            if (next->kind == TOKEN_KIND_PUNCT && slice_is(next->punct, ":")) {
                parser_next(self);
                parser_next(self);
            }
        }
        struct type_expr param = {};
        TRY(parser_type_expr(self, &param, error));
        PUSH(&params, param);
        if (!parser_eat_punct(self, TEXT(",")))
            break;
    }
    struct syntax_span close = {};
    TRY(parser_expect_punct(self, TEXT(")"), &close, error));
    *out = (struct type_expr){TYPE_EXPR_ACTION, .action = {{true, params}, span}};
    return true;
}

// vnext.rs:157-177
bool parser_apply_optional_suffix(struct parser *self, struct type_expr ty, struct syntax_span span,
                                  struct type_expr *out, struct syntax_error *error) {
    struct cst_mark_option m = {};
    for (size_t i = self->pos; i > 0; i--) {
        const struct lexer_token *t = &self->tokens.at[i - 1];
        if (t->raw_idx.some) {
            m = (struct cst_mark_option){true, {t->raw_idx.value}};
            break;
        }
    }
    for (;;) {
        if (parser_at_punct(self, TEXT("??"))) {
            *error = parser_nested_optional(self, &ty, span, parser_peek(self)->span);
            return false;
        }
        if (!parser_eat_punct(self, TEXT("?")))
            break;
        if (ty.kind == TYPE_EXPR_OPTION) {
            struct syntax_span suffix = self->tokens.at[self->pos - 1].span;
            *error = parser_nested_optional(self, &ty, span, suffix);
            return false;
        }
        ty = (struct type_expr){TYPE_EXPR_OPTION, .option = {BOX(ty), span}};
        parser_finish(self, m, SYNTAX_KIND_OPTIONAL_TYPE);
    }
    *out = ty;
    return true;
}

// Whether a token of the file already spells `name`.
static bool parser_name_is_token(void *context, struct slice name) {
    const struct parser *self = context;
    EACH (t, self->tokens)
        if (t->kind.kind == TOKEN_KIND_IDENT && slice_equal(t->kind.ident, name))
            return true;
    return false;
}

// vnext.rs:180-212
// Refuse a second `?` after `ty`. On one line, the span covers the whole type.
static struct syntax_error parser_nested_optional(struct parser *self, const struct type_expr *ty,
                                                  struct syntax_span start, struct syntax_span suffix) {
    while (ty->kind == TYPE_EXPR_OPTION)
        ty = ty->option.item;
    struct slice message;
    if (ty->kind == TYPE_EXPR_ACTION) {
        struct slice shown = type_expr_text(ty);
        message = format("a nested optional `{}` is refused to prevent silent collapse of `none`; write "
                         "`option<{}>`: a record cannot hold an action, so its absence has one layer",
                         shown, shown);
    } else {
        struct slice base = type_expr_text(ty);
        // Each type gets its own name, so that the repairs of one file apply together.
        size_t index = 0;
        while (index < self->nested_optionals.count && !slice_equal(self->nested_optionals.at[index], base))
            index++;
        if (index == self->nested_optionals.count)
            PUSH(&self->nested_optionals, base);
        struct slice name = syntax_free_names(TEXT("Maybe"), index, parser_name_is_token, self);
        message = format(
            "nested optional `{}??` is refused to prevent silent collapse of `none`; write `{}?`, or, when "
            "two layers of absence are intended, declare `type {} = {{ value: {}? }}` and write `{}?`",
            base, base, name, base, name);
    }
    struct syntax_span span = start.line == suffix.line
                                  ? syntax_span_at(start.line, start.col, suffix.end_col, start.source_id)
                                  : suffix;
    return (struct syntax_error){TEXT("syntax-nested-optional"), message, span};
}

// vnext.rs:215-244
bool parser_parse_optional_refinement(struct parser *self, struct refinement_target target,
                                      struct scalar_refinement_option *out, struct syntax_error *error) {
    *out = (struct scalar_refinement_option){};
    if (!parser_at_ident(self, TEXT("where")))
        return true;
    struct syntax_span span = parser_next(self).span;
    struct refinement_kind kind = {};
    if (parser_eat_punct(self, TEXT("!"))) {
        struct syntax_span word = {};
        TRY(parser_expect_word(self, TEXT("isEmpty"), &word, error));
        kind.kind = REFINEMENT_KIND_NON_EMPTY;
    } else {
        double lo = 0, hi = 0;
        TRY(parser_parse_signed_number(self, &lo, error));
        struct syntax_span dots = {};
        TRY(parser_expect_punct(self, TEXT(".."), &dots, error));
        TRY(parser_parse_signed_number(self, &hi, error));
        if (lo > hi)
            return inline_err(
                TEXT("syntax-refinement-range"),
                format("range refinement `{}..{}` has lower bound greater than upper bound", lo, hi), span,
                error);
        kind = (struct refinement_kind){REFINEMENT_KIND_RANGE, .range = {lo, hi}};
    }
    struct scalar_refinement refinement = {target, kind, span};
    PUSH(&name_spans_vnext_mut(&self->names)->refinements, scalar_refinement_clone(&refinement));
    *out = (struct scalar_refinement_option){true, refinement};
    return true;
}

// vnext.rs:246-261
static bool parser_parse_signed_number(struct parser *self, double *out, struct syntax_error *error) {
    bool neg = parser_eat_punct(self, TEXT("-"));
    struct token_kind other = *parser_peek_kind(self);
    if (other.kind == TOKEN_KIND_NUMBER) {
        parser_next(self);
        *out = neg ? -other.number : other.number;
        return true;
    }
    return parser_err(self, TEXT("syntax-expected"),
                      format("expected a numeric bound in `where`, found {}", parser_describe(&other)),
                      error);
}

struct enum_vocab_members {
    struct slice_list values;
    struct slice_option default_;
};

// Each member reads its own leading `|` because a variant can have `/-` before it.
static bool parser_enum_vocab_member(void *context, struct parser *p, struct syntax_error *error) {
    struct enum_vocab_members *m = context;
    parser_eat_punct(p, TEXT("|"));
    bool is_default = parser_eat_punct(p, TEXT("*"));
    struct lexer_token tok = parser_next(p);
    if (tok.kind.kind != TOKEN_KIND_STR)
        return inline_err(TEXT("syntax-enum"),
                          TEXT("shorthand `enum` members must be quoted strings (e.g. `enum Sort = "
                               "*\"featured\" | \"price-asc\"`)"),
                          tok.span, error);
    struct slice val = tok.kind.str;
    if (slice_list_has(m->values, val))
        return inline_err(TEXT("syntax-enum"), format("duplicate enum member `{}`", val), tok.span, error);
    if (is_default) {
        if (m->default_.some)
            return inline_err(TEXT("syntax-enum"),
                              TEXT("a shorthand `enum` may mark at most one `*` default member"), tok.span,
                              error);
        m->default_ = (struct slice_option){true, val};
    }
    PUSH(&m->values, val);
    return true;
}

// vnext.rs:264-311
bool parser_parse_enum_vocab(struct parser *self, struct slice name, struct syntax_span span,
                             struct syntax_error *error) {
    const struct v_next_syntax *vnext = name_spans_vnext(&self->names);
    const struct enum_vocab *declared = vnext ? slice_enum_vocab_map_get(vnext->enum_vocabs, name) : nullptr;
    if (declared)
        return parser_duplicate(TEXT("enum"), name, span, declared->span, error);
    struct enum_vocab_members members = {};
    TRY(parser_enum_members(self, parser_enum_vocab_member, &members, error));
    slice_enum_vocab_map_put(&name_spans_vnext_mut(&self->names)->enum_vocabs, name,
                             (struct enum_vocab){members.values, members.default_, span});
    return true;
}

// vnext.rs:314-323
struct expr parser_build_nullish_coalesce(struct parser *self, struct expr lhs, struct expr rhs,
                                          struct syntax_span span) {
    struct slice var = parser_fresh_opt_var(self);
    return (struct expr){
        EXPR_MATCH,
        .match = {BOX(lhs), var, BOX((struct expr){EXPR_IDENT, .ident = {var, span}}), BOX(rhs), span}};
}

// Lowers `?.field` onto the optional chain `e` already is, flattening into one `option` layer.
static struct expr parser_chain_optional_member(struct parser *p, struct expr e, struct slice field,
                                                struct syntax_span span) {
    if (e.kind == EXPR_MATCH && slice_starts(e.match.var, EXPR_OPT_BINDER)
        && e.match.none->kind == EXPR_NONE) {
        struct expr *some = e.match.some;
        struct expr inner;
        if (some->kind == EXPR_SOME) {
            struct expr member = {EXPR_MEMBER, .member = {some->some.value, field, span}};
            inner = (struct expr){EXPR_SOME, .some = {BOX(member), span}};
        } else {
            inner = parser_chain_optional_member(p, *some, field, span);
        }
        e.match.some = BOX(inner);
        return e;
    }
    struct slice var = parser_fresh_opt_var(p);
    struct expr ident = {EXPR_IDENT, .ident = {var, span}};
    struct expr member = {EXPR_MEMBER, .member = {BOX(ident), field, span}};
    return (struct expr){EXPR_MATCH,
                         .match = {BOX(e), var, BOX((struct expr){EXPR_SOME, .some = {BOX(member), span}}),
                                   BOX((struct expr){EXPR_NONE, .none = span}), span}};
}

// vnext.rs:328-368
struct expr parser_build_optional_member(struct parser *self, struct expr lhs, struct slice field,
                                         struct syntax_span span) {
    return parser_chain_optional_member(self, lhs, field, span);
}

// vnext.rs:371-384
bool parser_refuse_optional_call(const struct parser *self, struct slice field, struct syntax_span span,
                                 struct syntax_error *error) {
    struct syntax_span next = parser_peek(self)->span;
    if (parser_at_punct(self, TEXT("(")) && next.line == span.line && next.col == span.end_col)
        return inline_err(
            TEXT("syntax-refused-idiom"),
            format("`?.` reads a field, and `{}(…)` is a call{}", field, idioms_optional_call_fix(field)),
            span, error);
    return true;
}
