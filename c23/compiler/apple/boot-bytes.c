// apple/src/boot_bytes.rs
#include "apple.h"
#include <string.h>
#if EXACT_MACOS
#include <sys/mman.h>
#endif

#if EXACT_MACOS
// boot_bytes.rs:21-26
void boot_bytes_storage_drop(struct boot_bytes_storage *self) {
    if (self->kind == BOOT_BYTES_STORAGE_MAPPED)
        munmap(self->mapped.first, self->mapped.second);
}
#endif

// boot_bytes.rs:30-59
struct boot_bytes boot_bytes_from_u8_list(struct u8_list bytes) {
    if (!bytes.count)
        return (struct boot_bytes){{.kind = BOOT_BYTES_STORAGE_HEAP, .heap = {}}};
    struct u8_list_option bundle = apple_bundled_plan(bytes);
    if (bundle.some)
        return (struct boot_bytes){{.kind = BOOT_BYTES_STORAGE_BUNDLED, .bundled = bundle.value}};
#if EXACT_MACOS
    if (bytes.count >= 1024 * 1024) {
        size_t len = bytes.count;
        // A new anonymous mapping cannot overlap the borrowed input.
        void *addr = mmap(nullptr, len, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
        if (addr != MAP_FAILED) {
            uint8_t *ptr = addr;
            memcpy(ptr, bytes.at, len);
            return (struct boot_bytes){{.kind = BOOT_BYTES_STORAGE_MAPPED, .mapped = {ptr, len}}};
        }
    }
#endif
    return (struct boot_bytes){{.kind = BOOT_BYTES_STORAGE_HEAP, .heap = COPY(bytes)}};
}

// boot_bytes.rs:64-72
struct u8_list boot_bytes_deref(const struct boot_bytes *self) {
    switch (self->value.kind) {
    case BOOT_BYTES_STORAGE_BUNDLED:
        return self->value.bundled;
    case BOOT_BYTES_STORAGE_HEAP:
        return self->value.heap;
#if EXACT_MACOS
    case BOOT_BYTES_STORAGE_MAPPED:
        return (struct u8_list){self->value.mapped.first, (uint32_t)self->value.mapped.second,
                                (uint32_t)self->value.mapped.second};
#endif
    }
    UNREACHABLE("boot_bytes_deref: unknown storage");
}
