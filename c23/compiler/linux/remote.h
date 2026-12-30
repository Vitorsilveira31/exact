#ifndef COMPILER_LINUX_REMOTE_H
#define COMPILER_LINUX_REMOTE_H
#include "../base/common.h"
#include "frame.h"

enum linux_direction : uint8_t { LINUX_UP, LINUX_DOWN, LINUX_LEFT, LINUX_RIGHT };

struct linux_focus_stop {
    uint32_t id;
    struct linux_rect rect;
};

// Candidates are in focus order. The first wins a tie.
struct u32_option linux_nearest(enum linux_direction direction, struct linux_rect from,
                                const struct linux_focus_stop *candidates, uint32_t count);
#endif
