// contract/syntax/src/parser/vnext_decls.rs
#include "../syntax.h"

static bool parser_parse_one_style_row(struct parser *self, struct slice owner, bool allow_expr,
                                       struct ast_attr *out, struct syntax_error *error);
static bool parser_parse_amp_state_block(struct parser *self, struct slice owner, bool allow_expr,
                                         struct ast_attr_list *attrs, struct syntax_error *error);

// The rows of one style block, with the owner that names their errors. `attrs` takes the rows and
// `media` the viewport rows.
struct style_rows_ctx {
    struct slice owner;
    bool allow_expr;
    bool allow_media;
    struct ast_attr_list attrs;
    struct ast_attr_list media;
};

// vnext_decls.rs:336-437
bool parser_parse_style_vnext(struct parser *self, struct ast_file *file, struct syntax_error *error) {
    struct cst_mark_option sm = parser_mark(self);
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("style"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct slice owner = format("style {}", name);
    struct syntax_span unused;

    // Form 1: `style Child = Base with:` + indented rows
    if (parser_eat_punct(self, TEXT("="))) {
        struct slice_syntax_span_pair base_pair;
        TRY(parser_ident(self, &base_pair, error));
        struct slice base = base_pair.first;
        if (parser_at_punct(self, TEXT("(")))
            return parser_err(self, TEXT("syntax-expected"),
                              format("a style with parameters cannot be extended: write `style {}:` with "
                                     "only the rows it adds, and apply both with `style=[{}(…), {}]`",
                                     name, base, name),
                              error);
        TRY(parser_expect_word(self, TEXT("with"), &unused, error));
        if (parser_at_punct(self, TEXT("{")))
            return parser_err(self, TEXT("syntax-legacy-brace-block"),
                              TEXT("braced `style ... { ... }` was retired in Contract Slate v1: write "
                                   "`style Child = Base with:` with indented rows"),
                              error);
        TRY(parser_eat_block_colon_newline(self, error));
        struct ast_attr_list_ast_attr_list_pair rows = {};
        TRY(parser_parse_indented_style_rows(self, owner, true, true, &rows, error));
        TRY(names_unique_attrs(rows.first, owner, error));
        struct style_decl decl = {
            .name = name,
            .base = {true, base},
            .attrs = rows.first,
            .media = rows.second,
            .span = span,
        };
        PUSH(&file->styles, decl);
        parser_finish(self, sm, SYNTAX_KIND_STYLE_DECL);
        return true;
    }

    // Form 2: Parameterized `style chip(active: bool):`
    if (parser_eat_punct(self, TEXT("("))) {
        struct syntax_ast_param_list params = {};
        while (!parser_at_punct(self, TEXT(")")) && parser_peek_kind(self)->kind != TOKEN_KIND_EOF) {
            struct slice_syntax_span_pair param_name;
            TRY(parser_ident(self, &param_name, error));
            TRY(parser_expect_punct(self, TEXT(":"), &unused, error));
            struct type_expr ty;
            TRY(parser_type_expr(self, &ty, error));
            struct syntax_ast_param param = {param_name.first, {true, ty}, param_name.second};
            PUSH(&params, param);
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
        TRY(parser_expect_punct(self, TEXT(")"), &unused, error));
        if (parser_at_punct(self, TEXT("=")))
            return parser_err(self, TEXT("syntax-expected"),
                              format("a style with parameters cannot extend another: write `style {}(…):` "
                                     "with only the rows it adds, and apply both with "
                                     "`style=[Base, {}(…)]`",
                                     name, name),
                              error);
        if (parser_at_punct(self, TEXT("{")))
            return parser_err(self, TEXT("syntax-legacy-brace-block"),
                              TEXT("braced `style ... { ... }` was retired in Contract Slate v1: write "
                                   "`style name(...):` with indented rows"),
                              error);
        TRY(parser_eat_block_colon_newline(self, error));
        struct ast_attr_list_ast_attr_list_pair rows = {};
        TRY(parser_parse_indented_style_rows(self, owner, true, true, &rows, error));
        TRY(names_unique_attrs(rows.first, owner, error));
        struct style_decl decl = {
            .name = name,
            .params = params,
            .attrs = rows.first,
            .media = rows.second,
            .span = span,
        };
        PUSH(&file->styles, decl);
        parser_finish(self, sm, SYNTAX_KIND_STYLE_DECL);
        return true;
    }

    // Form 3: Standard constant `style Name:`
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(self, TEXT("syntax-legacy-brace-block"),
                          TEXT("braced `style Name { ... }` was retired in Contract Slate v1: write "
                               "`style Name:` with indented rows"),
                          error);
    TRY(parser_eat_block_colon_newline(self, error));
    struct ast_attr_list_ast_attr_list_pair rows = {};
    TRY(parser_parse_indented_style_rows(self, owner, false, true, &rows, error));
    TRY(names_unique_attrs(rows.first, owner, error));
    struct style_decl decl = {
        .name = name,
        .attrs = rows.first,
        .media = rows.second,
        .span = span,
    };
    PUSH(&file->styles, decl);
    parser_finish(self, sm, SYNTAX_KIND_STYLE_DECL);
    return true;
}

// Whether the next tokens are `&:`, the start of a state block inside a style.
static bool at_amp_state_block(const struct parser *self) {
    const struct token_kind *next = parser_peek2(self);
    return parser_at_punct(self, TEXT("&")) && next->kind == TOKEN_KIND_PUNCT && slice_is(next->punct, ":");
}

// The body of a slashdash-disabled row: it is parsed for its syntax, and what it adds is dropped.
static bool discarded_style_row(void *context, struct parser *q, struct syntax_error *error) {
    struct style_rows_ctx *rows = context;
    struct ast_attr_list da = {};
    struct ast_attr_list dr = {};
    if (parser_at_part(q))
        return parser_part(q, format("`{}`", rows->owner), !rows->allow_expr, &da, error);
    if (parser_at_state(q))
        return parser_state_part(q, format("`{}`", rows->owner), !rows->allow_expr, &da, error);
    if (at_amp_state_block(q))
        return parser_parse_amp_state_block(q, rows->owner, rows->allow_expr, &da, error);
    if (parser_at_ident(q, TEXT("when")))
        return parser_parse_slate_style_when(q, rows->owner, rows->allow_expr, &dr, error);
    if (parser_at_media(q))
        return parser_parse_media_style_block(q, rows->owner, rows->allow_expr, false, &dr, error);
    if (rows->allow_expr) {
        struct ast_attr row;
        TRY(parser_parse_one_style_row(q, rows->owner, true, &row, error));
        return parser_newline(q, error);
    }
    struct ast_attr_list line = {};
    return parser_literal_line(q, rows->owner, &line, error);
}

// One item of a style block: a slashdash-disabled item, or a row, part, state block, `when` or
// `@media` group.
static bool style_row_item(void *context, struct parser *p, struct syntax_error *error) {
    struct style_rows_ctx *rows = context;
    if (parser_at_slashdash(p)) {
        struct cst_mark_option sm = parser_mark(p);
        parser_next(p);
        TRY(parser_discarding_unit(p, discarded_style_row, rows, error));
        parser_finish(p, sm, SYNTAX_KIND_SLASHDASH_ITEM);
        return true;
    }
    if (!rows->allow_media && (parser_at_media(p) || parser_at_ident(p, TEXT("when"))))
        return parser_err(p, TEXT("syntax-media-unsupported"),
                          TEXT("write each media query directly in the style or element block"), error);
    if (parser_at_part(p))
        return parser_part(p, format("`{}`", rows->owner), !rows->allow_expr, &rows->attrs, error);
    if (parser_at_state(p))
        return parser_state_part(p, format("`{}`", rows->owner), !rows->allow_expr, &rows->attrs, error);
    if (at_amp_state_block(p)) {
        TRY(parser_parse_amp_state_block(p, rows->owner, rows->allow_expr, &rows->attrs, error));
        if (parser_peek_kind(p)->kind == TOKEN_KIND_NEWLINE)
            parser_next(p);
        return true;
    }
    if (parser_at_ident(p, TEXT("when")))
        return parser_parse_slate_style_when(p, rows->owner, rows->allow_expr, &rows->media, error);
    if (parser_at_media(p)) {
        TRY(parser_parse_media_style_block(p, rows->owner, rows->allow_expr, false, &rows->media, error));
        if (parser_peek_kind(p)->kind == TOKEN_KIND_NEWLINE)
            parser_next(p);
        return true;
    }
    if (rows->allow_expr) {
        while (parser_peek_kind(p)->kind != TOKEN_KIND_NEWLINE
               && parser_peek_kind(p)->kind != TOKEN_KIND_EOF) {
            struct ast_attr row;
            TRY(parser_parse_one_style_row(p, rows->owner, true, &row, error));
            PUSH(&rows->attrs, row);
            parser_eat_punct(p, TEXT(";"));
        }
        return parser_newline(p, error);
    }
    struct ast_attr_list line = {};
    TRY(parser_literal_line(p, rows->owner, &line, error));
    EXTEND(&rows->attrs, line);
    return true;
}

// vnext_decls.rs:439-514
bool parser_parse_indented_style_rows(struct parser *self, struct slice owner, bool allow_expr,
                                      bool allow_media, struct ast_attr_list_ast_attr_list_pair *out,
                                      struct syntax_error *error) {
    struct style_rows_ctx rows = {owner, allow_expr, allow_media, {}, {}};
    TRY(parser_block(self, style_row_item, &rows, error));
    *out = (struct ast_attr_list_ast_attr_list_pair){rows.attrs, rows.media};
    return true;
}

// vnext_decls.rs:516-566
static bool parser_parse_one_style_row(struct parser *self, struct slice owner, bool allow_expr,
                                       struct ast_attr *out, struct syntax_error *error) {
    struct token_kind kind = *parser_peek_kind(self);
    struct token_kind next = *parser_peek2(self);
    struct slice aname;
    struct syntax_span aspan;
    if (kind.kind == TOKEN_KIND_IDENT && next.kind == TOKEN_KIND_PUNCT && slice_is(next.punct, "=")) {
        aname = kind.ident;
        aspan = parser_next(self).span;
    } else if (kind.kind == TOKEN_KIND_IDENT && next.kind == TOKEN_KIND_PUNCT && slice_is(next.punct, ":")) {
        size_t index = self->pos + 2 < self->tokens.count ? self->pos + 2 : self->tokens.count - 1;
        const struct token_kind *v = &self->tokens.at[index].kind;
        struct slice value = TEXT("…");
        if (v->kind == TOKEN_KIND_STR)
            value = format("{:?}", v->str);
        else if (v->kind == TOKEN_KIND_NUMBER)
            value = format("{}", v->number);
        return parser_err(
            self, TEXT("syntax-expected-attr"),
            format("`{}:` is CSS's declaration; a line of `{}` is `attr=literal`: write `{}={}`", kind.ident,
                   owner, kind.ident, value),
            error);
    } else {
        return parser_err(self, TEXT("syntax-expected-attr"),
                          format("expected `attr=value` in `{}`, found {}", owner, parser_describe(&kind)),
                          error);
    }
    TRY(parser_check_property_owner(aname, aspan, owner, error));
    parser_next(self); // `=`
    struct expr value;
    TRY(parser_attr_value(self, &value, error));
    struct expr with_unit;
    TRY(parser_apply_physical_unit(self, value, &with_unit, error));
    TRY(parser_unquoted_unit(self, aname, &with_unit, error));
    if (!allow_expr) {
        bool timeline =
            slice_in(aname, "animation-timeline", "animationTimeline") && with_unit.kind == EXPR_IDENT;
        bool literal =
            with_unit.kind == EXPR_NUMBER || with_unit.kind == EXPR_STR || with_unit.kind == EXPR_BOOL;
        if (!timeline && !literal) {
            struct slice trimmed = owner;
            struct slice rest;
            while (slice_strip_prefix(trimmed, TEXT("style "), &rest))
                trimmed = rest;
            *error = (struct syntax_error){
                TEXT("contract-style-literal"),
                format(
                    "`{}` in `{}` must be a literal: a style is constant, or add parameters `style {}(...)` "
                    "for dynamic rows",
                    aname, owner, trimmed),
                aspan,
            };
            return false;
        }
    }
    parser_record_extent(self, aspan);
    *out = (struct ast_attr){.name = aname, .value = with_unit, .span = aspan, .written = true};
    return true;
}

// vnext_decls.rs:568-609
static bool parser_parse_amp_state_block(struct parser *self, struct slice owner, bool allow_expr,
                                         struct ast_attr_list *attrs, struct syntax_error *error) {
    parser_next(self); // `&`
    struct syntax_span colon;
    TRY(parser_expect_punct(self, TEXT(":"), &colon, error));
    struct slice_syntax_span_pair state_pair;
    TRY(parser_ident(self, &state_pair, error));
    struct slice state_name = state_pair.first;
    struct syntax_span sspan = state_pair.second;
    struct slice state = format(":{}", state_name);
    if (!slice_list_has(STATE_STATES, state_name)) {
        struct slice_list choices = {};
        EACH (s, STATE_STATES)
            PUSH(&choices, format("`:{}`", *s));
        struct syntax_span at = colon;
        at.end_col = sspan.end_col;
        *error = (struct syntax_error){
            TEXT("syntax-state"),
            format("`{}` is not a state Contract has; expected one of {}", state,
                   slice_join(choices, TEXT(", "))),
            at,
        };
        return false;
    }
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `&:state { ... }` was retired in Contract Slate v1: write `:state:` with "
                 "indented rows"),
            error);
    TRY(parser_eat_block_colon_newline(self, error));
    struct ast_attr_list_ast_attr_list_pair rows = {};
    TRY(parser_parse_indented_style_rows(self, format("{} {}", owner, state), allow_expr, false, &rows,
                                         error));
    EACH (a, rows.first) {
        a->name = state_attr(state, a->name);
        PUSH(attrs, *a);
    }
    return true;
}

