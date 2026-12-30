#ifndef EXACT_DELIVERY_BOOT_IO_H
#define EXACT_DELIVERY_BOOT_IO_H
#include "store-internal.h"

static inline bool read_exact(int fd, uint8_t *bytes, size_t count, bool snapshot, struct slice *error) {
    while (count) {
        ssize_t received = read(fd, bytes, count > INT32_MAX ? INT32_MAX : count);
        if (received < 0 && errno == EINTR)
            continue;
        if (received < 0)
            return delivery_io(error);
        if (!received)
            return store_fail(error, snapshot ? DELIVERY_BLOB_LENGTH
                                              : TEXT("delivery I/O: failed to fill whole buffer"));
        bytes += received;
        count -= (size_t)received;
    }
    return true;
}
static inline uint64_t little_u64(const uint8_t *bytes) {
    uint64_t n = 0;
    for (unsigned i = 0; i < 8; ++i)
        n |= (uint64_t)bytes[i] << (i * 8);
    return n;
}
static inline void put_little_u64(uint8_t *bytes, uint64_t value) {
    for (unsigned i = 0; i < 8; ++i)
        bytes[i] = (uint8_t)(value >> (i * 8));
}
#endif
