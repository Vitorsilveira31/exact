#ifndef COMPILER_SELECTION_APK_H
#define COMPILER_SELECTION_APK_H
#include "../base/base.h"

// Both slices borrow the archive. The offset locates the raw data, size counts decoded bytes.
struct apk_entry {
    struct slice name, data;
    uint32_t size, offset;
    uint16_t method;
    uint32_t crc;
};

struct apk_archive {
    struct apk_entry *at;
    uint32_t count, room;
    uint64_t signature; // Total size of the APK signing block, including both lengths.
};

bool apk_read(struct slice bytes, struct apk_archive *out, struct slice *error);
bool apk_preview(struct slice bytes, struct apk_archive *out, struct slice *error);
bool apk_library_entries(struct slice bytes, struct apk_archive *out, struct slice *error);
bool apk_extract(const struct apk_entry *entry, struct slice *out, struct slice *error);
bool apk_elf(const struct apk_entry *entry, struct slice *error);
const struct apk_entry *apk_find(const struct apk_archive *apk, struct slice name);
#endif
