// contract/syntax/src/parser/keyframes.rs
#include "../syntax.h"

// The declaration's name, and the frames the block's items have read so far.
struct keyframe_items {
    struct slice name;
    struct keyframe_decl_list frames;
};

static bool at_line_end(const struct token_kind *k) {
    return k->kind == TOKEN_KIND_NEWLINE || k->kind == TOKEN_KIND_EOF || k->kind == TOKEN_KIND_DEDENT;
}

// keyframes.rs:12-98: one line of the block, which it pushes onto the frames.
static bool keyframe_item(void *context, struct parser *p, struct syntax_error *error) {
    struct keyframe_items *items = context;
    struct syntax_span line = parser_peek(p)->span;
    struct f64_list selectors = {};
    for (;;) {
        struct lexer_token token = parser_next(p);
        const struct token_kind *k = &token.kind;
        double offset = 0.0;
        // In any ASCII case, as CSS reads a keyword (CSS Values 4 §6.1).
        if (k->kind == TOKEN_KIND_IDENT && slice_equal_ignore_case(k->ident, TEXT("from")))
            offset = 0.0;
        else if (k->kind == TOKEN_KIND_IDENT && slice_equal_ignore_case(k->ident, TEXT("to")))
            offset = 100.0;
        else if (k->kind == TOKEN_KIND_NUMBER && parser_eat_punct(p, TEXT("%")))
            offset = k->number;
        else if (k->kind == TOKEN_KIND_INDENT) {
            *error = (struct syntax_error){TEXT("syntax-keyframe-selector"),
                                           TEXT("a keyframe is one line, its selector then its values: `50% "
                                                "opacity=0.5 rotate=\"-2deg\"`"),
                                           token.span};
            return false;
        } else {
            *error = (struct syntax_error){
                TEXT("syntax-keyframe-selector"),
                format("a keyframe starts with `from`, `to` or a percentage (`50%`), found {}",
                       parser_describe(k)),
                token.span};
            return false;
        }
        if (!(offset >= 0.0 && offset <= 100.0)) {
            *error = (struct syntax_error){
                TEXT("syntax-keyframe-selector"),
                format("a keyframe selector is between 0% and 100%, not {}%", offset), token.span};
            return false;
        }
        PUSH(&selectors, offset);
        if (!parser_eat_punct(p, TEXT(",")))
            break;
    }
    struct ast_attr_list attrs = {};
    while (!at_line_end(parser_peek_kind(p))) {
        const struct token_kind *kind = parser_peek_kind(p);
        const struct token_kind *next = parser_peek2(p);
        if (kind->kind != TOKEN_KIND_IDENT || next->kind != TOKEN_KIND_PUNCT || !slice_is(next->punct, "="))
            return parser_err(
                p, TEXT("syntax-expected-attr"),
                format("expected `property=literal` in a keyframe, found {}", parser_describe(kind)), error);
        struct slice aname = kind->ident;
        struct syntax_span aspan = parser_next(p).span;
        parser_next(p);
        struct expr attr_value;
        TRY(parser_attr_value(p, &attr_value, error));
        struct expr value;
        TRY(parser_apply_physical_unit(p, attr_value, &value, error));
        // Unknown units still refuse as unquoted lengths.
        TRY(parser_unquoted_unit(p, aname, &value, error));
        // A palette function (`color=accent()`, `color=tone("strong",
        // 0.4)`) is constant too: lowering folds it to its literal
        // from its arguments (LLP 1062 D9).
        if (value.kind != EXPR_NUMBER && value.kind != EXPR_STR && value.kind != EXPR_CALL) {
            *error = (struct syntax_error){TEXT("contract-keyframe-literal"),
                                           format("`{}` in `keyframes {}` must be a literal or a function of "
                                                  "literals: keyframes are constant",
                                                  aname, items->name),
                                           aspan};
            return false;
        }
        EACH (a, attrs)
            if (slice_equal(a->name, aname)) {
                *error = (struct syntax_error){TEXT("syntax-duplicate-attr"),
                                               format("attribute `{}` appears twice in one keyframe", aname),
                                               aspan};
                return false;
            }
        PUSH(&attrs, {aname, value, aspan, true});
    }
    TRY(parser_newline(p, error));
    PUSH(&items->frames, {selectors, attrs, line});
    return true;
}

// keyframes.rs:8-100
bool parser_keyframes_decl(struct parser *self, struct keyframes_decl *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("keyframes"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    TRY(parser_eat_block_colon_newline(self, error));
    struct keyframe_items items = {.name = name};
    TRY(parser_required_block(self, span, TEXT("keyframes"), keyframe_item, &items, error));
    *out = (struct keyframes_decl){name, items.frames, span};
    return true;
}
