#ifndef COMPILER_WEB_APP_ESM_H
#define COMPILER_WEB_APP_ESM_H
#include "projection.h"

struct web_esm {
    struct slice entry;
    struct slice_set sources;
    bool local;
};

bool web_esm_prepare(struct web_projection *page, struct slice *error);
#endif
