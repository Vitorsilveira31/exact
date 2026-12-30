// contract/cli/src/bake/facts.rs
#include "../driver.h"

// facts.rs:10-48
bool facts_page_answer(const struct plan *plan, uint32_t shape, struct slice_option target,
                       struct plan_value *out, struct slice *error) {
    const struct types_row *ty = plan_type(plan, shape);
    if (ty->kind != TYPE_KIND_RECORD) {
        *error = TEXT("exactPage() answers a record");
        return false;
    }
    struct page_page page = page_page_default();
    struct plan_value_list values = {};
    EACH (f, fields_range_iter(ty->fields)) {
        const struct fields_row *field = plan_field(plan, *f);
        struct slice name = plan_str(plan, field->name);
        struct plan_value value;
        if (slice_is(name, "name")) {
            value = plan_value_str(TEXT(""));
        } else if (slice_is(name, "platform")) {
            value = plan_value_str(target.some ? target.value : TEXT("web"));
        } else {
            struct plan_value_option found = page_page_field(page, name);
            if (!found.some) {
                *error = format("exactPage() has no field `{}`. Choose from {}.", name,
                                slice_join(PAGE_FIELDS, TEXT(", ")));
                return false;
            }
            value = found.value;
        }
        if (!plan_value_conforms(&value, plan, field->ty)) {
            if (slice_is(name, "platform") && plan_type(plan, field->ty)->kind == TYPE_KIND_STRING) {
                *error = format(
                    "exactPage().platform can return {:?}. Include it in the enum or declare the field "
                    "as string.",
                    plan_value_text(&value));
                return false;
            }
            const char *expected = "string";
            if (value.kind == PLAN_VALUE_BOOL)
                expected = "bool";
            else if (value.kind == PLAN_VALUE_NUMBER)
                expected = "number";
            *error = format("exactPage() expects `{}: {}`", name, expected);
            return false;
        }
        PUSH(&values, value);
    }
    *out = plan_value_record(values);
    return true;
}
