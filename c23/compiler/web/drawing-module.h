#ifndef COMPILER_WEB_DRAWING_MODULE_H
#define COMPILER_WEB_DRAWING_MODULE_H
#include "drawing-layout.h"

struct web_drawing_module {
    struct slice bytes;
    bool pixels;
};

bool web_drawing_module_check(struct slice bytes, uint64_t pages, const struct drawing_layout *layout,
                              struct web_drawing_module *out, struct slice *error);
#endif
