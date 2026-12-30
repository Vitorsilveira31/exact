#ifndef COMPILER_WEB_MODULE_LOGIN_H
#define COMPILER_WEB_MODULE_LOGIN_H
#include "../base/common.h"

bool web_module_login(struct slice_slice_map files, struct slice entry, struct slice *out,
                      struct slice *error);
#endif
