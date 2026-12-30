// engine/core/src/layout_seam.rs
#include "core.h"

#if EXACT_HOST_APPKIT
// layout_seam.rs:161-164
struct font_size font_size_without_border(struct font_size self) {
    self.flags = (uint8_t)((self.flags & ~32) | 128);
    return self;
}
#endif
