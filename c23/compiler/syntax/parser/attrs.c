// contract/syntax/src/parser/attrs.rs
#include "../syntax.h"

static bool attrs_range_usage(struct syntax_span span, struct expr_list *out, struct syntax_error *error);

// Whether `name=` is next: an identifier and then `=`.
static bool name_equals_ahead(const struct parser *self) {
    return parser_peek_kind(self)->kind == TOKEN_KIND_IDENT && parser_peek2(self)->kind == TOKEN_KIND_PUNCT
           && slice_is(parser_peek2(self)->punct, "=");
}

// Whether the line of attributes ends here: a newline, the end of the file, or a `{` or `:` that opens a block.
static bool attr_line_ends(const struct parser *self) {
    const struct token_kind *kind = parser_peek_kind(self);
    return kind->kind == TOKEN_KIND_NEWLINE || kind->kind == TOKEN_KIND_EOF
           || (kind->kind == TOKEN_KIND_PUNCT && slice_in(kind->punct, "{", ":"));
}

static bool attr_named(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name))
            return true;
    return false;
}

// attrs.rs:5-12
static bool attrs_range_usage(struct syntax_span span, struct expr_list *out, struct syntax_error *error) {
    (void)out;
    *error = (struct syntax_error){
        TEXT("syntax-commit-text-range"),
        TEXT("Write `commitTextRange(range=saved, replacement=some(text))`, or "
             "`replacement=none` to only check the range."),
        span,
    };
    return false;
}

// attrs.rs:16-21
bool parser_at_continuation(const struct parser *self) {
    return name_equals_ahead(self) || parser_platform_attr_ahead(self);
}

// attrs.rs:25-125
bool parser_attr_line(struct parser *self, struct expr_list *positional, struct ast_attr_list *attrs,
                      bool continuation, struct slice_syntax_span_pair_option element,
                      struct syntax_error *error) {
    struct slice tag = element.some ? element.value.first : (struct slice){};
    while (!attr_line_ends(self)) {
        bool platform = parser_platform_attr_ahead(self);
        if (platform || name_equals_ahead(self)) {
            struct cst_mark_option mark = parser_mark(self);
            struct slice raw_name;
            struct syntax_span aspan;
            if (platform) {
                struct slice_syntax_span_pair platform_name = parser_platform_attr_name(self);
                raw_name = platform_name.first;
                aspan = platform_name.second;
            } else {
                struct slice name = parser_peek_kind(self)->ident;
                if (slice_is(name, "--"))
                    return parser_err(
                        self, TEXT("syntax-expected-attr"),
                        TEXT("A custom property needs a name after `--`. Write `--progress=1`, for example."),
                        error);
                raw_name = name;
                aspan = parser_bump(self);
                parser_bump(self);
            }
            size_t start = self->pos;
            struct syntax_span value_start = parser_peek(self)->span;
            struct expr value;
            struct syntax_error value_error;
            if (!parser_attr_value(self, &value, &value_error)) {
                *error = parser_view_write_error(self, value_error, element, start, !attrs->count);
                return false;
            }
            TRY(parser_apply_physical_unit(self, value, &value, error));
            if (slice_in(raw_name, "margin", "margin-top", "margin-bottom"))
                PUSH(&self->margin_ranges, {aspan, value_start, self->tokens.at[self->pos - 1].span});
            TRY(parser_unquoted_unit(self, raw_name, &value, error));
            struct slice name = raw_name;
            if (slice_is(raw_name, "style") && value.kind != EXPR_STR && value.kind != EXPR_TEMPLATE)
                name = STYLE_LIST_ATTR;
            parser_finish(self, mark, SYNTAX_KIND_ATTR);
            parser_record_extent(self, aspan);
            if (attr_named(*attrs, name)) {
                *error = (struct syntax_error){
                    TEXT("syntax-duplicate-attr"),
                    format("attribute `{}` appears twice on the same element", name), aspan};
                return false;
            }
            PUSH(attrs, ((struct ast_attr){.name = name, .value = value, .span = aspan, .written = true}));
        } else {
            struct slice_option boolean = parser_boolean_attr(self, tag);
            if (boolean.some) {
                struct syntax_span aspan = parser_bump(self);
                if (attr_named(*attrs, boolean.value))
                    return parser_err(self, TEXT("syntax-duplicate-attr"),
                                      format("attribute `{}` appears twice", boolean.value), error);
                PUSH(attrs, ((struct ast_attr){
                                .name = boolean.value,
                                .value = {.kind = EXPR_BOOL, .bool_ = {true, aspan}},
                                .span = aspan,
                                .written = true,
                            }));
            } else if (continuation) {
                return parser_err(self, TEXT("syntax-expected-attr"),
                                  format("a continued attribute line holds `name=value` pairs only, found {}",
                                         parser_describe(parser_peek_kind(self))),
                                  error);
            } else {
                size_t start = self->pos;
                struct expr value;
                struct syntax_error value_error;
                if (!parser_expr(self, &value, &value_error)) {
                    *error = parser_view_write_error(self, value_error, element, start, !positional->count);
                    return false;
                }
                PUSH(positional, value);
            }
        }
    }
    return true;
}

