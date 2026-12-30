// engine/core/src/style_ir/face.rs
#include "../core.h"

// face.rs:11-16
uint8_t text_face_mask(struct text_face self, uint8_t ink) {
    return (uint8_t)((self.family != 0) | ((self.slant != 0) << 1) | ((self.numeric != 0) << 2) | ink);
}

// face.rs:17-23
size_t text_face_wire_size(struct text_face self, uint8_t ink) {
    return (size_t)(text_face_mask(self, ink) != 0) + 2 * (size_t)(self.family != 0)
           + (size_t)(self.slant != 0) + (size_t)(self.numeric != 0) + 4 * (size_t)((ink & 16) != 0);
}
