// contract/lower/src/color_profile.rs
#include "lower.h"

// color_profile.rs:7-53
struct declaration_scope lower_lowerer_declare_color_profiles(struct lower_lowerer *self,
                                                              const struct ast_file *file) {
    struct slice_slice_slice_triple_list declarations = {};
    EACH (p, file->color_profiles) {
        struct slice_option src = {};
        struct slice intent = TEXT("relative-colorimetric");
        EACH (a, p->attrs) {
            if (slice_is(a->name, "src") && a->value.kind == EXPR_STR && a->value.str.text.length)
                src = (struct slice_option){true, a->value.str.text};
            else if (slice_is(a->name, "rendering-intent") && a->value.kind == EXPR_STR
                     && slice_in(a->value.str.text, "relative-colorimetric", "absolute-colorimetric",
                                 "perceptual", "saturation"))
                intent = a->value.str.text;
            else
                PUSH(&self->errors,
                     ((struct lower_error){
                         TEXT("lower-color-profile"),
                         format("`color-profile {}`: `{}` is not a descriptor here; a profile takes "
                                "`src` (an ICC file in the app's assets) and `rendering-intent` "
                                "(relative-colorimetric, absolute-colorimetric, perceptual or "
                                "saturation)",
                                p->name, a->name),
                         a->span}));
        }
        if (src.some) {
            PUSH(&declarations, {p->name, src.value, intent});
            plan_builder_color_profile(&self->b, p->name, src.value, intent);
        } else {
            PUSH(&self->errors, ((struct lower_error){TEXT("lower-color-profile"),
                                                      format("`color-profile {}` needs `src`, the ICC file: "
                                                             "`src=\"assets/brand.icc\"`",
                                                             p->name),
                                                      p->span}));
        }
    }
    return profiled_declarations(declarations);
}
