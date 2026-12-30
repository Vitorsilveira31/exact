// contract/lower/src/warnings/text_styles.rs
#include "../lower.h"

// text_styles.rs:18-71
void lower_lowerer_record_text_style(struct lower_lowerer *self, struct slice tag, struct bool_option native,
                                     struct ast_attr_list expanded, struct syntax_span span,
                                     uint32_t instance) {
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map *styles = self->text_styles;
    if (!styles)
        return;
    struct lower_text_styles_text_style style = {.native = native,
                                                 .parent_horizontal_flex = self->parent_horizontal_flex};
    EACH_BACK (a, expanded)
        if (slice_in(a->name, "font", "font-size")) {
            style.font = (struct ast_attr_option){true, ast_attr_clone(a)};
            break;
        }
    EACH (a, expanded)
        if (slice_in(a->name, "width", "min-width", "max-width", "display", "position", "flex",
                     "flex-direction", "flex-basis", "flex-grow", "popover"))
            PUSH(&style.layout, ast_attr_clone(a));

    struct syntax_span_u32_slice_triple key = {span, instance, tag};
    bool fresh = false;
    struct lower_text_styles_text_style_option *known =
        syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_entry(styles, key, &fresh);
    if (fresh) {
        *known = (struct lower_text_styles_text_style_option){true, style};
        return;
    }
    // A shared slot can have different parents but the same own style.
    if (known->some
        && !bool_option_equal(known->value.parent_horizontal_flex, style.parent_horizontal_flex)) {
        known->value.parent_horizontal_flex = (struct bool_option){};
        style.parent_horizontal_flex = (struct bool_option){};
    }
    if (!lower_text_styles_text_style_option_equal(*known,
                                                   (struct lower_text_styles_text_style_option){true, style}))
        *known = (struct lower_text_styles_text_style_option){};
}
