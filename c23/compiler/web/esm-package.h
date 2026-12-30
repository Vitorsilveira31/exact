#ifndef COMPILER_WEB_ESM_PACKAGE_H
#define COMPILER_WEB_ESM_PACKAGE_H
#include "projection.h"

bool web_esm_bundle(const struct web_projection *page, struct slice_list code, struct slice_list packages,
                    struct slice *out, struct slice *error);
#endif
