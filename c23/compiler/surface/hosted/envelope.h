// game/hosted/src/envelope.rs
#ifndef COMPILER_SURFACE_HOSTED_ENVELOPE_H
#define COMPILER_SURFACE_HOSTED_ENVELOPE_H
#include <stddef.h>
#include <stdint.h>

struct hosted_section {
    const uint8_t *bytes;
    size_t size;
};

struct hosted_save {
    uint64_t since, returning;
    uint8_t least_origin;
    bool focused;
    struct hosted_section simulation, settings, queue, record;
};

// Packing allocates one buffer for the caller to free. Unpacking borrows all sections.
bool hosted_pack(const struct hosted_save *save, uint8_t **bytes, size_t *size);
bool hosted_unpack(const uint8_t *bytes, size_t size, struct hosted_save *save);
#endif
