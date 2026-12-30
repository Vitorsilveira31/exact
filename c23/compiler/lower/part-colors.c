// contract/lower/src/part_colors.rs
#include "lower.h"
#include "dataset.h"

static const struct slice_slice_pair COLORS_1[] = {
    {TEXT("::selection color"), TEXT("exact-selection-color")},
    {TEXT("::selection background-color"), TEXT("exact-selection-background")},
    {TEXT("::backdrop background-color"), TEXT("exact-backdrop-color")},
    {TEXT("scrollbar-color"), TEXT("exact-scrollbar-color")},
};
static const struct slice_slice_pair_list COLORS = {(void *)COLORS_1, 4, 0};

struct slice_option part_colors_property(struct slice key) {
    EACH (row, COLORS)
        if (slice_equal(row->second, key))
            return (struct slice_option){true, row->first};
    return (struct slice_option){};
}

// part_colors.rs:16-18
struct slice_option part_colors_key(struct slice name) {
    EACH (row, COLORS)
        if (slice_equal(row->first, name))
            return (struct slice_option){true, row->second};
    return (struct slice_option){};
}

// part_colors.rs:26-39
bool part_colors_components(struct slice property, struct slice value, struct slice_list *out,
                            struct slice *error) {
    if (!slice_is(property, "scrollbar-color")) {
        *out = LIST_OF(struct slice_list, value);
        return true;
    }
    if (slice_is(slice_trim(value), "auto")) {
        *out = (struct slice_list){};
        return true;
    }
    struct slice_list pair = gradient_split_top(value, ' ');
    if (pair.count == 2) {
        *out = pair;
        return true;
    }
    *error = TEXT("scrollbar-color takes auto or a thumb color followed by a track color");
    return false;
}

// part_colors.rs:42-66
bool lower_lowerer_check_part_colors(struct lower_lowerer *self, const struct ast_attr *attr,
                                     const struct types_scope *scope, struct lower_error *error) {
    if (attr->value.kind != EXPR_STR)
        return error_err(TEXT("lower-attr-value"),
                         format("{} takes a literal color or Forma color token", attr->name), attr->span,
                         error);
    struct slice value = attr->value.str.text;
    struct syntax_span span = attr->value.str.span;
    struct types_ty string_ty = {.kind = TYPES_TY_STRING};
    if (slice_starts(attr->name, TEXT("::backdrop ")))
        return lower_lowerer_check_style(
            self, attr, LIST_OF(struct generated_style_id_list, GENERATED_STYLE_ID_BACKGROUND_COLOR),
            &string_ty, (struct font_use_list){}, scope, error);
    struct slice_list colors = {};
    struct slice message = {};
    if (!part_colors_components(attr->name, value, &colors, &message))
        return error_err(TEXT("lower-attr-value"), message, attr->span, error);
    EACH (color, colors) {
        struct ast_attr probe = *attr;
        probe.name = TEXT("color");
        probe.value = (struct expr){EXPR_STR, .str = {*color, span}};
        if (!lower_lowerer_check_style(self, &probe,
                                       LIST_OF(struct generated_style_id_list, GENERATED_STYLE_ID_TEXT_COLOR),
                                       &string_ty, (struct font_use_list){}, scope, error))
            return false;
    }
    return true;
}
