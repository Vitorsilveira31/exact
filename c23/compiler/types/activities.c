// contract/types/src/activities.rs
#include "types.h"

// activities.rs:5-70
bool activities_send(struct slice name, struct expr_list args, const struct types_scope *scope,
                     const struct types_shapes *shapes, const struct types_ty *result,
                     struct syntax_span span, struct type_error *error) {
    bool valid_result = false;
    if (result->kind == TYPES_TY_RECORD) {
        auto fields = slice_slice_types_ty_pair_list_map_get(shapes->map, result->record);
        valid_result = fields && fields->count == 1 && slice_is(fields->at[0].first, "id")
                       && fields->at[0].second.kind == TYPES_TY_STRING;
    }
    if (!valid_result)
        return sink_err(TEXT("type-activity-result"),
                        format("{} answers a record with only id: string", name), span, error);
    struct slice usage;
    if (slice_is(name, "startActivity"))
        usage = TEXT("startActivity(kind, state)");
    else if (slice_is(name, "updateActivity"))
        usage = TEXT("updateActivity(id, state, alert, staleDate): alert is option<string>, "
                     "staleDate is option<number> (Unix milliseconds)");
    else
        usage =
            TEXT("endActivity(id, finalState, dismissalPolicy): immediate, default, or Unix milliseconds");
    bool count;
    if (slice_is(name, "startActivity"))
        count = args.count == 2;
    else if (slice_is(name, "updateActivity"))
        count = args.count >= 2 && args.count <= 4;
    else
        count = args.count == 3;
    if (!count)
        return sink_err(TEXT("type-activity-send"), usage, span, error);

    struct types_ty ty;
    TRY(inference_infer(&args.at[0], scope, shapes, &ty, error));
    bool kind_ok = types_ty_is_string(&ty);
    if (kind_ok) {
        TRY(inference_infer(&args.at[1], scope, shapes, &ty, error));
        kind_ok = ty.kind == TYPES_TY_RECORD;
    }
    if (!kind_ok)
        return sink_err(TEXT("type-activity-send"),
                        format("{}: a string kind or id, then a state record", usage), span, error);

    struct types_ty string_ty = {.kind = TYPES_TY_STRING};
    struct types_ty number_ty = {.kind = TYPES_TY_NUMBER};
    struct types_ty option_string = {.kind = TYPES_TY_OPTION, .option = BOX(string_ty)};
    struct types_ty option_number = {.kind = TYPES_TY_OPTION, .option = BOX(number_ty)};
    struct types_ty immediate_default = {.kind = TYPES_TY_ENUM,
                                         .enum_ = TEXTS(TEXT("immediate"), TEXT("default"))};
    for (uint32_t i = 2; i < args.count; i++) {
        const struct expr *arg = &args.at[i];
        struct types_ty arg_ty;
        TRY(inference_infer(arg, scope, shapes, &arg_ty, error));
        bool ok;
        if (slice_is(name, "endActivity"))
            ok = arg_ty.kind == TYPES_TY_NUMBER
                 || enums_accepts_expr(&immediate_default, arg, &arg_ty, scope, shapes);
        else if (i == 2)
            ok = types_ty_unify(&option_string, &arg_ty).some;
        else
            ok = types_ty_unify(&option_number, &arg_ty).some;
        if (!ok)
            return sink_err(TEXT("type-activity-send"), usage, expr_span(arg), error);
    }
    return true;
}

// activities.rs:74-80
// The optional update arguments have fixed types, including a bare `none`.
struct types_ty_option activities_option_type(struct slice name, size_t index) {
    if (!slice_is(name, "updateActivity"))
        return (struct types_ty_option){};
    struct types_ty string_ty = {.kind = TYPES_TY_STRING};
    struct types_ty number_ty = {.kind = TYPES_TY_NUMBER};
    if (index == 2)
        return (struct types_ty_option){.some = true,
                                        .value = {.kind = TYPES_TY_OPTION, .option = BOX(string_ty)}};
    if (index == 3)
        return (struct types_ty_option){.some = true,
                                        .value = {.kind = TYPES_TY_OPTION, .option = BOX(number_ty)}};
    return (struct types_ty_option){};
}
