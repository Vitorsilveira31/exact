// exact-core/out/fonts.rs
#include "../core.h"

// fonts.rs:47-47
static const uint8_t MATERIAL_SP_1[] = {11, 12, 14, 16, 20, 22, 24, 28, 32, 36, 44};
const struct u8_list MATERIAL_SP = {(void *)MATERIAL_SP_1, 11, 0};

#if EXACT_MATERIAL_TYPE
// fonts.rs:48-48
static const struct size_size_pair MATERIAL_1[] = {
    {9, 10}, {7, 9}, {6, 8}, {5, 7}, {3, 6}, {3, 6}, {3, 6}, {2, 4}, {1, 3}, {1, 3}, {0, 3}, {1, 3},
};
const struct size_size_pair_list MATERIAL = {(void *)MATERIAL_1, 12, 0};
#endif
