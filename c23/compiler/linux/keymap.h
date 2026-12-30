#ifndef COMPILER_LINUX_KEYMAP_H
#define COMPILER_LINUX_KEYMAP_H
#include "../base/common.h"

// The physical code and the key name of a US keyboard, in UI Events order.
struct slice_slice_pair_option linux_keymap_key(uint32_t code, bool shift);
#endif
