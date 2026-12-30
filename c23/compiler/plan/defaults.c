// plan/src/defaults.rs
#include "plan.h"


// defaults.rs:10-19
struct field_defaults_row_list plan_declared_defaults(const struct plan *self) {
    return self->field_defaults;
}

// defaults.rs:23-29
const struct field_defaults_row *plan_default_for(const struct plan *self, uint32_t field) {
    struct field_defaults_row_list defaults = plan_declared_defaults(self);
    // The rows are sorted by field, so a binary search finds the one of `field`.
    size_t low = 0, high = defaults.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        uint32_t key = defaults.at[mid].field;
        if (key == field)
            return &defaults.at[mid];
        if (key < field)
            low = mid + 1;
        else
            high = mid;
    }
    return nullptr;
}

// Whether the field `field` of a string enum is a member named `text`.
static bool plan_default_member(const struct plan *self, uint32_t field, struct slice text) {
    if (field >= self->fields.count)
        return false;
    uint32_t name = self->fields.at[field].name.value;
    return name < self->strings.count && slice_equal(self->strings.at[name], text);
}

// The value of a declaration for a type of kind `kind` (not an option), or false when the text
// does not spell one. `inner` is the type the value has.
static bool plan_default_scalar(const struct plan *self, enum type_kind kind, const struct types_row *inner,
                                struct slice text, struct plan_value *out) {
    if (kind == TYPE_KIND_STRING) {
        bool member = inner->fields.len == 0;
        for (uint32_t k = 0; !member && k < inner->fields.len; k++)
            member = plan_default_member(self, inner->fields.start + k, text);
        if (member) {
            *out = plan_value_str(text);
            return true;
        }
    }
    if (inner->fields.len != 0)
        return false;
    switch (kind) {
    case TYPE_KIND_LIST:
        if (text.length != 0 || !inner->elem.some)
            return false;
        *out = plan_value_list((struct plan_value_list){});
        return true;
    case TYPE_KIND_BOOL:
        if (slice_is(text, "true"))
            *out = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = true};
        else if (slice_is(text, "false"))
            *out = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = false};
        else
            return false;
        return true;
    case TYPE_KIND_NUMBER: {
        struct slice unsigned_text = text;
        if (text.length != 0 && text.at[0] == '-')
            unsigned_text = slice_from(text, 1);
        if (!unsigned_text.length || !is_ascii_digit((unsigned char)unsigned_text.at[0]))
            return false;
        if (unsigned_text.at[0] == '0' && unsigned_text.length > 1
            && is_ascii_digit((unsigned char)unsigned_text.at[1]))
            return false;
        struct f64_option number = num_css_f64(text);
        if (!number.some)
            return false;
        *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = number.value};
        return true;
    }
    default:
        return false;
    }
}

// defaults.rs:32-71
struct plan_value_option plan_default_value(const struct plan *self, const struct field_defaults_row *row) {
    if (row->field >= self->fields.count)
        return (struct plan_value_option){};
    uint32_t type_id = self->fields.at[row->field].ty;
    if (type_id >= self->types.count)
        return (struct plan_value_option){};
    const struct types_row *ty = &self->types.at[type_id];
    if (row->literal.value >= self->strings.count)
        return (struct plan_value_option){};
    struct slice text = self->strings.at[row->literal.value];
    bool optional = ty->kind == TYPE_KIND_OPTION;
    const struct types_row *inner = ty;
    if (optional) {
        if (!ty->elem.some || ty->elem.value >= self->types.count)
            return (struct plan_value_option){};
        inner = &self->types.at[ty->elem.value];
    }
    if (row->kind == TYPE_KIND_OPTION) {
        if (!optional || text.length != 0)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_OPTION, .option = nullptr}};
    }
    if (row->kind != inner->kind)
        return (struct plan_value_option){};
    struct plan_value value = {};
    if (!plan_default_scalar(self, row->kind, inner, text, &value))
        return (struct plan_value_option){};
    return (struct plan_value_option){true, optional ? plan_value_some(value) : value};
}

// defaults.rs:73-86
bool plan_validate_field_defaults(const struct plan *self, struct plan_error *error) {
    struct field_defaults_row_list defaults = plan_declared_defaults(self);
    struct u32_option previous = {};
    for (size_t i = 0; i < defaults.count; i++) {
        const struct field_defaults_row *row = &defaults.at[i];
        if ((previous.some && previous.value >= row->field) || !plan_default_value(self, row).some) {
            *error =
                (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                    .bad_reference = {TEXT("field_defaults"), (uint32_t)i, TEXT("literal")}};
            return false;
        }
        previous = (struct u32_option){true, row->field};
    }
    return true;
}
