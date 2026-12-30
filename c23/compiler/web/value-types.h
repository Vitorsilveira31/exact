#ifndef COMPILER_WEB_VALUE_TYPES_H
#define COMPILER_WEB_VALUE_TYPES_H
#include "projection.h"

uint32_t web_check_id(const struct plan *plan, uint32_t ty);
bool web_sample_item(const struct web_projection *context, const struct regions_row *row,
                     struct plan_value *out, struct slice *error);
bool web_check_types(const struct plan *plan, struct u32_set checks, struct builder *script,
                     struct slice *error);
#endif
