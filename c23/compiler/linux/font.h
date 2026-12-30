#ifndef EXACT_LINUX_FONT_H
#define EXACT_LINUX_FONT_H
#include "paint.h"

struct linux_label {
    struct linux_rect rect;
    uint32_t width;
    float size;
    uint32_t alignment;
    enum white_space space;
    struct slice text;
};

bool linux_label_lines(struct linux_label label,
                       void (*ink)(void *context, int64_t x, int64_t y, uint32_t scale), void *context);
#endif
