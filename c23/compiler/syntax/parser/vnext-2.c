// contract/syntax/src/parser/vnext.rs
#include "../syntax.h"

static bool parser_parse_one_paren_arg(struct parser *self, struct slice tag, bool first,
                                       struct expr_list *positional, struct ast_attr_list *attrs,
                                       struct syntax_error *error);

// vnext.rs:388-546
bool parser_try_vnext_collection_method(struct parser *self, struct expr recv, struct slice field,
                                        struct syntax_span span, struct expr_option *out,
                                        struct syntax_error *error) {
    *out = (struct expr_option){};
    if (!slice_in(field, "find", "some", "every", "isSome", "isNone", "prepend", "append", "toggle"))
        return true;
    parser_next(self); // `(`
    struct expr_list args = {};
    TRY(parser_call_args(self, &args, error));
    if (slice_in(field, "isSome", "isNone")) {
        if (args.count) {
            *error = (struct syntax_error){TEXT("syntax-expected"),
                                           format("`.{}()` takes no arguments", field), span};
            return false;
        }
        struct slice var = parser_fresh_opt_var(self);
        bool is_some = slice_is(field, "isSome");
        struct expr some_arm = {EXPR_BOOL, .bool_ = {is_some, span}};
        struct expr none_arm = {EXPR_BOOL, .bool_ = {!is_some, span}};
        struct expr result = {EXPR_MATCH, .match = {BOX(recv), var, BOX(some_arm), BOX(none_arm), span}};
        *out = (struct expr_option){true, result};
        return true;
    }
    if (slice_in(field, "prepend", "append", "toggle")) {
        bool is_append = slice_is(field, "append");
        uint32_t max_args = is_append ? 1 : 2;
        if (args.count == 0 || args.count > max_args) {
            if (is_append)
                *error = (struct syntax_error){TEXT("syntax-expected"),
                                               TEXT("`.append(item)` takes exactly one argument"), span};
            else
                *error =
                    (struct syntax_error){TEXT("syntax-expected"),
                                          format("`.{}(item[, cap])` takes 1 or 2 arguments", field), span};
            return false;
        }
        struct expr item = args.at[0];
        bool has_cap = args.count == 2;
        struct expr cap = has_cap ? args.at[1] : (struct expr){};
        if (has_cap) {
            double n = cap.kind == EXPR_NUMBER ? cap.number.value : 0.0;
            bool valid = cap.kind == EXPR_NUMBER && isfinite(n) && n >= 1.0 && trunc(n) == n;
            if (!valid) {
                *error = (struct syntax_error){
                    TEXT("syntax-expected"),
                    format("`.{}(item, cap)` requires `cap` to be a positive integer literal", field),
                    expr_span(&cap)};
                return false;
            }
        }
        struct expr body;
        if (slice_is(field, "prepend")) {
            struct expr listed = {EXPR_LIST, .list = {LIST_OF(struct expr_list, item), span}};
            body = (struct expr){EXPR_CALL,
                                 .call = {TEXT("concat"), LIST_OF(struct expr_list, listed, recv), span}};
        } else if (is_append) {
            struct expr listed = {EXPR_LIST, .list = {LIST_OF(struct expr_list, item), span}};
            body = (struct expr){EXPR_CALL,
                                 .call = {TEXT("concat"), LIST_OF(struct expr_list, recv, listed), span}};
        } else {
            struct slice tl = parser_fresh_opt_var(self);
            struct slice tv = parser_fresh_opt_var(self);
            struct slice ti = parser_fresh_opt_var(self);
            struct expr tl_ref = {EXPR_IDENT, .ident = {tl, span}};
            struct expr tv_ref = {EXPR_IDENT, .ident = {tv, span}};
            struct expr ti_ref = {EXPR_IDENT, .ident = {ti, span}};
            struct expr cond = {EXPR_CALL,
                                .call = {TEXT("includes"), LIST_OF(struct expr_list, tl_ref, tv_ref), span}};
            struct expr not_tv = {EXPR_BINARY, .binary = {BIN_OP_NE, BOX(ti_ref), BOX(tv_ref), span}};
            struct expr pred = {EXPR_ARROW, .arrow = {LIST_OF(struct slice_list, ti), BOX(not_tv), span}};
            struct expr removed = {EXPR_CALL,
                                   .call = {TEXT("filter"), LIST_OF(struct expr_list, tl_ref, pred), span}};
            struct expr tv_list = {EXPR_LIST, .list = {LIST_OF(struct expr_list, tv_ref), span}};
            struct expr added = {EXPR_CALL,
                                 .call = {TEXT("concat"), LIST_OF(struct expr_list, tv_list, tl_ref), span}};
            struct expr branch = {EXPR_TERNARY, .ternary = {BOX(cond), BOX(removed), BOX(added), span}};
            struct expr inner = {EXPR_LET, .let = {tv, BOX(item), BOX(branch), span}};
            body = (struct expr){EXPR_LET, .let = {tl, BOX(recv), BOX(inner), span}};
        }
        if (has_cap) {
            struct expr start = {EXPR_NUMBER, .number = {0.0, span}};
            body = (struct expr){EXPR_CALL,
                                 .call = {TEXT("slice"), LIST_OF(struct expr_list, body, start, cap), span}};
        }
        *out = (struct expr_option){true, body};
        return true;
    }
    if (args.count != 1) {
        *error = (struct syntax_error){
            TEXT("syntax-expected"), format("`.{}(pred)` takes exactly one predicate callback", field), span};
        return false;
    }
    struct expr pred = args.at[0];
    struct expr lowered;
    if (slice_is(field, "find")) {
        struct expr filtered = {EXPR_CALL,
                                .call = {TEXT("filter"), LIST_OF(struct expr_list, recv, pred), span}};
        lowered =
            (struct expr){EXPR_CALL, .call = {TEXT("first"), LIST_OF(struct expr_list, filtered), span}};
    } else {
        struct expr mapped = {EXPR_CALL, .call = {TEXT("map"), LIST_OF(struct expr_list, recv, pred), span}};
        struct expr flag = {EXPR_BOOL, .bool_ = {slice_is(field, "some"), span}};
        struct expr includes = {EXPR_CALL,
                                .call = {TEXT("includes"), LIST_OF(struct expr_list, mapped, flag), span}};
        lowered = includes;
        if (slice_is(field, "every"))
            lowered = (struct expr){EXPR_UNARY, .unary = {UN_OP_NOT, BOX(includes), span}};
    }
    *out = (struct expr_option){true, lowered};
    return true;
}

