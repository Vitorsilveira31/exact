// plan/src/surface_arguments.rs
#include "plan.h"

static const uint8_t SURFACE_ARGUMENTS_MARKER_1[] = {
    0,  101, 120, 97, 99,  116, 45,  103, 112, 117, 45,  115, 117, 114, 102, 97,
    99, 101, 45,  97, 114, 103, 117, 109, 101, 110, 116, 115, 45,  118, 49,  0,
};
const struct u8_list SURFACE_ARGUMENTS_MARKER = {(void *)SURFACE_ARGUMENTS_MARKER_1, 32, 0};

// Copies `count` bytes to `out` from `at`, and returns the position after them.
static size_t surface_arguments_copy(uint8_t *out, size_t at, const uint8_t *bytes, size_t count) {
    for (size_t i = 0; i < count; i++)
        out[at++] = bytes[i];
    return at;
}

// surface_arguments.rs:29-37
// The length of `surface`'s record over `names` (each an argument's name), for the array
// `surface_arguments_record` fills. The Rust takes each name with what its type pairs with it; the
// length uses only the names, so the C takes the names alone.
size_t surface_arguments_record_len(struct slice surface, struct slice_list names) {
    size_t len = SURFACE_ARGUMENTS_MARKER.count + surface.length + 2;
    EACH (name, names)
        len += name->length + 1;
    return len;
}

// surface_arguments.rs:40-51
// `surface`'s record over `names`; its length is `surface_arguments_record_len` of the same.
struct u8_list surface_arguments_record(struct slice surface, struct slice_list names) {
    size_t n = surface_arguments_record_len(surface, names);
    uint8_t *out = allocate(n);
    size_t at = surface_arguments_copy(out, 0, SURFACE_ARGUMENTS_MARKER.at, SURFACE_ARGUMENTS_MARKER.count);
    at = surface_arguments_copy(out, at, (const uint8_t *)surface.at, surface.length) + 1;
    EACH (name, names)
        at = surface_arguments_copy(out, at, (const uint8_t *)name->at, name->length) + 1;
    if (at + 1 != n)
        UNREACHABLE("record length differs from record_len");
    return (struct u8_list){out, (uint32_t)n, (uint32_t)n};
}
