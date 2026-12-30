// text/engine/src/bidi.rs
#include "text.h"

// bidi.rs:89-94
struct u8_option bidi_paragraph_level(const struct bidi_paragraph *self, size_t i) {
    if (self->levels.count == 0)
        return (struct u8_option){true, self->base};
    if (i >= self->levels.count)
        return (struct u8_option){};
    return self->levels.at[i];
}
