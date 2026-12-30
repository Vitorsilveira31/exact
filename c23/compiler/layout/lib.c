// layout/api/src/lib.rs
#include "layout.h"

// lib.rs:27-29
struct default_hasher default_hasher_new(void) {
    return (struct default_hasher){0xcbf29ce484222325};
}

// lib.rs:31-33
void default_hasher_mix(struct default_hasher *self, uint64_t v) {
    uint64_t rotated = (self->value << 5) | (self->value >> 59);
    self->value = (rotated ^ v) * 0x517cc1b727220a95;
}

// lib.rs:66-72
void default_hasher_write_i32(struct default_hasher *self, int32_t i) {
    default_hasher_mix(self, (uint64_t)(uint32_t)i);
}

// lib.rs:66-72
void default_hasher_write_u32(struct default_hasher *self, uint32_t i) {
    default_hasher_mix(self, i);
}

// lib.rs:66-72
void default_hasher_write_u64(struct default_hasher *self, uint64_t i) {
    default_hasher_mix(self, i);
}
