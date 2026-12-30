#ifndef COMPILER_SELECTION_APK_STAGE_BINDINGS_H
#define COMPILER_SELECTION_APK_STAGE_BINDINGS_H
#include "../modules/modules.h"

// Standard providers supply a class and an import package. App-owned functions live directly in pkg.
bool apk_stage_bindings(const struct module_schema *schema, struct slice pkg, struct slice owner,
                        struct slice provider, struct slice_option *out, struct slice *error);

#endif
