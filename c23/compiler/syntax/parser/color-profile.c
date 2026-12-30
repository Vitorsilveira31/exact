// contract/syntax/src/parser/color_profile.rs
#include "../syntax.h"

// color_profile.rs:8-34
bool parser_color_profile(struct parser *self, struct ast_file *file, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("color-profile"), &span, error));
    bool dashed = parser_eat_punct(self, TEXT("-")) && parser_eat_punct(self, TEXT("-"));
    const struct token_kind *next = parser_peek_kind(self);
    struct slice name;
    if (dashed && next->kind == TOKEN_KIND_IDENT) {
        name = format("--{}", next->ident);
        parser_next(self);
    } else {
        struct slice found = parser_describe(next);
        return parser_err(
            self, TEXT("syntax-color-profile-name"),
            format("a color profile's name is a dashed ident, as CSS's: `--brand`, found {}", found), error);
    }
    struct slice owner = format("color-profile {}", name);
    struct ast_attr_list attrs;
    TRY(parser_literal_line(self, owner, &attrs, error));
    TRY(names_unique_attrs(attrs, owner, error));
    EACH (p, file->color_profiles) {
        if (slice_equal(p->name, name))
            return parser_duplicate(TEXT("color-profile"), name, span, p->span, error);
    }
    PUSH(&file->color_profiles, {name, attrs, span});
    return true;
}
