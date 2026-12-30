// contract/types/src/placeholder.rs
#include "types.h"

static struct slice_option placeholder_missing_zero_detail(const struct types_ty *ty,
                                                           const struct types_shapes *shapes);

// The record of the zeros of `fields`, in order; none when one field has no zero.
static struct plan_value_option placeholder_zero_record(struct slice_types_ty_pair_list fields,
                                                        const struct types_shapes *shapes) {
    struct plan_value_list items = {};
    for (uint32_t i = 0; i < fields.count; i++) {
        struct plan_value_option item = placeholder_zero(&fields.at[i].second, shapes);
        if (!item.some)
            return (struct plan_value_option){};
        PUSH(&items, item.value);
    }
    return (struct plan_value_option){true, plan_value_record(items)};
}

// placeholder.rs:17-45
struct plan_value_option placeholder_zero(const struct types_ty *ty, const struct types_shapes *shapes) {
    switch (ty->kind) {
    case TYPES_TY_NUMBER:
        return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = 0.0}};
    case TYPES_TY_STRING:
        return (struct plan_value_option){true, plan_value_str(TEXT(""))};
    case TYPES_TY_ENUM:
        if (!ty->enum_.count)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, plan_value_str(ty->enum_.at[0])};
    case TYPES_TY_ID:
        if (ty->id.carrier == ID_CARRIER_NUMBER)
            return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = 0.0}};
        return (struct plan_value_option){true, plan_value_str(TEXT(""))};
    case TYPES_TY_TAGGED_ENUM: {
        struct slice_types_ty_pair_list_option fields =
            types_shapes_enum_record_fields(shapes, ty->tagged_enum);
        if (!fields.some)
            return (struct plan_value_option){};
        return placeholder_zero_record(fields.value, shapes);
    }
    case TYPES_TY_BOOL:
        return (struct plan_value_option){true, {PLAN_VALUE_BOOL, .bool_ = false}};
    case TYPES_TY_UNIT:
        return (struct plan_value_option){true, {PLAN_VALUE_UNIT}};
    case TYPES_TY_OPTION:
        return (struct plan_value_option){true, {PLAN_VALUE_OPTION, .option = nullptr}};
    case TYPES_TY_LIST:
    case TYPES_TY_BOUNDED_LIST:
        return (struct plan_value_option){true, plan_value_list((struct plan_value_list){})};
    case TYPES_TY_RECORD: {
        struct slice_types_ty_pair_list *fields =
            slice_slice_types_ty_pair_list_map_get(shapes->map, ty->record);
        if (!fields)
            return (struct plan_value_option){};
        return placeholder_zero_record(*fields, shapes);
    }
    case TYPES_TY_ACTION:
    case TYPES_TY_UNKNOWN:
        return (struct plan_value_option){};
    }
    UNREACHABLE("every type has a zero rule");
}

// placeholder.rs:49-62
bool placeholder_materialize(const struct types_ty *ty, struct expr_list args,
                             const struct types_shapes *shapes, struct slice path, struct syntax_span span,
                             struct plan_value *out, struct type_error_list *error) {
    struct type_error_list errors = {};
    struct plan_value_option value = placeholder_build(ty, args, shapes, path, span, &errors);
    if (value.some && !errors.count) {
        *out = value.value;
        return true;
    }
    *error = errors;
    return false;
}

// placeholder.rs:64-66
void placeholder_error(struct type_error_list *errors, struct slice id, struct slice message,
                       struct syntax_span span) {
    PUSH(errors, type_error_new(id, message, span));
}

