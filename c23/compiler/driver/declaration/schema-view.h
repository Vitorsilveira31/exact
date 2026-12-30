#ifndef DRIVER_DECLARATION_SCHEMA_VIEW_H
#define DRIVER_DECLARATION_SCHEMA_VIEW_H
#include "../driver.h"

bool schema_view_enums(const struct json *value, struct slice_slice_list_map *out, struct slice *error);
bool schema_view_decl(const struct json *value, struct view_decl *out, struct slice *error);
#endif