// attrs.rs:136-157
bool parser_attr_value(struct parser *self, struct expr *out, struct syntax_error *error) {
    size_t start = self->pos;
    struct expr value;
    TRY(parser_expr(self, &value, error));
    if (value.kind != EXPR_UNARY || value.unary.op != UN_OP_NEG || value.unary.operand->kind != EXPR_NUMBER) {
        *out = value;
        return true;
    }
    const struct expr *inner = value.unary.operand;
    struct syntax_span minus = value.unary.span;
    struct syntax_span span = minus;
    span.end_col = inner->number.span.line == minus.line ? inner->number.span.end_col : minus.end_col;
    *out = (struct expr){.kind = EXPR_NUMBER, .number = {-inner->number.value, span}};
    parser_record_expression(self, start, out);
    return true;
}

// attrs.rs:161-176
bool parser_unquoted_unit(const struct parser *self, struct slice attr, const struct expr *value,
                          struct syntax_error *error) {
    const struct token_kind *kind = parser_peek_kind(self);
    if (value->kind != EXPR_NUMBER || kind->kind != TOKEN_KIND_IDENT)
        return true;
    struct syntax_span at = value->number.span;
    struct syntax_span next = parser_peek(self)->span;
    if (next.line != at.line || next.col != at.end_col)
        return true;
    struct syntax_span span = at;
    span.end_col = next.end_col;
    *error = (struct syntax_error){
        TEXT("syntax-unquoted-length"),
        format("`{}={}{}` needs quotes: a value with a unit is a string, `{}=\"{}{}\"` (a bare number is "
               "pixels)",
               attr, value->number.value, kind->ident, attr, value->number.value, kind->ident),
        span,
    };
    return false;
}

// attrs.rs:179-197
bool parser_range_args(const struct parser *self, struct expr_list args, struct syntax_span span,
                       struct expr_list *out, struct syntax_error *error) {
    (void)self;
    struct expr values[2] = {};
    bool given[2] = {};
    EACH (arg, args) {
        int at = -1;
        if (arg->kind == EXPR_NAMED_ARG && slice_is(arg->named_arg.name, "range"))
            at = 0;
        else if (arg->kind == EXPR_NAMED_ARG && slice_is(arg->named_arg.name, "replacement"))
            at = 1;
        if (at < 0 || given[at])
            return attrs_range_usage(expr_span(arg), out, error);
        values[at] = *arg->named_arg.value;
        given[at] = true;
    }
    if (!given[0] || !given[1])
        return attrs_range_usage(span, out, error);
    *out = LIST_OF(struct expr_list, values[0], values[1]);
    return true;
}

// attrs.rs:199-236
bool parser_call_args(struct parser *self, struct expr_list *out, struct syntax_error *error) {
    struct expr_list args = {};
    size_t deepest = 0;
    while (!parser_at_punct(self, TEXT(")"))) {
        size_t start = self->pos;
        struct expr arg;
        struct size_option words = parser_dotted_name_ahead(self);
        if (words.some) {
            TRY(parser_dotted_arg(self, words.value, &arg, error));
        } else if (parser_peek_kind(self)->kind == TOKEN_KIND_IDENT
                   && parser_peek2(self)->kind == TOKEN_KIND_PUNCT
                   && slice_in(parser_peek2(self)->punct, "=", ":")) {
            struct slice_syntax_span_pair field = {};
            TRY(parser_field_name(self, &field, error));
            struct slice name = field.first;
            if (parser_at_punct(self, TEXT(":")))
                return parser_err(self, TEXT("syntax-named-argument"),
                                  format("named arguments use `{}=value`, not `{}: value`", name, name),
                                  error);
            struct syntax_span equals_span;
            TRY(parser_expect_punct(self, TEXT("="), &equals_span, error));
            struct expr value;
            TRY(parser_expr(self, &value, error));
            self->last++;
            arg = (struct expr){.kind = EXPR_NAMED_ARG, .named_arg = {name, BOX(value), field.second}};
        } else if (parser_arrow_ahead(self)) {
            TRY(parser_arrow(self, &arg, error));
        } else {
            TRY(parser_expr(self, &arg, error));
        }
        if (arg.kind == EXPR_NAMED_ARG)
            parser_record_expression(self, start, &arg);
        if (self->last > deepest)
            deepest = self->last;
        PUSH(&args, arg);
        if (!parser_eat_punct(self, TEXT(",")))
            break;
    }
    struct syntax_span close_span;
    TRY(parser_expect_punct(self, TEXT(")"), &close_span, error));
    self->last = deepest;
    *out = args;
    return true;
}