// vnext_decls.rs:612-614
bool parser_at_media(const struct parser *self) {
    const struct token_kind *next = parser_peek2(self);
    return parser_at_punct(self, TEXT("@")) && next->kind == TOKEN_KIND_IDENT
           && slice_is(next->ident, "media");
}

// vnext_decls.rs:616-672
bool parser_parse_media_style_block(struct parser *self, struct slice owner, bool allow_expr, bool width_only,
                                    struct ast_attr_list *out, struct syntax_error *error) {
    struct cst_mark_option mm = parser_mark(self);
    struct syntax_span unused;
    parser_next(self); // `@`
    TRY(parser_expect_word(self, TEXT("media"), &unused, error));
    TRY(parser_expect_punct(self, TEXT("("), &unused, error));
    struct slice_syntax_span_pair feat_pair;
    TRY(parser_ident(self, &feat_pair, error));
    struct slice feat = feat_pair.first;
    struct syntax_span fspan = feat_pair.second;
    TRY(parser_expect_punct(self, TEXT(":"), &unused, error));
    const struct slice_bin_op_pair *feature = nullptr;
    EACH (f, WIDTH_FEATURES) {
        if (slice_equal(f->first, feat)) {
            feature = f;
            break;
        }
    }
    struct bin_op_f64_pair_option width = {};
    if (feature) {
        const struct token_kind *k = parser_peek_kind(self);
        double px = 0;
        bool numeric = true;
        if (k->kind == TOKEN_KIND_NUMBER)
            px = k->number;
        else if (k->kind == TOKEN_KIND_UNIT && slice_is(k->unit.unit, "px"))
            px = k->unit.value;
        else
            numeric = false;
        if (!numeric || !(isfinite(px) && px >= 0.0))
            return parser_err(self, TEXT("syntax-media-unsupported"),
                              format("write a nonnegative pixel width such as `@media ({}: 900px)`", feat),
                              error);
        parser_next(self);
        width = (struct bin_op_f64_pair_option){true, {feature->second, px}};
    } else if (!width_only && slice_is(feat, "prefers-reduced-motion")
               && parser_at_ident(self, TEXT("reduce"))) {
        parser_next(self);
    } else {
        struct slice hint;
        if (slice_is(feat, "prefers-color-scheme"))
            hint = TEXT("use `light-dark(lightVal, darkVal)` for color-scheme adaptation");
        else if (width_only)
            hint = TEXT("use `min-width` or `max-width` on an element and put reduced motion in a style");
        else
            hint = TEXT("use `min-width`, `max-width` or `prefers-reduced-motion: reduce`");
        *error = (struct syntax_error){
            TEXT("syntax-media-unsupported"),
            format("unsupported `@media` query in {}, {}", owner, hint),
            fspan,
        };
        return false;
    }
    TRY(parser_expect_punct(self, TEXT(")"), &unused, error));
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(self, TEXT("syntax-legacy-brace-block"),
                          TEXT("end the media query with `:` and indent its rows"), error);
    TRY(parser_eat_block_colon_newline(self, error));
    TRY(parser_media_rows(self, owner, allow_expr, width, fspan, out, error));
    parser_finish(self, mm, SYNTAX_KIND_MEDIA_BLOCK);
    return true;
}
