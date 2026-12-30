// contract/types/src/declared.rs
#include "types.h"

// declared.rs:9-16
void declared_record(const struct ast_file *file, struct types_shapes *shapes) {
    EACH (decl, file->sources) {
        struct types_ty_option_list params = {};
        EACH (p, decl->params) {
            struct types_ty_option resolved = {};
            if (p->ty.some) {
                struct type_error error = {};
                resolved.some = types_shapes_resolve(shapes, &p->ty.value, &resolved.value, &error);
            }
            PUSH(&params, resolved);
        }
        slice_types_ty_option_list_map_put(&shapes->declared_sources, decl->name, params);
    }
}

// declared.rs:21-31
struct types_ty_option declared_argument(const struct expr *arg, size_t index, struct slice source,
                                         const struct types_ty *t, const struct types_scope *scope,
                                         const struct types_shapes *shapes) {
    const struct types_ty_option_list *params =
        slice_types_ty_option_list_map_get(shapes->declared_sources, source);
    if (!params || index >= params->count || !params->at[index].some)
        return (struct types_ty_option){};
    const struct types_ty *declared = &params->at[index].value;
    if (!enums_accepts_expr(declared, arg, t, scope, shapes))
        return (struct types_ty_option){};
    return (struct types_ty_option){true, types_ty_clone(declared)};
}
