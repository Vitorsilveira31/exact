// engine/core/src/style_ir/language.rs
#include "../core.h"

// language.rs:13-18
struct language language_new(struct u8_x11 _tag) {
    return (struct language){.value = _tag};
}

// language.rs:20-25
struct u8_x11 language_bytes(struct language self) {
    return self.value;
}
