// layout/api/src/lib.rs
#include "layout.h"

// lib.rs:37-39
struct default_hasher default_hasher_default(void) {
    return default_hasher_new();
}

// lib.rs:66-72
void default_hasher_write_u8(struct default_hasher *self, uint8_t i) {
    default_hasher_mix(self, i);
}

// lib.rs:66-72
void default_hasher_write_usize(struct default_hasher *self, size_t i) {
    default_hasher_mix(self, i);
}
