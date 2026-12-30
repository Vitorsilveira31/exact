// contract/types/src/static_data.rs
#include "types.h"

static bool inline_eval_eval_list(struct inline_eval *self, const struct expr *expr,
                                  const struct types_ty *elem, struct u32_option max, struct slice ptr,
                                  struct plan_value *out, struct type_error *error);
static bool inline_eval_eval_record(struct inline_eval *self, const struct expr *expr,
                                    struct slice shape_name, struct slice ptr, struct plan_value *out,
                                    struct type_error *error);

// static_data.rs:1138-1326
bool inline_eval_eval(struct inline_eval *self, const struct expr *expr, const struct types_ty *ty,
                      struct slice ptr, struct plan_value *out, struct type_error *error) {
    TRY(inline_eval_bump(self, expr_span(expr), ptr, error));

    if (expr->kind == EXPR_IDENT) {
        struct types_ty_u8_list_pair *data =
            slice_types_ty_u8_list_pair_map_get(self->shapes->static_data, expr->ident.name);
        if (data) {
            if (!static_data_types_compatible(&data->first, ty))
                return sink_err(TEXT("data-type-mismatch"),
                                format("`{}` at `{}`: `data {}` has type `{}`, expected `{}`", self->display,
                                       static_data_shown_ptr(ptr), expr->ident.name,
                                       types_ty_text(&data->first), types_ty_text(ty)),
                                expr->ident.span, error);
            struct plan_error decode_error;
            if (!plan_value_from_bytes(data->second, out, &decode_error))
                return sink_err(TEXT("data-invalid-value"),
                                format("`{}`: failed to decode `data {}`: {}", self->display,
                                       expr->ident.name, plan_error_text(&decode_error)),
                                expr->ident.span, error);
            return true;
        }
    }

    switch (ty->kind) {
    case TYPES_TY_NUMBER:
        if (expr->kind == EXPR_NUMBER) {
            if (!isfinite(expr->number.value))
                return sink_err(
                    TEXT("data-type-mismatch"),
                    format("`{}` at `{}`: number must be finite", self->display, static_data_shown_ptr(ptr)),
                    expr->number.span, error);
            *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = expr->number.value};
            return true;
        }
        if (expr->kind == EXPR_UNARY && expr->unary.op == UN_OP_NEG) {
            struct plan_value inner;
            TRY(inline_eval_eval(self, expr->unary.operand, &(struct types_ty){.kind = TYPES_TY_NUMBER}, ptr,
                                 &inner, error));
            if (inner.kind != PLAN_VALUE_NUMBER)
                UNREACHABLE("entered unreachable code");
            if (!isfinite(-inner.number))
                return sink_err(
                    TEXT("data-type-mismatch"),
                    format("`{}` at `{}`: number must be finite", self->display, static_data_shown_ptr(ptr)),
                    expr->unary.span, error);
            *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = -inner.number};
            return true;
        }
        return sink_err(TEXT("data-const-expr"),
                        format("`{}` at `{}`: expected a constant `number` literal", self->display,
                               static_data_shown_ptr(ptr)),
                        expr_span(expr), error);
    case TYPES_TY_STRING:
        if (expr->kind == EXPR_STR) {
            if (expr->str.text.length > STATIC_DATA_MAX_STRING_BYTES)
                return sink_err(TEXT("data-too-large"),
                                format("`{}` at `{}`: string exceeds maximum length ({} bytes)",
                                       self->display, static_data_shown_ptr(ptr),
                                       STATIC_DATA_MAX_STRING_BYTES),
                                expr->str.span, error);
            *out = plan_value_str(expr->str.text);
            return true;
        }
        return sink_err(TEXT("data-const-expr"),
                        format("`{}` at `{}`: expected a constant `string` literal", self->display,
                               static_data_shown_ptr(ptr)),
                        expr_span(expr), error);
    case TYPES_TY_BOOL:
        if (expr->kind == EXPR_BOOL) {
            *out = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = expr->bool_.value};
            return true;
        }
        if (expr->kind == EXPR_UNARY && expr->unary.op == UN_OP_NOT) {
            struct plan_value inner;
            TRY(inline_eval_eval(self, expr->unary.operand, &(struct types_ty){.kind = TYPES_TY_BOOL}, ptr,
                                 &inner, error));
            if (inner.kind != PLAN_VALUE_BOOL)
                UNREACHABLE("entered unreachable code");
            *out = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = !inner.bool_};
            return true;
        }
        return sink_err(TEXT("data-const-expr"),
                        format("`{}` at `{}`: expected a constant `bool` literal", self->display,
                               static_data_shown_ptr(ptr)),
                        expr_span(expr), error);
    case TYPES_TY_ENUM:
        if (expr->kind == EXPR_STR) {
            bool listed = false;
            EACH (a, ty->enum_) {
                if (slice_equal(*a, expr->str.text)) {
                    listed = true;
                    break;
                }
            }
            if (listed) {
                *out = plan_value_str(expr->str.text);
                return true;
            }
            struct slice_list choices = {};
            EACH (a, ty->enum_)
                PUSH(&choices, format("\"{}\"", *a));
            return sink_err(TEXT("data-enum-value"),
                            format("`{}` at `{}`: invalid enum value \"{}\"; expected one of {}",
                                   self->display, static_data_shown_ptr(ptr), expr->str.text,
                                   slice_join(choices, TEXT(", "))),
                            expr->str.span, error);
        }
        return sink_err(TEXT("data-const-expr"),
                        format("`{}` at `{}`: expected a constant enum string literal", self->display,
                               static_data_shown_ptr(ptr)),
                        expr_span(expr), error);
    case TYPES_TY_ID:
        if (ty->id.carrier == ID_CARRIER_STRING && expr->kind == EXPR_STR) {
            *out = plan_value_str(expr->str.text);
            return true;
        }
        if (ty->id.carrier == ID_CARRIER_NUMBER && expr->kind == EXPR_NUMBER
            && isfinite(expr->number.value)) {
            *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = expr->number.value};
            return true;
        }
        return sink_err(TEXT("data-const-expr"),
                        format("`{}` at `{}`: expected a constant `{}` literal", self->display,
                               static_data_shown_ptr(ptr), types_ty_text(ty)),
                        expr_span(expr), error);
    case TYPES_TY_OPTION:
        if (expr->kind == EXPR_NONE) {
            *out = PLAN_VALUE_NONE;
            return true;
        }
        if (expr->kind == EXPR_SOME) {
            struct plan_value value;
            TRY(inline_eval_eval(self, expr->some.value, ty->option, ptr, &value, error));
            *out = plan_value_some(value);
            return true;
        }
        return sink_err(TEXT("data-const-expr"),
                        format("`{}` at `{}`: expected `none` or `some(...)` for `{}`", self->display,
                               static_data_shown_ptr(ptr), types_ty_text(ty)),
                        expr_span(expr), error);
    case TYPES_TY_LIST:
        return inline_eval_eval_list(self, expr, ty->list, (struct u32_option){}, ptr, out, error);
    case TYPES_TY_BOUNDED_LIST:
        return inline_eval_eval_list(self, expr, ty->bounded_list.item,
                                     (struct u32_option){true, ty->bounded_list.maximum}, ptr, out, error);
    case TYPES_TY_RECORD:
        return inline_eval_eval_record(self, expr, ty->record, ptr, out, error);
    default:
        return sink_err(TEXT("data-unsupported-type"),
                        format("`{}` at `{}`: type `{}` is not supported in inline `data` constants",
                               self->display, static_data_shown_ptr(ptr), types_ty_text(ty)),
                        expr_span(expr), error);
    }
}