// vnext.rs:549-572
bool parser_try_outcome_is(struct parser *self, struct expr lhs, struct expr_option *out,
                           struct syntax_error *error) {
    (void)error;
    *out = (struct expr_option){};
    if (!parser_at_ident(self, TEXT("is")))
        return true;
    struct syntax_span is_span = parser_peek(self)->span;
    const struct token_kind *word = parser_peek2(self);
    if (word->kind != TOKEN_KIND_IDENT)
        return true;
    struct outcome_variant_option variant = outcome_variant_from_name(word->ident);
    if (!variant.some)
        return true;
    parser_next(self); // `is`
    struct syntax_span variant_span = parser_next(self).span;
    struct syntax_span span = is_span;
    span.end_col = variant_span.end_col;
    struct expr result = {EXPR_OUTCOME_IS, .outcome_is = {BOX(lhs), variant.value, span}};
    *out = (struct expr_option){true, result};
    return true;
}

// vnext.rs:575-578
struct expr parser_parse_typed_hole(struct parser *self, struct syntax_span span) {
    PUSH(&name_spans_vnext_mut(&self->names)->holes, span);
    return (struct expr){EXPR_HOLE, .hole = span};
}

// vnext.rs:582-618
bool parser_at_percent_unit(const struct parser *self, const struct expr *left) {
    struct syntax_span at;
    if (left->kind == EXPR_NUMBER) {
        at = left->number.span;
    } else if (left->kind == EXPR_UNARY && left->unary.op == UN_OP_NEG
               && left->unary.operand->kind == EXPR_NUMBER) {
        at = left->unary.operand->number.span;
    } else {
        return false;
    }
    const struct lexer_token *next = parser_peek(self);
    if (!(next->kind.kind == TOKEN_KIND_PUNCT && slice_is(next->kind.punct, "%"))
        || next->span.line != at.line || next->span.col != at.end_col)
        return false;
    const struct token_kind *after =
        self->pos + 1 < self->tokens.count ? &self->tokens.at[self->pos + 1].kind : nullptr;
    const struct token_kind *after2 =
        self->pos + 2 < self->tokens.count ? &self->tokens.at[self->pos + 2].kind : nullptr;
    if (!after || after->kind == TOKEN_KIND_NEWLINE || after->kind == TOKEN_KIND_INDENT
        || after->kind == TOKEN_KIND_DEDENT || after->kind == TOKEN_KIND_EOF
        || (after->kind == TOKEN_KIND_PUNCT && slice_in(after->punct, ",", ")", "]", "}", ";", "{", ":")))
        return true;
    if (after->kind == TOKEN_KIND_IDENT && after2 && after2->kind == TOKEN_KIND_PUNCT
        && slice_is(after2->punct, "="))
        return true;
    if (after->kind == TOKEN_KIND_IDENT && after2 && after2->kind == TOKEN_KIND_PUNCT
        && slice_is(after2->punct, "."))
        return slice_list_has(PLATFORM_KEYS, after->ident);
    return false;
}

