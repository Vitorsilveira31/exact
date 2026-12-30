#ifndef EXACT_SURFACE_HOSTED_LZ_H
#define EXACT_SURFACE_HOSTED_LZ_H
#include <stddef.h>
#include <stdint.h>

enum { HOSTED_LZ_MIN_BYTES = 512, HOSTED_LZ_MAX_DECODED = 256 * 1024 * 1024 };

// Each block starts with the uncompressed byte count as a little-endian u32.
// A zero result means to keep the original bytes. Input and output must be disjoint.
size_t hosted_lz_compress(const uint8_t *input, size_t size, uint8_t *out, size_t capacity);
bool hosted_lz_decompress(const uint8_t *input, size_t size, uint8_t *out, size_t capacity, size_t *length);
#endif
