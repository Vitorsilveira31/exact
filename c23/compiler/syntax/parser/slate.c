// contract/syntax/src/parser/slate.rs
#include "../syntax.h"

static bool parser_parse_one_enum_variant(struct parser *self, struct variant_decl *out,
                                          struct syntax_error *error);
static bool parser_discard_enum_variant(void *context, struct parser *p, struct variant_decl *out,
                                        struct syntax_error *error);
static bool parser_slate_enum_member(void *context, struct parser *p, struct syntax_error *error);
static bool parser_slate_discard_field(void *context, struct parser *p, struct syntax_error *error);
static bool parser_slate_match_arm(void *context, struct parser *p,
                                   struct match_pattern_expr_syntax_span_triple *out,
                                   struct syntax_error *error);
static bool parser_slate_refuse(struct syntax_span span, struct slice message, struct syntax_error *error);
static bool parser_slate_upper_start(struct slice name);

// slate.rs:24-31
bool parser_eat_block_colon(struct parser *self) {
    if (parser_at_punct(self, TEXT(":"))
        && (parser_peek2(self)->kind == TOKEN_KIND_NEWLINE || parser_peek2(self)->kind == TOKEN_KIND_EOF)) {
        parser_next(self);
        return true;
    }
    return false;
}

// slate.rs:35-38
bool parser_eat_block_colon_newline(struct parser *self, struct syntax_error *error) {
    parser_eat_block_colon(self);
    return parser_newline(self, error);
}

// slate.rs:40-104
bool parser_field_default(struct parser *self, const struct type_expr *ty, struct field_default *out,
                          struct syntax_error *error) {
    struct syntax_span span = parser_peek(self)->span;
    bool optional = ty->kind == TYPE_EXPR_OPTION;
    const struct type_expr *scalar = optional ? ty->option.item : ty;
    struct slice expected =
        TEXT("use a literal of the field's type: a bool, finite number or string, `none` for an "
             "optional field or `[]` for a list");
    bool negative = parser_eat_punct(self, TEXT("-"));
    struct lexer_token token = parser_next(self);
    struct slice name;
    struct field_literal literal;
    if (token.kind.kind == TOKEN_KIND_NUMBER) {
        struct slice digits = parser_number_spelling(self, token.span);
        double value = token.kind.number;
        struct slice text = digits;
        if (negative) {
            value = -value;
            text = format("-{}", digits);
        }
        name = TEXT("number");
        literal = (struct field_literal){FIELD_LITERAL_NUMBER, .number = {value, text}};
    } else if (negative) {
        return parser_slate_refuse(span, expected, error);
    } else if (token.kind.kind == TOKEN_KIND_IDENT
               && (slice_is(token.kind.ident, "true") || slice_is(token.kind.ident, "false"))) {
        name = TEXT("bool");
        literal = (struct field_literal){FIELD_LITERAL_BOOL, .bool_ = slice_is(token.kind.ident, "true")};
    } else if (token.kind.kind == TOKEN_KIND_STR) {
        name = TEXT("string");
        literal = (struct field_literal){FIELD_LITERAL_STRING, .string = token.kind.str};
    } else if (token.kind.kind == TOKEN_KIND_IDENT && slice_is(token.kind.ident, "none") && optional) {
        name = TEXT("none");
        literal = (struct field_literal){FIELD_LITERAL_NONE};
    } else if (token.kind.kind == TOKEN_KIND_PUNCT && slice_is(token.kind.punct, "[")
               && parser_at_punct(self, TEXT("]"))
               && (scalar->kind == TYPE_EXPR_LIST || scalar->kind == TYPE_EXPR_BOUNDED_LIST)) {
        parser_next(self);
        name = TEXT("list");
        literal = (struct field_literal){FIELD_LITERAL_EMPTY_LIST};
    } else {
        return parser_slate_refuse(span, expected, error);
    }
    const struct token_kind *after = parser_peek_kind(self);
    if (!((after->kind == TOKEN_KIND_PUNCT && slice_in(after->punct, ",", ";", "}"))
          || after->kind == TOKEN_KIND_NEWLINE))
        return parser_slate_refuse(span, expected, error);
    bool accepted = (slice_is(name, "none") && optional)
                    || (slice_is(name, "list")
                        && (scalar->kind == TYPE_EXPR_LIST || scalar->kind == TYPE_EXPR_BOUNDED_LIST))
                    || (scalar->kind == TYPE_EXPR_NAMED && slice_equal(scalar->named.name, name))
                    || (slice_is(name, "string") && scalar->kind == TYPE_EXPR_ENUM)
                    || (slice_is(name, "string") && scalar->kind == TYPE_EXPR_NAMED
                        && !slice_is(scalar->named.name, "number") && !slice_is(scalar->named.name, "bool"));
    if (!accepted) {
        if (scalar->kind == TYPE_EXPR_NAMED)
            return parser_slate_refuse(
                span, format("expected a `{}` default, found a `{}` literal", scalar->named.name, name),
                error);
        return parser_slate_refuse(span, expected, error);
    }
    *out = (struct field_default){literal, optional, span};
    return true;
}

