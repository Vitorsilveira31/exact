// host/linux/src/frame.rs
#ifndef EXACT_LINUX_FRAME_H
#define EXACT_LINUX_FRAME_H
#include <stdint.h>

struct linux_rect {
    int32_t x, y, w, h;
};

// Opaque 0xFFRRGGBB words in rows from the top left, without padding.
struct linux_frame {
    uint32_t width, height;
    uint64_t revision;
    const uint32_t *pixels;
};
#endif
