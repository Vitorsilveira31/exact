// contract/types/src/text_ranges.rs
#include "types.h"

#define RESULT TEXT("RangeResult")
static const struct slice STATUSES_1[] = {
    TEXT("applied"), TEXT("current"), TEXT("stale"), TEXT("composing"), TEXT("readonly"), TEXT("invalid"),
};
const struct slice_list STATUSES = {(void *)STATUSES_1, 6, 0};

static bool text_ranges_own(const struct ast_file *file, struct slice name) {
    EACH (shape, file->shapes)
        if (slice_equal(shape->name, name))
            return true;
    EACH (enum_decl, file->enums)
        if (slice_equal(enum_decl->name, name))
            return true;
    return false;
}

// text_ranges.rs:18-39
void text_ranges_declare(const struct ast_file *file, struct types_shapes *shapes) {
    if (text_ranges_own(file, TEXT_RANGE) || text_ranges_own(file, RESULT))
        return;
    struct slice_types_ty_pair_list range = {};
    PUSH(&range, {TEXT("start"), {TYPES_TY_NUMBER}});
    PUSH(&range, {TEXT("end"), {TYPES_TY_NUMBER}});
    PUSH(&range, {TEXT_RANGE_TEXT, {TYPES_TY_STRING}});
    slice_slice_types_ty_pair_list_map_put(&shapes->map, TEXT_RANGE, range);

    struct slice_types_ty_pair_list result = {};
    PUSH(&result, {TEXT("status"), {TYPES_TY_ENUM, .enum_ = STATUSES}});
    PUSH(&result,
         {TEXT("range"),
          {TYPES_TY_OPTION, .option = BOX((struct types_ty){TYPES_TY_RECORD, .record = TEXT_RANGE})}});
    slice_slice_types_ty_pair_list_map_put(&shapes->map, RESULT, result);
}

// text_ranges.rs:41-44
bool text_ranges_built_in(const struct types_shapes *shapes) {
    struct slice_types_ty_pair_list *fields = slice_slice_types_ty_pair_list_map_get(shapes->map, TEXT_RANGE);
    if (!fields)
        return false;
    EACH (field, *fields)
        if (slice_equal(field->first, TEXT_RANGE_TEXT))
            return true;
    return false;
}

// text_ranges.rs:47-86
bool text_ranges_send(struct slice source, struct expr_list args, const struct types_scope *scope,
                      const struct types_shapes *shapes, const struct types_ty *result,
                      struct syntax_span span, struct types_ty_list_option *out, struct type_error *error) {
    if (!slice_equal(source, COMMIT_TEXT_RANGE)) {
        *out = (struct types_ty_list_option){};
        return true;
    }
    if (!text_ranges_built_in(shapes))
        return sink_err(TEXT("type-text-range"),
                        TEXT("`commitTextRange` uses the built-in types `TextRange` and `RangeResult`. "
                             "Rename the app's own type of that name."),
                        span, error);
    struct types_ty record_result = {TYPES_TY_RECORD, .record = RESULT};
    if (!types_ty_equal(result, &record_result))
        return sink_err(
            TEXT("type-text-range"),
            TEXT("`commitTextRange` answers a `RangeResult`: declare `mutation result as shape RangeResult`"),
            span, error);

    struct types_ty_list params = {};
    PUSH(&params, {TYPES_TY_RECORD, .record = TEXT_RANGE});
    PUSH(&params, {TYPES_TY_OPTION, .option = BOX((struct types_ty){TYPES_TY_STRING})});
    const char *const usages[] = {
        "`range=` takes the `TextRange` that a field's `selectionchange` or a selection action gave",
        "`replacement=` takes the new text as `some(text)`, or `none` to only check the range",
    };
    for (uint32_t i = 0; i < args.count && i < params.count; i++) {
        const struct expr *arg = &args.at[i];
        const struct types_ty *want = &params.at[i];
        struct types_ty ty = {};
        TRY(inference_infer(arg, scope, shapes, &ty, error));
        if (!types_ty_unify(want, &ty).some || !enums_accepts_expr(want, arg, &ty, scope, shapes))
            return sink_err(TEXT("type-text-range"), format("{}, not `{}`", usages[i], types_ty_text(&ty)),
                            expr_span(arg), error);
    }
    *out = (struct types_ty_list_option){true, params};
    return true;
}
