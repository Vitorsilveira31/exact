// contract/types/src/checks/observe.rs
#include "../types.h"

// Whether `e` is a call whose arguments are all named: a shape constructed here.
static bool observe_constructed(const struct expr *e) {
    if (e->kind != EXPR_CALL)
        return false;
    EACH (field, e->call.args) {
        if (field->kind != EXPR_NAMED_ARG)
            return false;
    }
    return true;
}

// observe.rs:5-49
bool observe_args(struct slice name, struct expr_list args, const struct types_scope *scope,
                  const struct types_shapes *shapes, struct syntax_span span, struct type_error *error) {
    struct slice usage;
    uint32_t max;
    if (slice_is(name, "observe")) {
        usage = TEXT("`observe(name)`, `observe(name, Shape(key=value))` or `observe(name, Shape(key=value), "
                     "\"warn\")`");
        max = 3;
    } else if (slice_is(name, "observeAttributes")) {
        usage = TEXT("`observeAttributes(Shape(key=value))`");
        max = 1;
    } else {
        usage = TEXT("`observeError(message)` or `observeError(message, \"TypeName\")`");
        max = 2;
    }
    if (args.count == 0 || args.count > max)
        return sink_err(TEXT("type-observe"), usage, span, error);
    for (uint32_t i = 0; i < args.count; i++) {
        const struct expr *arg = &args.at[i];
        struct types_ty ty;
        TRY(inference_infer(arg, scope, shapes, &ty, error));
        bool record = slice_is(name, "observeAttributes") || (slice_is(name, "observe") && i == 1);
        // The attributes must be constructed here: a record value carries no field names for the host.
        if (record && !observe_constructed(arg))
            return sink_err(
                TEXT("type-observe"),
                format("{}: the attributes are a shape constructed here, every field named", usage),
                expr_span(arg), error);
        bool ok = record
                      ? (ty.kind != TYPES_TY_STRING && ty.kind != TYPES_TY_NUMBER && ty.kind != TYPES_TY_BOOL)
                      : ty.kind == TYPES_TY_STRING;
        if (!ok)
            return sink_err_for_type(&ty, TEXT("type-observe"),
                                     format("{}: argument {} is `{}`", usage, i + 1, types_ty_text(&ty)),
                                     expr_span(arg), error);
    }
    return true;
}
