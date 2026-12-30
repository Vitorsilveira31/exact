#ifndef COMPILER_WEB_CHOICES_H
#define COMPILER_WEB_CHOICES_H
#include "projection.h"

bool web_finite_choices(const struct plan *plan, struct plan_code code, struct plan_value_list *out);
bool web_authored_choices(const struct plan *plan, struct plan_code code, const struct u32_set *writable,
                          struct plan_value_list *out);
bool web_input_types(const struct plan *plan, struct slice *error);

#endif
