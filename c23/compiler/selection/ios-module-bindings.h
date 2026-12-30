#ifndef COMPILER_IOS_MODULE_BINDINGS_H
#define COMPILER_IOS_MODULE_BINDINGS_H
#include "../modules/modules.h"

bool ios_swift6(const struct module_schema *schema, struct slice slice,
                struct slice *out, struct slice *error);
bool ios_module_bindings(const struct module_schema *schema, struct slice module,
                         struct slice *out, struct slice *error);
#endif
