// contract/syntax/src/parser/params.rs
#include "../syntax.h"

static bool params_item(void *context, struct parser *p, struct syntax_error *error) {
    struct component_param_list *list = context;
    struct component_param param;
    TRY(parser_param(p, &param, error));
    PUSH(list, param);
    return true;
}

// params.rs:10-22
bool parser_params_section(struct parser *self, struct component_param_list *out,
                           struct syntax_error *error) {
    struct syntax_span section = parser_next(self).span;
    TRY(parser_eat_block_colon_newline(self, error));
    struct component_param_list list = {};
    TRY(parser_required_block(self, section, TEXT("a `params` section"), params_item, &list, error));
    for (uint32_t i = 0; i < list.count; i++) {
        for (uint32_t j = 0; j < i; j++) {
            if (slice_equal(list.at[j].name, list.at[i].name))
                return parser_duplicate(TEXT("param"), list.at[i].name, list.at[i].span, list.at[j].span,
                                        error);
        }
    }
    *out = list;
    return true;
}

// params.rs:25-95
bool parser_param(struct parser *self, struct component_param *out, struct syntax_error *error) {
    // A field's name, a reserved word too (`if: color = …`).
    struct slice_syntax_span_pair field;
    TRY(parser_field_name(self, &field, error));
    struct slice name = field.first;
    struct syntax_span span = field.second;
    struct syntax_span colon;
    TRY(parser_expect_punct(self, TEXT(":"), &colon, error));
    // A kind with a hyphen (`box-shadow`) is one word.
    struct slice_syntax_span_pair word;
    TRY(parser_ident(self, &word, error));
    struct slice kind = word.first;
    struct syntax_span end = word.second;
    while (parser_at_punct(self, TEXT("-")) && parser_peek(self)->span.line == end.line
           && parser_peek(self)->span.col == end.end_col) {
        parser_next(self);
        struct slice_syntax_span_pair more;
        TRY(parser_ident(self, &more, error));
        kind = format("{}-{}", kind, more.first);
        end = more.second;
    }
    struct syntax_span equals;
    TRY(parser_expect_punct(self, TEXT("="), &equals, error));
    const struct token_kind *token = parser_peek_kind(self);
    if (token->kind != TOKEN_KIND_STR)
        return parser_err(
            self, TEXT("syntax-param-default"),
            format("param `{}`'s default is a string: a token's value, as a row writes it (`\"radius.md\"`)",
                   name),
            error);
    struct slice default_ = token->str;
    struct syntax_span default_span = parser_next(self).span;
    struct param_attr_list attrs = {};
    while (parser_peek_kind(self)->kind == TOKEN_KIND_IDENT) {
        struct slice attr = parser_peek_kind(self)->ident;
        struct syntax_span at = parser_next(self).span;
        if (!slice_list_has(ATTRIBUTES, attr)) {
            *error = (struct syntax_error){TEXT("syntax-param-attribute"),
                                           format("param `{}`: `{}` is no param attribute ({})", name, attr,
                                                  slice_join(ATTRIBUTES, TEXT(", "))),
                                           at};
            return false;
        }
        for (uint32_t i = 0; i < attrs.count; i++) {
            if (slice_equal(attrs.at[i].name, attr)) {
                *error = (struct syntax_error){TEXT("syntax-duplicate-declaration"),
                                               format("param `{}` says `{}` twice", name, attr), at};
                return false;
            }
        }
        struct syntax_span equals_attr;
        TRY(parser_expect_punct(self, TEXT("="), &equals_attr, error));
        const struct token_kind *value_token = parser_peek_kind(self);
        struct param_value value;
        if (value_token->kind == TOKEN_KIND_STR)
            value = (struct param_value){.kind = PARAM_VALUE_STR, .str = value_token->str};
        else if (value_token->kind == TOKEN_KIND_NUMBER)
            value = (struct param_value){.kind = PARAM_VALUE_NUMBER, .number = value_token->number};
        else
            return parser_err(self, TEXT("syntax-param-attribute"),
                              format("param `{}`'s `{}` is a string or a number", name, attr), error);
        parser_next(self);
        PUSH(&attrs, ((struct param_attr){attr, value, at}));
    }
    TRY(parser_newline(self, error));
    *out = (struct component_param){name, kind, default_, default_span, attrs, span};
    return true;
}