// slate.rs:107-113
struct u32_option parser_byte_bound(struct parser *self, struct syntax_span field) {
    struct u32_option none = {};
    struct slice_option line = parser_authored_line(self, field);
    if (!line.some)
        return none;
    struct slice before, comment, rest, least, most;
    if (!slice_rsplit_once(line.value, TEXT("//"), &before, &comment))
        return none;
    if (!slice_strip_suffix(slice_trim(comment), TEXT(" bytes."), &rest))
        return none;
    if (!slice_split_once(rest, TEXT(" to "), &least, &most))
        return none;
    uint32_t lowest, highest;
    if (!slice_u32(least, &lowest) || !slice_u32(most, &highest))
        return none;
    return (struct u32_option){true, highest};
}

// slate.rs:116-203
bool parser_slate_type_decl(struct parser *self, struct ast_shape_decl *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("type"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct slice shape_name = name;
    struct syntax_span ignored;
    TRY(parser_expect_punct(self, TEXT("="), &ignored, error));
    struct cst_mark_option bm = parser_mark(self);
    TRY(parser_expect_punct(self, TEXT("{"), &ignored, error));
    struct ast_field_list fields = {};
    for (;;) {
        while (parser_peek_kind(self)->kind == TOKEN_KIND_NEWLINE
               || (parser_peek_kind(self)->kind == TOKEN_KIND_PUNCT
                   && slice_in(parser_peek_kind(self)->punct, ",", ";")))
            parser_next(self);
        if (parser_at_punct(self, TEXT("}")) || parser_peek_kind(self)->kind == TOKEN_KIND_EOF)
            break;
        if (parser_at_slashdash(self)) {
            struct cst_mark_option sm = parser_mark(self);
            parser_next(self);
            TRY(parser_discarding_unit(self, parser_slate_discard_field, &shape_name, error));
            parser_finish(self, sm, SYNTAX_KIND_SLASHDASH_ITEM);
            continue;
        }
        struct slice_syntax_span_pair field_span;
        TRY(parser_field_name(self, &field_span, error));
        struct slice fname = field_span.first;
        struct syntax_span fspan = field_span.second;
        TRY(parser_expect_punct(self, TEXT(":"), &ignored, error));
        struct type_expr ty;
        TRY(parser_type_expr(self, &ty, error));
        struct refinement_target target = {REFINEMENT_TARGET_SHAPE_FIELD, .shape_field = {shape_name, fname}};
        struct scalar_refinement_option refinement;
        TRY(parser_parse_optional_refinement(self, target, &refinement, error));
        struct slice_slice_pair key = {shape_name, fname};
        if (parser_eat_punct(self, TEXT("="))) {
            struct field_default def;
            TRY(parser_field_default(self, &ty, &def, error));
            slice_slice_pair_field_default_map_put(&name_spans_vnext_mut(&self->names)->field_defaults, key,
                                                   def);
        }
        struct u32_option most = parser_byte_bound(self, fspan);
        if (most.some)
            slice_slice_pair_u32_map_put(&name_spans_vnext_mut(&self->names)->byte_bounds, key, most.value);
        PUSH(&fields, {fname, ty, fspan});
        if (!parser_eat_punct(self, TEXT(",")) && !parser_eat_punct(self, TEXT(";"))
            && !(parser_peek_kind(self)->kind == TOKEN_KIND_NEWLINE
                 || (parser_peek_kind(self)->kind == TOKEN_KIND_PUNCT
                     && slice_is(parser_peek_kind(self)->punct, "}"))))
            return parser_err(self, TEXT("syntax-expected"),
                              format("expected `,`, newline, or `}}` after field in `type {}`, found {}",
                                     shape_name, parser_describe(parser_peek_kind(self))),
                              error);
    }
    TRY(parser_expect_punct(self, TEXT("}"), &ignored, error));
    parser_finish(self, bm, SYNTAX_KIND_BRACE_BLOCK);
    TRY(parser_newline(self, error));
    for (uint32_t i = 0; i < fields.count; i++) {
        const struct ast_field *field = &fields.at[i];
        for (const struct ast_field *prior = fields.at; prior < field; prior++)
            if (slice_equal(prior->name, field->name))
                return parser_duplicate(TEXT("shape field"), field->name, field->span, prior->span, error);
    }
    *out = (struct ast_shape_decl){name, fields, span};
    return true;
}

// slate.rs:207-220
bool parser_is_slate_enum_eq_ahead(const struct parser *self) {
    // `self.pos` is at `enum`; `+1` is name; `+2` is `=`.
    size_t i = self->pos + 3;
    while (i < self->tokens.count
           && (self->tokens.at[i].kind.kind == TOKEN_KIND_NEWLINE
               || self->tokens.at[i].kind.kind == TOKEN_KIND_INDENT
               || (self->tokens.at[i].kind.kind == TOKEN_KIND_PUNCT
                   && slice_is(self->tokens.at[i].kind.punct, "|"))))
        i++;
    return i < self->tokens.count && self->tokens.at[i].kind.kind == TOKEN_KIND_IDENT
           && parser_slate_upper_start(self->tokens.at[i].kind.ident);
}

// slate.rs:223-242
bool parser_enum_members(struct parser *self,
                         bool (*member)(void *context, struct parser *, struct syntax_error *error),
                         void *context, struct syntax_error *error) {
    struct syntax_span ignored;
    TRY(parser_expect_punct(self, TEXT("="), &ignored, error));
    if (parser_peek_kind(self)->kind == TOKEN_KIND_NEWLINE && parser_peek2(self)->kind == TOKEN_KIND_INDENT) {
        parser_bump(self);
        parser_bump(self);
        while (parser_block_more(self)) {
            TRY(member(context, self, error));
            TRY(parser_newline(self, error));
        }
    } else {
        TRY(member(context, self, error));
        while (parser_at_punct(self, TEXT("|")))
            TRY(member(context, self, error));
        TRY(parser_newline(self, error));
    }
    return true;
}

// slate.rs:245-280
bool parser_slate_enum_eq_decl(struct parser *self, struct ast_enum_decl *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("enum"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct variant_decl_list variants = {};
    TRY(parser_enum_members(self, parser_slate_enum_member, &variants, error));
    if (variants.count == 0) {
        *error = (struct syntax_error){TEXT("syntax-enum-empty"),
                                       format("`enum {}` must declare at least one variant", name), span};
        return false;
    }
    for (uint32_t i = 0; i < variants.count; i++) {
        const struct variant_decl *variant = &variants.at[i];
        for (const struct variant_decl *prior = variants.at; prior < variant; prior++)
            if (slice_equal(prior->name, variant->name))
                return parser_duplicate(TEXT("enum variant"), variant->name, variant->span, prior->span,
                                        error);
    }
    *out = (struct ast_enum_decl){name, variants, span};
    return true;
}

// slate.rs:282-317
static bool parser_parse_one_enum_variant(struct parser *self, struct variant_decl *out,
                                          struct syntax_error *error) {
    parser_eat_punct(self, TEXT("|"));
    struct slice_syntax_span_pair ident;
    TRY(parser_ident(self, &ident, error));
    struct slice vname = ident.first;
    struct syntax_span vspan = ident.second;
    if (!parser_slate_upper_start(vname)) {
        *error = (struct syntax_error){TEXT("syntax-enum-variant"),
                                       format("enum variant `{}` must start with an uppercase letter", vname),
                                       vspan};
        return false;
    }
    struct ast_field_list fields = {};
    if (parser_eat_punct(self, TEXT("("))) {
        while (!parser_at_punct(self, TEXT(")")) && parser_peek_kind(self)->kind != TOKEN_KIND_EOF) {
            struct slice_syntax_span_pair field_span;
            TRY(parser_field_name(self, &field_span, error));
            struct slice fname = field_span.first;
            struct syntax_span fspan = field_span.second;
            for (const struct ast_field *prior = fields.at; prior < fields.at + fields.count; prior++)
                if (slice_equal(prior->name, fname))
                    return parser_duplicate(TEXT("variant field"), fname, fspan, prior->span, error);
            struct syntax_span ignored;
            TRY(parser_expect_punct(self, TEXT(":"), &ignored, error));
            struct type_expr ty;
            TRY(parser_type_expr(self, &ty, error));
            PUSH(&fields, {fname, ty, fspan});
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
        struct syntax_span ignored;
        TRY(parser_expect_punct(self, TEXT(")"), &ignored, error));
    }
    *out = (struct variant_decl){vname, fields, vspan};
    return true;
}

// slate.rs:320-340
bool parser_eat_tag_hash_id(struct parser *self, struct syntax_span tag_span, struct ast_attr_list *attrs,
                            struct syntax_span *out, struct syntax_error *error) {
    if (parser_at_punct(self, TEXT("#")) && parser_peek(self)->span.line == tag_span.line
        && parser_peek(self)->span.col == tag_span.end_col) {
        struct syntax_span hash_span = parser_next(self).span;
        struct slice_syntax_span_pair id;
        TRY(parser_ident(self, &id, error));
        struct syntax_span full_span = hash_span;
        full_span.end_col = id.second.end_col;
        PUSH(attrs, {TEXT("id"), {EXPR_STR, .str = {id.first, id.second}}, full_span, true});
        *out = full_span;
        return true;
    }
    *out = tag_span;
    return true;
}

// slate.rs:343-373
bool parser_parse_slate_style_when(struct parser *self, struct slice owner, bool allow_expr,
                                   struct ast_attr_list *out, struct syntax_error *error) {
    struct cst_mark_option mm = parser_mark(self);
    struct syntax_span wspan;
    TRY(parser_expect_word(self, TEXT("when"), &wspan, error));
    struct slice_syntax_span_pair root;
    TRY(parser_ident(self, &root, error));
    struct syntax_span ignored;
    TRY(parser_expect_punct(self, TEXT("."), &ignored, error));
    struct slice_syntax_span_pair field;
    TRY(parser_ident(self, &field, error));
    if (!slice_is(root.first, "env") || !slice_is(field.first, "reducedMotion")) {
        *error = (struct syntax_error){TEXT("syntax-media-unsupported"),
                                       format("`when {}.{}:` is not admitted in `style`; use `when "
                                              "env.reducedMotion:` (or `light-dark(...)` for "
                                              "color-scheme)",
                                              root.first, field.first),
                                       field.second};
        return false;
    }
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `when env.reducedMotion { ... }` was retired in Contract Slate v1: write `when "
                 "env.reducedMotion:` with indented rows"),
            error);
    TRY(parser_eat_block_colon_newline(self, error));
    TRY(parser_media_rows(self, owner, allow_expr, (struct bin_op_f64_pair_option){}, wspan, out, error));
    parser_finish(self, mm, SYNTAX_KIND_MEDIA_BLOCK);
    return true;
}

// slate.rs:376-415
bool parser_slate_indented_match_expr(struct parser *self, struct expr subject, size_t below,
                                      struct syntax_span span, struct expr *out, struct syntax_error *error) {
    struct syntax_span ignored;
    TRY(parser_expect_punct(self, TEXT(":"), &ignored, error));
    TRY(parser_newline(self, error));
    if (parser_peek_kind(self)->kind != TOKEN_KIND_INDENT)
        return parser_err(self, TEXT("syntax-empty-block"),
                          TEXT("`match` expression needs an indented block of `Pattern: expr` arms"), error);
    parser_next(self); // Indent
    struct match_pattern_expr_syntax_span_triple_list arms = {};
    while (parser_block_more(self)) {
        if (parser_at_slashdash(self)) {
            struct cst_mark_option sm = parser_mark(self);
            parser_next(self);
            struct match_pattern_expr_syntax_span_triple discarded;
            TRY(parser_discarding_match_pattern_expr_syntax_span_triple(self, parser_slate_match_arm, &span,
                                                                        &discarded, error));
            parser_finish(self, sm, SYNTAX_KIND_SLASHDASH_ITEM);
            continue;
        }
        struct match_pattern_expr_syntax_span_triple arm;
        TRY(parser_slate_match_arm(&span, self, &arm, error));
        PUSH(&arms, arm);
        below = below > self->last ? below : self->last;
    }
    TRY(parser_built(self, below, span, error));
    return parser_match_value(subject, arms, span, out, error);
}

// Discarded field of a `type`: read and checked, then dropped.
static bool parser_slate_discard_field(void *context, struct parser *p, struct syntax_error *error) {
    const struct slice *shape_name = context;
    struct slice_syntax_span_pair field;
    TRY(parser_field_name(p, &field, error));
    struct syntax_span ignored;
    TRY(parser_expect_punct(p, TEXT(":"), &ignored, error));
    struct type_expr ty;
    TRY(parser_type_expr(p, &ty, error));
    struct refinement_target target = {REFINEMENT_TARGET_SHAPE_FIELD, .shape_field = {*shape_name, TEXT("")}};
    struct scalar_refinement_option refinement;
    TRY(parser_parse_optional_refinement(p, target, &refinement, error));
    if (parser_eat_punct(p, TEXT("="))) {
        struct field_default def;
        TRY(parser_field_default(p, &ty, &def, error));
    }
    return true;
}

// The discarded variant of an enum: the discard helper takes a context, the parser does not.
static bool parser_discard_enum_variant(void *context, struct parser *p, struct variant_decl *out,
                                        struct syntax_error *error) {
    (void)context;
    return parser_parse_one_enum_variant(p, out, error);
}

// One member of an `enum`: a disabled variant is read and dropped, any other is kept.
static bool parser_slate_enum_member(void *context, struct parser *p, struct syntax_error *error) {
    struct variant_decl_list *variants = context;
    if (parser_at_slashdash(p)) {
        struct cst_mark_option sm = parser_mark(p);
        parser_bump(p);
        struct variant_decl discarded;
        TRY(parser_discarding_variant_decl(p, parser_discard_enum_variant, NULL, &discarded, error));
        parser_finish(p, sm, SYNTAX_KIND_SLASHDASH_ITEM);
    } else {
        struct variant_decl variant;
        TRY(parser_parse_one_enum_variant(p, &variant, error));
        PUSH(variants, variant);
    }
    return true;
}

// One `Pattern: expr` arm of an indented `match`, and where its pattern starts.
static bool parser_slate_match_arm(void *context, struct parser *p,
                                   struct match_pattern_expr_syntax_span_triple *out,
                                   struct syntax_error *error) {
    const struct syntax_span *span = context;
    struct match_pattern_syntax_span_pair pattern;
    TRY(parser_match_case(p, *span, &pattern, error));
    if (!parser_eat_punct(p, TEXT(":"))) {
        struct syntax_span ignored;
        TRY(parser_expect_punct(p, TEXT("=>"), &ignored, error));
    }
    struct expr body;
    TRY(parser_expr(p, &body, error));
    TRY(parser_newline(p, error));
    *out = (struct match_pattern_expr_syntax_span_triple){pattern.first, body, pattern.second};
    return true;
}

// The refusal of a field default that is not a literal of the field's type.
static bool parser_slate_refuse(struct syntax_span span, struct slice message, struct syntax_error *error) {
    *error = (struct syntax_error){TEXT("syntax-expected"), message, span};
    return false;
}

// Whether a name starts with an ASCII uppercase letter.
static bool parser_slate_upper_start(struct slice name) {
    return name.length > 0 && name.at[0] >= 'A' && name.at[0] <= 'Z';
}
