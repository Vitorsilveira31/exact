// plan/src/mismatch.rs
#include "plan.h"

// The variant name a `{:?}` of TypeKind prints.
static struct slice kind_debug_name(enum type_kind kind) {
    switch (kind) {
    case TYPE_KIND_NUMBER:
        return TEXT("Number");
    case TYPE_KIND_BOOL:
        return TEXT("Bool");
    case TYPE_KIND_STRING:
        return TEXT("String");
    case TYPE_KIND_UNIT:
        return TEXT("Unit");
    case TYPE_KIND_OPTION:
        return TEXT("Option");
    case TYPE_KIND_LIST:
        return TEXT("List");
    case TYPE_KIND_RECORD:
        return TEXT("Record");
    }
    UNREACHABLE("a type kind outside TypeKind");
}

// mismatch.rs:7-11
struct slice mismatch(const struct plan *plan, const struct plan_value *value, uint32_t ty) {
    struct builder path = {};
    put(&path, plan_str(plan, plan_type(plan, ty)->name));
    struct slice_option what = mismatch_differs(plan, value, ty, &path);
    return format("{}: {}", built(&path), what.some ? what.value : TEXT("it conforms"));
}

// mismatch.rs:13-64
struct slice_option mismatch_differs(const struct plan *plan, const struct plan_value *value, uint32_t ty,
                                     struct builder *path) {
    const struct types_row *row = plan_type(plan, ty);
    if (row->kind == TYPE_KIND_OPTION && value->kind == PLAN_VALUE_OPTION && value->option) {
        if (!row->elem.some)
            return (struct slice_option){};
        return mismatch_differs(plan, value->option, row->elem.value, path);
    }
    if (row->kind == TYPE_KIND_LIST && value->kind == PLAN_VALUE_LIST) {
        const struct plan_value_list *items = &value->list;
        struct u32_option maximum = plan_list_length_violation(plan, ty, items->count);
        if (maximum.some)
            return (struct slice_option){
                true, format("list length {} exceeds the declared maximum {}", items->count, maximum.value)};
        if (!row->elem.some)
            return (struct slice_option){};
        uint32_t i = 0;
        while (i < items->count && plan_value_conforms(&items->at[i], plan, row->elem.value))
            i++;
        if (i == items->count)
            return (struct slice_option){};
        put_format(path, "[{}]", i);
        return mismatch_differs(plan, &items->at[i], row->elem.value, path);
    }
    if (row->kind == TYPE_KIND_RECORD && value->kind == PLAN_VALUE_RECORD) {
        const struct plan_value_list *values = &value->record;
        for (uint32_t i = 0; i < row->fields.len && i < values->count; i++) {
            const struct fields_row *field = plan_field(plan, row->fields.start + i);
            const struct plan_value *v = &values->at[i];
            if (!plan_value_conforms(v, plan, field->ty)) {
                put(path, TEXT("."));
                put(path, plan_str(plan, field->name));
                return mismatch_differs(plan, v, field->ty, path);
            }
        }
        if (values->count == row->fields.len)
            return (struct slice_option){};
        struct slice missing = TEXT("");
        if (values->count < row->fields.len) {
            const struct fields_row *first = plan_field(plan, row->fields.start + values->count);
            missing = format(", from `{}` on", plan_str(plan, first->name));
        }
        return (struct slice_option){
            true, format("{} fields where the shape declares {}{}", values->count, row->fields.len, missing)};
    }
    if (plan_value_conforms(value, plan, ty))
        return (struct slice_option){};
    if (row->kind == TYPE_KIND_STRING && plan_value_is_str(value))
        return (struct slice_option){true, TEXT("a string outside the declared enum")};
    return (struct slice_option){true, format("a {} was declared, and {} answered",
                                              kind_debug_name(row->kind), mismatch_found(value))};
}

// mismatch.rs:67-78
struct slice mismatch_found(const struct plan_value *value) {
    switch (value->kind) {
    case PLAN_VALUE_NUMBER:
        return format("{}", value->number);
    case PLAN_VALUE_BOOL:
        return format("{}", value->bool_);
    case PLAN_VALUE_UNIT:
        return TEXT("unit");
    case PLAN_VALUE_OPTION:
        if (!value->option)
            return TEXT("none");
        return format("some({})", mismatch_found(value->option));
    case PLAN_VALUE_LIST:
        return format("a list of {}", value->list.count);
    case PLAN_VALUE_RECORD:
        return format("a record of {} fields", value->record.count);
    default:
        return TEXT("a string");
    }
}
