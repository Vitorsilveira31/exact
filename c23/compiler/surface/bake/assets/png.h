#ifndef EXACT_BAKE_PNG_H
#define EXACT_BAKE_PNG_H
#include "assets.h"

struct asset_png {
    uint32_t width, height;
    uint8_t *rgba;
};

// max_side is checked before collecting IDAT or allocating pixel data.
struct asset_png bake_png(struct writer file, uint32_t max_side);
#endif
