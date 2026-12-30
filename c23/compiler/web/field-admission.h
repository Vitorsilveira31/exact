// web/src/control/admission.rs
#ifndef COMPILER_WEB_FIELD_ADMISSION_H
#define COMPILER_WEB_FIELD_ADMISSION_H
#include "projection.h"

bool web_control_button(const struct plan *plan, const struct nodes_row *node);
bool web_field_admitted(struct web_projection *context);
struct u32_set web_field_admission(struct web_projection *context, const struct source_map *map, struct json *report);
void web_field_needs(struct web_projection *context, const struct source_map *map, struct slice file,
                     struct web_build *build);
void web_readonly_notes(const struct web_projection *context, const struct source_map *map, struct web_build *build);
#endif