// placeholder.rs:68-142
struct plan_value_option placeholder_build(const struct types_ty *ty, struct expr_list args,
                                           const struct types_shapes *shapes, struct slice path,
                                           struct syntax_span span, struct type_error_list *errors) {
    struct plan_value_option zeroed = placeholder_zero(ty, shapes);
    if (!zeroed.some) {
        struct slice_option why = placeholder_missing_zero_detail(ty, shapes);
        struct slice detail = why.some ? format(": {}", why.value) : (struct slice){};
        placeholder_error(errors, TEXT("type-placeholder-type"),
                          format("`{}` has no empty value{}", path, detail), span);
        return (struct plan_value_option){};
    }
    struct plan_value value = zeroed.value;
    if (!args.count)
        return (struct plan_value_option){true, value};
    if (ty->kind != TYPES_TY_RECORD) {
        placeholder_error(errors, TEXT("type-placeholder-fields"),
                          format("`{}` is `{}`, not a record: `empty()` takes fields only for a shape", path,
                                 types_ty_text(ty)),
                          span);
        return (struct plan_value_option){};
    }
    struct slice shape = ty->record;
    struct slice_types_ty_pair_list *fields = slice_slice_types_ty_pair_list_map_get(shapes->map, shape);
    if (!fields)
        return (struct plan_value_option){};
    if (value.kind != PLAN_VALUE_RECORD)
        return (struct plan_value_option){};
    struct plan_value_list owned = plan_value_list_clone(value.record);
    bool *seen = allocate(fields->count * sizeof *seen);
    EACH (arg, args) {
        if (arg->kind != EXPR_NAMED_ARG) {
            placeholder_error(
                errors, TEXT("type-placeholder-fields"),
                format("`{}`: `empty` takes `field=value` pairs; `{}` got a positional argument", path,
                       shape),
                expr_span(arg));
            continue;
        }
        struct slice name = arg->named_arg.name;
        struct size_types_ty_ref_pair_option field = types_shapes_field(shapes, shape, name);
        if (!field.some) {
            placeholder_error(errors, TEXT("type-placeholder-field"),
                              format("`{}`'s placeholder: `{}` has no field `{}`", path, shape, name),
                              arg->named_arg.span);
            continue;
        }
        size_t index = field.value.first;
        if (seen[index]) {
            placeholder_error(errors, TEXT("type-placeholder-duplicate"),
                              format("`{}.{}` is given twice", path, name), arg->named_arg.span);
            continue;
        }
        seen[index] = true;
        struct slice field_path = format("{}.{}", path, name);
        struct plan_value_option v =
            placeholder_constant(&fields->at[index].second, arg->named_arg.value, shapes, field_path, errors);
        if (v.some)
            owned.at[index] = v.value;
    }
    value.record = owned;
    return (struct plan_value_option){true, value};
}

// Reports a constant of `ty` given as `given`, which `e` is not.
static struct plan_value_option placeholder_mismatch(const struct types_ty *ty, const struct expr *e,
                                                     struct slice path, struct type_error_list *errors,
                                                     struct slice given) {
    placeholder_error(errors, TEXT("type-placeholder-type"),
                      format("`{}` is `{}`, given {}", path, types_ty_text(ty), given), expr_span(e));
    return (struct plan_value_option){};
}

static bool placeholder_all_text(struct template_part_list parts) {
    EACH (part, parts) {
        if (part->kind != TEMPLATE_PART_TEXT)
            return false;
    }
    return true;
}

