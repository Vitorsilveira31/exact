// contract/syntax/src/params.rs
#include "syntax.h"

static const struct slice ATTRIBUTES_1[] = {
    TEXT("range"), TEXT("step"), TEXT("control"), TEXT("options"),
    TEXT("label"), TEXT("help"), TEXT("group"),   TEXT("priority"),
};
const struct slice_list ATTRIBUTES = {(void *)ATTRIBUTES_1, 8, 0};

// params.rs:69-71
const struct param_value *component_param_attr(const struct component_param *self, struct slice name) {
    EACH (attr, self->attrs)
        if (slice_equal(attr->name, name))
            return &attr->value;
    return nullptr;
}

// params.rs:76-82
struct slice param_value_text(const struct param_value *self) {
    if (self->kind == PARAM_VALUE_STR)
        return self->str;
    double n = self->number;
    if (n - trunc(n) == 0.0 && fabs(n) < 1e15)
        return format("{}", (int64_t)n);
    return format("{}", n);
}
