// contract/types/src/checks/permission.rs
#include "../types.h"

#define PERMISSION_USAGE                                                                                     \
    TEXT("`requestPermission` takes three strings, `requestPermission(\"granted\", path, \"readwrite\")`: "  \
         "the element whose `change` hears `granted` or `denied`, a `doc:/` path, and `\"read\"` or "        \
         "`\"readwrite\"`")

// permission.rs:8-30
bool permission_args(struct expr_list args, const struct types_scope *scope,
                     const struct types_shapes *shapes, struct syntax_span span, struct type_error *error) {
    bool named = false;
    EACH (arg, args) {
        if (arg->kind == EXPR_NAMED_ARG)
            named = true;
    }
    if (args.count != 3 || named)
        return sink_err(TEXT("type-permission-argument"), PERMISSION_USAGE, span, error);
    struct types_ty string = {.kind = TYPES_TY_STRING};
    for (uint32_t i = 0; i < 3; i++) {
        struct types_ty t;
        TRY(inference_infer(&args.at[i], scope, shapes, &t, error));
        if (!types_ty_unify(&string, &t).some)
            return sink_err(TEXT("type-permission-argument"), PERMISSION_USAGE, expr_span(&args.at[i]),
                            error);
    }
    if (args.at[2].kind == EXPR_STR) {
        struct slice mode = args.at[2].str.text;
        if (!slice_is(mode, "read") && !slice_is(mode, "readwrite"))
            return sink_err(TEXT("type-permission-argument"), PERMISSION_USAGE, args.at[2].str.span, error);
    }
    return true;
}
