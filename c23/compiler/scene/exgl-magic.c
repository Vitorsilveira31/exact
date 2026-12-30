#include "scene.h"

static const uint8_t signature[] = {
#include "exgl-magic.inc"
};
static_assert(sizeof signature == 4);
const struct u8_list EXGL_MAGIC = {(uint8_t *)signature, sizeof signature, 0};