// vnext.rs:622-650
bool parser_apply_physical_unit(struct parser *self, struct expr value, struct expr *out,
                                struct syntax_error *error) {
    (void)error;
    if (value.kind != EXPR_NUMBER) {
        *out = value;
        return true;
    }
    double n = value.number.value;
    struct syntax_span at = value.number.span;
    if (parser_at_percent_unit(self, &value)) {
        struct syntax_span u_span = parser_next(self).span;
        struct syntax_span span = at;
        span.end_col = u_span.end_col;
        *out = (struct expr){EXPR_STR, .str = {format("{}%", vnext_format_unit_number(n)), span}};
        return true;
    }
    const struct lexer_token *next = parser_peek(self);
    if (next->span.line != at.line || next->span.col != at.end_col) {
        *out = value;
        return true;
    }
    if (next->kind.kind == TOKEN_KIND_IDENT && cst_is_known_unit(next->kind.ident)) {
        struct slice unit = next->kind.ident;
        struct syntax_span u_span = parser_next(self).span;
        struct syntax_span span = at;
        span.end_col = u_span.end_col;
        *out = (struct expr){EXPR_STR, .str = {format("{}{}", vnext_format_unit_number(n), unit), span}};
        return true;
    }
    *out = value;
    return true;
}

// vnext.rs:654-689
bool parser_parse_duration_expr(struct parser *self, struct expr *out, struct syntax_error *error) {
    if (parser_peek_kind(self)->kind == TOKEN_KIND_UNIT) {
        struct token_kind token = *parser_peek_kind(self);
        struct syntax_span span = parser_next(self).span;
        if (slice_is(token.unit.unit, "ms")) {
            *out = (struct expr){EXPR_NUMBER, .number = {token.unit.value, span}};
            return true;
        }
        if (slice_is(token.unit.unit, "s")) {
            *out = (struct expr){EXPR_NUMBER, .number = {token.unit.value * 1000.0, span}};
            return true;
        }
        *error = (struct syntax_error){
            TEXT("syntax-unit-mismatch"),
            format("timer duration expected milliseconds (`ms`) or seconds (`s`), not `{}`", token.unit.unit),
            span};
        return false;
    }
    struct expr e;
    TRY(parser_expr(self, &e, error));
    if (e.kind != EXPR_NUMBER) {
        *out = e;
        return true;
    }
    struct syntax_span at = e.number.span;
    const struct lexer_token *next = parser_peek(self);
    if (next->span.line != at.line || next->span.col != at.end_col) {
        *out = e;
        return true;
    }
    if (next->kind.kind == TOKEN_KIND_PUNCT && slice_is(next->kind.punct, "%")) {
        struct syntax_span span = at;
        span.end_col = next->span.end_col;
        *error = (struct syntax_error){
            TEXT("syntax-unit-mismatch"),
            TEXT("timer duration expected milliseconds (`ms`) or seconds (`s`), not `%`"), span};
        return false;
    }
    *out = e;
    return true;
}

// The state a discarded paren argument is parsed with.
struct discarded_paren_arg {
    struct slice tag;
    bool first;
};

// The `/-` item's parse: its attributes and positionals go nowhere.
static bool parser_discard_paren_arg(void *context, struct parser *p, struct syntax_error *error) {
    const struct discarded_paren_arg *arg = context;
    struct expr_list positional = {};
    struct ast_attr_list attrs = {};
    return parser_parse_one_paren_arg(p, arg->tag, arg->first, &positional, &attrs, error);
}