// static_data.rs:1328-1366
static bool inline_eval_eval_list(struct inline_eval *self, const struct expr *expr,
                                  const struct types_ty *elem, struct u32_option max, struct slice ptr,
                                  struct plan_value *out, struct type_error *error) {
    if (expr->kind != EXPR_LIST)
        return sink_err(TEXT("data-const-expr"),
                        format("`{}` at `{}`: expected a constant list literal `[...]`", self->display,
                               static_data_shown_ptr(ptr)),
                        expr_span(expr), error);
    if (max.some && expr->list.items.count > max.value)
        return sink_err(TEXT("data-list-maximum"),
                        format("`{}` at `{}`: list has {} items, exceeding maximum `{}`", self->display,
                               static_data_shown_ptr(ptr), expr->list.items.count, max.value),
                        expr->list.span, error);
    struct plan_value_list values = {};
    for (uint32_t i = 0; i < expr->list.items.count; i++) {
        struct slice child_ptr = format("{}/{}", ptr, i);
        struct plan_value value;
        TRY(inline_eval_eval(self, &expr->list.items.at[i], elem, child_ptr, &value, error));
        PUSH(&values, value);
    }
    *out = plan_value_list(values);
    return true;
}

// static_data.rs:1368-1471
static bool inline_eval_eval_record(struct inline_eval *self, const struct expr *expr,
                                    struct slice shape_name, struct slice ptr, struct plan_value *out,
                                    struct type_error *error) {
    if (expr->kind != EXPR_CALL)
        return sink_err(TEXT("data-const-expr"),
                        format("`{}` at `{}`: expected a constant `{}(...)` record literal", self->display,
                               static_data_shown_ptr(ptr), shape_name),
                        expr_span(expr), error);
    if (!slice_equal(expr->call.name, shape_name))
        return sink_err(TEXT("data-type-mismatch"),
                        format("`{}` at `{}`: expected `{}`, found `{}`", self->display,
                               static_data_shown_ptr(ptr), shape_name, expr->call.name),
                        expr->call.span, error);
    const struct slice_types_ty_pair_list *fields =
        slice_slice_types_ty_pair_list_map_get(self->shapes->map, shape_name);
    if (!fields)
        return sink_err(
            TEXT("data-unsupported-type"),
            format("`{}` at `{}`: unknown shape `{}`", self->display, static_data_shown_ptr(ptr), shape_name),
            expr->call.span, error);
    struct slice_expr_ref_map by_key = {};
    EACH (arg, expr->call.args) {
        if (arg->kind != EXPR_NAMED_ARG)
            return sink_err(
                TEXT("data-const-expr"),
                format("`{}` at `{}`: record literal `{}(...)` in `data` requires named field arguments",
                       self->display, static_data_shown_ptr(ptr), shape_name),
                expr_span(arg), error);
        struct slice key = arg->named_arg.name;
        bool known = false;
        EACH (field, *fields) {
            if (slice_equal(field->first, key)) {
                known = true;
                break;
            }
        }
        if (!known) {
            struct slice child_ptr = static_data_append_ptr(ptr, key);
            return sink_err(TEXT("data-unknown-field"),
                            format("`{}` at `{}`: unknown field `{}` on `shape {}`", self->display,
                                   static_data_shown_ptr(child_ptr), key, shape_name),
                            arg->named_arg.span, error);
        }
        bool fresh;
        *slice_expr_ref_map_entry(&by_key, key, &fresh) = arg->named_arg.value;
        if (!fresh) {
            struct slice child_ptr = static_data_append_ptr(ptr, key);
            return sink_err(TEXT("data-duplicate-key"),
                            format("`{}` at `{}`: duplicate field `{}` on `shape {}`", self->display,
                                   static_data_shown_ptr(child_ptr), key, shape_name),
                            arg->named_arg.span, error);
        }
    }
    struct plan_value_list values = {};
    EACH (field, *fields) {
        struct slice child_ptr = static_data_append_ptr(ptr, field->first);
        const struct expr **found = slice_expr_ref_map_get(by_key, field->first);
        struct plan_value value;
        if (found) {
            TRY(inline_eval_eval(self, *found, &field->second, child_ptr, &value, error));
        } else if (field->second.kind == TYPES_TY_OPTION) {
            value = PLAN_VALUE_NONE;
        } else {
            return sink_err(TEXT("data-missing-field"),
                            format("`{}` at `{}`: missing required field `{}` (`{}`) on `shape {}`",
                                   self->display, static_data_shown_ptr(child_ptr), field->first,
                                   types_ty_text(&field->second), shape_name),
                            expr->call.span, error);
        }
        const struct scalar_refinement **refinement = slice_slice_pair_scalar_refinement_ref_map_get(
            self->field_refinements, (struct slice_slice_pair){shape_name, field->first});
        if (refinement)
            TRY(static_data_check_refinement_value(&value, &(*refinement)->kind, child_ptr, self->display,
                                                   expr->call.span, error));
        PUSH(&values, value);
    }
    *out = plan_value_record(values);
    return true;
}

// static_data.rs:1474-1482
bool static_data_types_compatible(const struct types_ty *actual, const struct types_ty *expected) {
    if (actual->kind == TYPES_TY_BOUNDED_LIST && expected->kind == TYPES_TY_LIST)
        return static_data_types_compatible(actual->bounded_list.item, expected->list);
    if (actual->kind == TYPES_TY_BOUNDED_LIST && expected->kind == TYPES_TY_BOUNDED_LIST)
        return actual->bounded_list.maximum <= expected->bounded_list.maximum
               && static_data_types_compatible(actual->bounded_list.item, expected->bounded_list.item);
    if (actual->kind == TYPES_TY_LIST && expected->kind == TYPES_TY_LIST)
        return static_data_types_compatible(actual->list, expected->list);
    if (actual->kind == TYPES_TY_OPTION && expected->kind == TYPES_TY_OPTION)
        return static_data_types_compatible(actual->option, expected->option);
    return types_ty_equal(actual, expected);
}
