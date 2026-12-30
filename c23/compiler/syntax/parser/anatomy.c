// contract/syntax/src/parser/anatomy.rs
#include "../syntax.h"

static bool parser_part_decl(struct parser *self, struct part_decl *out, struct syntax_error *error);

static bool parts_section_item(void *context, struct parser *self, struct syntax_error *error) {
    struct part_decl_list *list = context;
    struct part_decl part;
    TRY(parser_part_decl(self, &part, error));
    PUSH(list, part);
    return true;
}

// anatomy.rs:10-22
bool parser_parts_section(struct parser *self, struct part_decl_list *out, struct syntax_error *error) {
    struct syntax_span section = parser_next(self).span;
    TRY(parser_eat_block_colon_newline(self, error));
    struct part_decl_list list = {};
    TRY(parser_required_block(self, section, TEXT("a `parts` section"), parts_section_item, &list, error));
    for (uint32_t i = 0; i < list.count; i++)
        for (uint32_t j = 0; j < i; j++)
            if (slice_equal(list.at[j].name, list.at[i].name))
                return parser_duplicate(TEXT("part"), list.at[i].name, list.at[i].span, list.at[j].span,
                                        error);
    *out = list;
    return true;
}

// anatomy.rs:25-40
// `surface: paint shape space`.
static bool parser_part_decl(struct parser *self, struct part_decl *out, struct syntax_error *error) {
    struct slice_syntax_span_pair field = {};
    TRY(parser_field_name(self, &field, error));
    struct slice name = field.first;
    struct syntax_span span = field.second;
    struct syntax_span colon_span;
    TRY(parser_expect_punct(self, TEXT(":"), &colon_span, error));
    struct slice_syntax_span_pair_list groups = {};
    while (parser_peek_kind(self)->kind == TOKEN_KIND_IDENT) {
        struct slice_syntax_span_pair group;
        TRY(parser_ident(self, &group, error));
        PUSH(&groups, group);
    }
    if (!groups.count)
        return parser_err(self, TEXT("syntax-part-groups"),
                          format("part `{}` names the row groups it takes (`{}: paint space`)", name, name),
                          error);
    TRY(parser_newline(self, error));
    *out = (struct part_decl){name, groups, span};
    return true;
}
