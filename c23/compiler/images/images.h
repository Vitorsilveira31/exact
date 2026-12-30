// Natural image dimensions observed by the platform, posted back to its engine.
#ifndef COMPILER_IMAGES_H
#define COMPILER_IMAGES_H
#include "../api/api.h"

struct image_size {
    uint64_t session;
    uint64_t revision;
    uint32_t node;
    uint32_t generation;
    // The resolved source shown when measurement was requested. Zero dimensions remove the
    // intrinsic size for a cleared source or an unavailable named native button symbol.
    struct slice source;
    float width;
    float height;
};

struct image_size_list {
    struct image_size *at;
    uint32_t count, room;
};

#include "support.h"

#endif
