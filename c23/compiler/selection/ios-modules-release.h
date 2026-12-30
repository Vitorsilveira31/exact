#ifndef COMPILER_SELECTION_IOS_MODULES_RELEASE_H
#define COMPILER_SELECTION_IOS_MODULES_RELEASE_H
#include "../modules/modules.h"

bool ios_release_record(struct slice app, const struct plan *plan, struct slice_option *record,
                        struct module_schema_list *linked, struct builder *sdk_files, struct slice *error);
#endif