// vnext.rs:692-726
bool parser_parse_paren_element_args(struct parser *self, struct slice tag, struct expr_list *positional,
                                     struct ast_attr_list *attrs, struct syntax_error *error) {
    struct cst_mark_option pm = parser_mark(self);
    struct syntax_span open;
    TRY(parser_expect_punct(self, TEXT("("), &open, error));
    bool first = true;
    while (!parser_at_punct(self, TEXT(")")) && parser_peek_kind(self)->kind != TOKEN_KIND_EOF) {
        if (parser_at_slashdash(self)) {
            struct cst_mark_option sm = parser_mark(self);
            parser_next(self); // `/-`
            struct discarded_paren_arg arg = {tag, first};
            TRY(parser_discarding_unit(self, parser_discard_paren_arg, &arg, error));
            parser_finish(self, sm, SYNTAX_KIND_SLASHDASH_ITEM);
            first = false;
            if (!parser_eat_punct(self, TEXT(",")))
                break;
            continue;
        }
        TRY(parser_parse_one_paren_arg(self, tag, first, positional, attrs, error));
        first = false;
        if (!parser_eat_punct(self, TEXT(",")))
            break;
    }
    struct syntax_span close;
    TRY(parser_expect_punct(self, TEXT(")"), &close, error));
    parser_finish(self, pm, SYNTAX_KIND_PAREN_ARGS);
    return true;
}

// vnext.rs:728-821
static bool parser_parse_one_paren_arg(struct parser *self, struct slice tag, bool first,
                                       struct expr_list *positional, struct ast_attr_list *attrs,
                                       struct syntax_error *error) {
    struct cst_mark_option am = parser_mark(self);
    bool platform = parser_platform_attr_ahead(self);
    struct token_kind peek = *parser_peek_kind(self);
    struct token_kind peek2 = *parser_peek2(self);
    if (platform
        || (peek.kind == TOKEN_KIND_IDENT && peek2.kind == TOKEN_KIND_PUNCT && slice_is(peek2.punct, "="))) {
        struct slice raw_name;
        struct syntax_span aspan;
        if (platform) {
            struct slice_syntax_span_pair named = parser_platform_attr_name(self);
            raw_name = named.first;
            aspan = named.second;
        } else {
            raw_name = peek.ident;
            aspan = parser_next(self).span;
            parser_next(self); // `=`
        }
        struct expr value;
        TRY(parser_attr_value(self, &value, error));
        TRY(parser_apply_physical_unit(self, value, &value, error));
        TRY(parser_unquoted_unit(self, raw_name, &value, error));
        struct slice name = raw_name;
        if (slice_is(raw_name, "style") && value.kind != EXPR_STR && value.kind != EXPR_TEMPLATE)
            name = STYLE_LIST_ATTR;
        parser_record_extent(self, aspan);
        TRY(vnext_once(*attrs, name, aspan, error));
        struct ast_attr attr = {name, value, aspan, true};
        PUSH(attrs, attr);
    } else if (first && vnext_has_positional_slot(tag)) {
        struct expr value;
        TRY(parser_expr(self, &value, error));
        PUSH(positional, value);
    } else if (parser_boolean_attr(self, tag).some
               && (peek2.kind == TOKEN_KIND_PUNCT && slice_in(peek2.punct, ",", ")"))) {
        struct slice name = parser_boolean_attr(self, tag).value;
        struct syntax_span aspan = parser_next(self).span;
        TRY(vnext_once(*attrs, name, aspan, error));
        struct expr value = {EXPR_BOOL, .bool_ = {true, aspan}};
        struct ast_attr attr = {name, value, aspan, true};
        PUSH(attrs, attr);
    } else if (peek.kind == TOKEN_KIND_IDENT && peek2.kind == TOKEN_KIND_PUNCT
               && slice_in(peek2.punct, ",", ")")) {
        // Prop/attribute shorthand: `button(press=save, testId)` => `testId=testId`.
        struct lexer_token token = parser_next(self);
        struct slice name = token.kind.ident;
        struct syntax_span aspan = self->tokens.at[self->pos - 1].span;
        struct expr value = {EXPR_IDENT, .ident = {name, aspan}};
        if (slice_in(name, "document", "switch", "multiple") && slice_in(tag, "scroll", "input")) {
            PUSH(positional, value);
        } else {
            TRY(vnext_once(*attrs, name, aspan, error));
            struct ast_attr attr = {name, value, aspan, true};
            PUSH(attrs, attr);
        }
    } else {
        struct expr value;
        TRY(parser_expr(self, &value, error));
        PUSH(positional, value);
    }
    parser_finish(self, am, SYNTAX_KIND_ATTR);
    return true;
}
