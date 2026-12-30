// contract/syntax/src/parser/decorations.rs
#include "../syntax.h"

// The attribute rows of a style block, with the owner their errors name.
struct style_rows {
    struct slice owner;
    struct ast_attr_list attrs;
};

// One line of a decoration's block: its `attr=literal` pairs join the rows.
static bool decoration_row(void *context, struct parser *p, struct syntax_error *error) {
    struct style_rows *rows = context;
    struct ast_attr_list line;
    TRY(parser_literal_line(p, rows->owner, &line, error));
    EXTEND(&rows->attrs, line);
    return true;
}

// One line of an atom's block: a `:state` part or more `attr=literal` pairs.
static bool atom_row(void *context, struct parser *p, struct syntax_error *error) {
    struct style_rows *rows = context;
    if (parser_at_state(p))
        return parser_state_part(p, format("`{}`", rows->owner), true, &rows->attrs, error);
    struct ast_attr_list line;
    TRY(parser_literal_line(p, rows->owner, &line, error));
    EXTEND(&rows->attrs, line);
    return true;
}

// decorations.rs:5-29
bool parser_decoration(struct parser *self, struct style_decl *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("decoration"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct slice owner = format("decoration {}", name);
    struct style_rows rows = {owner, {}};
    if (parser_at_punct(self, TEXT(":")) || parser_peek_kind(self)->kind == TOKEN_KIND_NEWLINE
        || parser_peek_kind(self)->kind == TOKEN_KIND_EOF) {
        TRY(parser_eat_block_colon_newline(self, error));
        TRY(parser_block(self, decoration_row, &rows, error));
    } else {
        TRY(parser_literal_line(self, owner, &rows.attrs, error));
    }
    TRY(names_unique_attrs(rows.attrs, owner, error));
    *out = (struct style_decl){
        .name = name,
        .attrs = rows.attrs,
        .span = span,
    };
    return true;
}

// decorations.rs:35-57
bool parser_atom(struct parser *self, struct style_decl *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("atom"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct slice owner = format("atom {}", name);
    struct style_rows rows = {owner, {}};
    TRY(parser_literal_line(self, owner, &rows.attrs, error));
    TRY(parser_block(self, atom_row, &rows, error));
    TRY(names_unique_attrs(rows.attrs, owner, error));
    *out = (struct style_decl){
        .name = name,
        .attrs = rows.attrs,
        .span = span,
    };
    return true;
}