// placeholder.rs:146-219
struct plan_value_option placeholder_constant(const struct types_ty *ty, const struct expr *e,
                                              const struct types_shapes *shapes, struct slice path,
                                              struct type_error_list *errors) {
    if (ty->kind == TYPES_TY_NUMBER && e->kind == EXPR_NUMBER)
        return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = e->number.value}};
    if (ty->kind == TYPES_TY_NUMBER && e->kind == EXPR_UNARY && e->unary.op == UN_OP_NEG
        && e->unary.operand->kind == EXPR_NUMBER)
        return (struct plan_value_option){true,
                                          {PLAN_VALUE_NUMBER, .number = -e->unary.operand->number.value}};
    if (ty->kind == TYPES_TY_ENUM && e->kind == EXPR_STR && slice_list_has(ty->enum_, e->str.text))
        return (struct plan_value_option){true, plan_value_str(e->str.text)};
    if (ty->kind == TYPES_TY_STRING && e->kind == EXPR_STR)
        return (struct plan_value_option){true, plan_value_str(e->str.text)};
    if (ty->kind == TYPES_TY_STRING && e->kind == EXPR_TEMPLATE && placeholder_all_text(e->template.parts)) {
        struct builder text = {};
        EACH (part, e->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT)
                put(&text, part->text);
        }
        return (struct plan_value_option){true, plan_value_str(built(&text))};
    }
    if (ty->kind == TYPES_TY_BOOL && e->kind == EXPR_BOOL)
        return (struct plan_value_option){true, {PLAN_VALUE_BOOL, .bool_ = e->bool_.value}};
    if (ty->kind == TYPES_TY_OPTION && e->kind == EXPR_NONE)
        return (struct plan_value_option){true, {PLAN_VALUE_OPTION, .option = nullptr}};
    if (ty->kind == TYPES_TY_BOUNDED_LIST && e->kind == EXPR_LIST
        && e->list.items.count > ty->bounded_list.maximum)
        return placeholder_mismatch(ty, e, path, errors, format("a list of length {}", e->list.items.count));
    if ((ty->kind == TYPES_TY_LIST || ty->kind == TYPES_TY_BOUNDED_LIST) && e->kind == EXPR_LIST) {
        const struct types_ty *inner = ty->kind == TYPES_TY_LIST ? ty->list : ty->bounded_list.item;
        struct plan_value_list items = {};
        for (uint32_t i = 0; i < e->list.items.count; i++) {
            struct plan_value_option item =
                placeholder_constant(inner, &e->list.items.at[i], shapes, format("{}[{}]", path, i), errors);
            if (!item.some)
                return (struct plan_value_option){};
            PUSH(&items, item.value);
        }
        return (struct plan_value_option){true, plan_value_list(items)};
    }
    if (ty->kind == TYPES_TY_OPTION && e->kind == EXPR_SOME) {
        struct plan_value_option inner =
            placeholder_constant(ty->option, e->some.value, shapes, path, errors);
        if (!inner.some)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, plan_value_some(inner.value)};
    }
    if (ty->kind == TYPES_TY_RECORD && e->kind == EXPR_CALL && slice_equal(e->call.name, PLACEHOLDER_EMPTY))
        return placeholder_build(ty, e->call.args, shapes, path, e->call.span, errors);
    if (e->kind == EXPR_NUMBER)
        return placeholder_mismatch(ty, e, path, errors, TEXT("a number"));
    if (e->kind == EXPR_STR)
        return placeholder_mismatch(ty, e, path, errors, TEXT("a string"));
    if (e->kind == EXPR_BOOL)
        return placeholder_mismatch(ty, e, path, errors, TEXT("a bool"));
    if (e->kind == EXPR_NONE || e->kind == EXPR_SOME)
        return placeholder_mismatch(ty, e, path, errors, TEXT("an option"));
    if (e->kind == EXPR_LIST)
        return placeholder_mismatch(ty, e, path, errors, TEXT("a list"));
    if (e->kind == EXPR_CALL && slice_equal(e->call.name, PLACEHOLDER_EMPTY))
        return placeholder_mismatch(ty, e, path, errors, TEXT("a record"));
    placeholder_error(
        errors, TEXT("type-placeholder-value"),
        format("`{}` must be a constant: a literal, `none`, `some(…)`, a list of constants "
               "(`[]`, `[a, b]`), or `empty(…)`; use `else source(…)` for a computed placeholder",
               path),
        expr_span(e));
    return (struct plan_value_option){};
}

// placeholder.rs:221-243
static struct slice_option placeholder_missing_zero_detail(const struct types_ty *ty,
                                                           const struct types_shapes *shapes) {
    switch (ty->kind) {
    case TYPES_TY_ACTION:
        return (struct slice_option){
            true, format("type `{}` (an action) cannot be constructed by `empty()`", types_ty_text(ty))};
    case TYPES_TY_UNKNOWN:
        return (struct slice_option){true, TEXT("type is unknown or unresolved")};
    case TYPES_TY_ENUM:
        if (!ty->enum_.count)
            return (struct slice_option){true, TEXT("enum has no members")};
        return (struct slice_option){};
    case TYPES_TY_RECORD: {
        struct slice_types_ty_pair_list *fields =
            slice_slice_types_ty_pair_list_map_get(shapes->map, ty->record);
        if (!fields)
            return (struct slice_option){true, format("shape `{}` is not declared", ty->record)};
        EACH (field, *fields) {
            if (!placeholder_zero(&field->second, shapes).some)
                return (struct slice_option){
                    true, format("field `{}` of `{}` has type `{}` which has no zero value", field->first,
                                 ty->record, types_ty_text(&field->second))};
        }
        return (struct slice_option){};
    }
    default:
        return (struct slice_option){};
    }
}
