// contract/syntax/src/parser/parts.rs
#include "../syntax.h"

struct part_block {
    struct slice within;
    bool literal;
    struct ast_attr_list declared;
};

static bool part_block_item(void *context, struct parser *p, struct syntax_error *error) {
    struct part_block *block = context;
    struct ast_attr_list rows = {};
    if (block->literal) {
        TRY(parser_literal_line(p, block->within, &rows, error));
    } else {
        struct expr_list positional = {};
        TRY(parser_attr_line(p, &positional, &rows, true, (struct slice_syntax_span_pair_option){}, error));
        TRY(parser_item_end(p, error));
    }
    if (!p->disabled)
        EXTEND(&block->declared, rows);
    return true;
}

// parts.rs:8-10
bool parser_at_part(const struct parser *self) {
    return parser_at_punct(self, TEXT("::"));
}

// parts.rs:14-16
bool parser_part(struct parser *self, struct slice owner, bool literal, struct ast_attr_list *attrs,
                 struct syntax_error *error) {
    return parser_part_in_state(self, owner, literal, attrs, TEXT(""), error);
}

// parts.rs:18-93
bool parser_part_in_state(struct parser *self, struct slice owner, bool literal, struct ast_attr_list *attrs,
                          struct slice state, struct syntax_error *error) {
    struct cst_mark_option pm = parser_mark(self);
    struct syntax_span span = parser_next(self).span; // `::`
    const struct token_kind *token = parser_peek_kind(self);
    if (token->kind != TOKEN_KIND_IDENT) {
        *error = (struct syntax_error){
            TEXT("syntax-part"),
            format("`::` begins a part, `::placeholder`; found {}", parser_describe(token)), span};
        return false;
    }
    struct slice name = token->ident;
    span.end_col = parser_next(self).span.end_col;
    struct slice part = format("{}::{}", state, name);
    struct slice refusal = {};
    bool refused = true;
    if (state.length && !(slice_in(state, ":hover", ":active") && slice_is(name, "slider-thumb"))) {
        refusal = format(
            "`{}` is unsupported. A range thumb accepts :hover::slider-thumb and :active::slider-thumb.",
            part);
    } else if (slice_list_has(PART_PSEUDOS, name)) {
        refused = false;
    } else if (slice_in(name, "before", "after")) {
        refusal = format("`{}` has no generated box in Contract: write what it would show as a child (a "
                         "`text`, an `image`), "
                         "which every host lays out, draws and reads aloud",
                         part);
    } else {
        refusal = format(
            "`{}` is unsupported. Use `::selection` for selected text, `::placeholder` on a text field, "
            "`::backdrop` on a dialog, `::color-swatch` on a color input, or a slider part on a range input.",
            part);
    }
    if (refused) {
        *error = (struct syntax_error){TEXT("syntax-part"), refusal, span};
        return false;
    }
    struct slice within = format("{} {}", owner, part);
    struct part_block block = {within, literal, {}};
    TRY(parser_block_or_brace(self, part_block_item, &block, error));
    parser_finish(self, pm, SYNTAX_KIND_PART_BLOCK);
    if (!block.declared.count) {
        *error = (struct syntax_error){
            TEXT("syntax-empty-block"),
            format("`{}` needs its declarations indented under it: `color=\"#6b7280\"`", part), span};
        return false;
    }
    EACH (a, block.declared) {
        TRY(parser_check_property_owner(a->name, a->span, within, error));
        struct slice attr_name = part_attr(part, a->name);
        for (uint32_t i = 0; i < attrs->count; i++) {
            if (slice_equal(attrs->at[i].name, attr_name)) {
                *error = (struct syntax_error){
                    TEXT("syntax-duplicate-attr"),
                    format("`{}` appears twice in `{}` of {}", a->name, part, owner), a->span};
                return false;
            }
        }
        struct ast_attr copy = *a;
        copy.name = attr_name;
        PUSH(attrs, copy);
    }
    return true;
}
