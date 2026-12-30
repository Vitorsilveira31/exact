// contract/types/src/checks/open_url.rs
#include "../types.h"

#define OPEN_URL_USAGE                                                                                       \
    TEXT("`openURL` takes the URL, then optionally the `id` of the element whose `change` hears `opened` "   \
         "or `failed`: `openURL(url)`, `openURL(url, \"opened\")`")

// open_url.rs:8-24
bool open_url_args(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes,
                   struct syntax_span span, struct type_error *error) {
    bool named = false;
    EACH (arg, args) {
        if (arg->kind == EXPR_NAMED_ARG)
            named = true;
    }
    if (args.count == 0 || args.count > 2 || named)
        return sink_err(TEXT("type-open-url-argument"), OPEN_URL_USAGE, span, error);
    struct types_ty string = {.kind = TYPES_TY_STRING};
    for (uint32_t i = 0; i < args.count; i++) {
        struct types_ty t;
        TRY(inference_infer(&args.at[i], scope, shapes, &t, error));
        if (!types_ty_unify(&string, &t).some)
            return sink_err(TEXT("type-open-url-argument"), OPEN_URL_USAGE, expr_span(&args.at[i]), error);
    }
    return true;
}
