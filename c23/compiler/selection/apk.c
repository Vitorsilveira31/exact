// android/tool/src/verify.rs and hybrid_verify.rs
#include "android.h"
#include "apk.h"
#include "../base/command.h"
#include <stdio.h>
#include <string.h>

static uint16_t half(const uint8_t *p) {
    return p[0] | (p[1] << 8);
}

static uint32_t word(const uint8_t *p) {
    return half(p) | ((uint32_t)half(p + 2) << 16);
}

static uint64_t word64(const uint8_t *p) {
    return word(p) | ((uint64_t)word(p + 4) << 32);
}

enum zip_kind { SIGNED_APK, RESOURCE_PREVIEW, LIBRARY_ARCHIVE };

static bool invalid_zip(enum zip_kind kind, struct slice *error) {
    if (kind == LIBRARY_ARCHIVE)
        *error = TEXT("File is not a zip file. Supply a valid JAR or AAR.");
    else if (kind == RESOURCE_PREVIEW)
        *error = TEXT("invalid compiled Android resources");
    else
        *error = TEXT("hybrid APK ZIP directory is malformed; rebuild the APK");
    return false;
}

struct apk_directory {
    uint32_t count, offset;
};

static bool directory_record(const uint8_t *record, uint64_t end, uint32_t comment, struct apk_directory *out) {
    uint32_t count = half(record + 10), size = word(record + 12), offset = word(record + 16);
    if (memcmp(record, "PK\005\006\0\0\0\0", 8) || half(record + 20) != comment
        || half(record + 8) != count || count * 46 > size || (uint64_t)offset + size != end)
        return false;
    *out = (struct apk_directory){count, offset};
    return true;
}

// The SDK pipeline writes a single-disk ZIP32 archive without an archive comment.
static bool directory(const uint8_t *record, uint64_t end, uint32_t least,
                      struct apk_directory *out, struct slice *error) {
    if (!directory_record(record, end, 0, out) || out->count < least)
        return invalid_zip(SIGNED_APK, error);
    if (out->count > 8192) {
        *error = format("hybrid APK has {} entries. The limit is 8192 total entries. "
                        "Reduce the number of bundled files.", out->count);
        return false;
    }
    return true;
}

// Limit the number of entries before alignment and signing. The signed
// package still goes through the full inventory and signature checks.
bool android_check_entries(struct slice apk, struct slice *error) {
    int32_t fd;
    struct file_error io;
    if (!file_open(apk, (struct file_options){.read = true}, &fd, &io)) {
        *error = format("open APK {}: {}", apk, io.text);
        return false;
    }
    struct file_information info;
    uint8_t record[22];
    FILE *stream = fdopen(fd, "rb");
    if (!stream) {
        io = file_error_last();
        file_close(fd);
        *error = format("read APK {}: {}", apk, io.text);
        return false;
    }
    bool read = file_status_of(fd, &info, nullptr) && info.size >= sizeof record
                && !fseek(stream, -(long)sizeof record, SEEK_END)
                && fread(record, 1, sizeof record, stream) == sizeof record;
    fclose(stream);
    struct apk_directory dir;
    return read ? directory(record, info.size - sizeof record, 4, &dir, error) : invalid_zip(SIGNED_APK, error);
}

static uint32_t signing_block(const uint8_t *bytes, uint32_t offset) {
    if (offset < 32 || memcmp(bytes + offset - 16, "APK Sig Block 42", 16))
        return 0;
    uint64_t size = word64(bytes + offset - 24);
    if (size < 24 || size > offset - 8 || word64(bytes + offset - 8 - size) != size)
        return 0;
    return (uint32_t)size + 8;
}

static bool read_entry(const uint8_t *bytes, uint32_t payload, uint32_t *index, uint32_t end,
                       enum zip_kind kind, struct apk_entry *entry, struct slice *error) {
    const uint8_t *row = bytes + *index;
    if (end - *index < 46 || memcmp(row, "PK\001\002", 4))
        return invalid_zip(kind, error);
    uint16_t flags = half(row + 8), method = half(row + 10);
    if (kind == SIGNED_APK && (flags & 8)) {
        *error = TEXT("hybrid APK ZIP data descriptors are unsupported; rebuild with the SDK pipeline");
        return false;
    }
    uint32_t length = word(row + 20), size = word(row + 24), local_offset = word(row + 42);
    uint32_t name_length = half(row + 28), row_length = 46 + name_length + half(row + 30) + half(row + 32);
    if (row_length > end - *index || local_offset > payload || payload - local_offset < 30
        || (flags & 1) || (method != 0 && method != 8) || (!method && length != size))
        return invalid_zip(kind, error);
    const uint8_t *local = bytes + local_offset;
    uint32_t header = 30 + name_length + half(local + 28);
    struct slice name = {(const char *)row + 46, name_length};
    if (header > payload - local_offset || length > payload - local_offset - header
        || memcmp(local, "PK\003\004", 4) || half(local + 6) != flags || half(local + 8) != method
        || (!(kind == LIBRARY_ARCHIVE && (flags & 8)) && memcmp(local + 14, row + 16, 12))
        || half(local + 26) != name_length
        || memcmp(local + 30, name.at, name_length) || !text_is_utf8(name))
        return invalid_zip(kind, error);
    uint32_t offset = local_offset + header;
    *entry = (struct apk_entry){.name = name, .data = {(const char *)bytes + offset, length},
                                .size = size, .offset = offset, .method = method, .crc = word(row + 16)};
    *index += row_length;
    return true;
}

static bool entries(const uint8_t *raw, struct apk_directory dir, uint32_t end, uint32_t signature,
                    enum zip_kind kind, struct apk_archive *out, struct slice *error) {
    struct apk_archive result = {.signature = signature};
    struct slice_set seen = {};
    uint32_t index = dir.offset;
    for (uint32_t i = 0; i < dir.count; i++) {
        struct apk_entry entry;
        TRY(read_entry(raw, dir.offset - signature, &index, end, kind, &entry, error));
        if (kind != RESOURCE_PREVIEW && !slice_set_add(&seen, entry.name) && kind == SIGNED_APK) {
            *error = format("duplicate hybrid APK entry {}", entry.name);
            return false;
        }
        PUSH(&result, entry);
    }
    // Resource previews inspect only the declared entries.
    if (kind != RESOURCE_PREVIEW && index != end)
        return invalid_zip(kind, error);
    if (kind == LIBRARY_ARCHIVE && seen.count != dir.count) {
        *error = TEXT("expected unique Android library entries. Supply a valid JAR or AAR.");
        return false;
    }
    *out = result;
    return true;
}

bool apk_read(struct slice bytes, struct apk_archive *out, struct slice *error) {
    if (bytes.length < 22)
        return invalid_zip(SIGNED_APK, error);
    const uint8_t *raw = (const uint8_t *)bytes.at;
    uint32_t end = bytes.length - 22;
    struct apk_directory dir;
    TRY(directory(raw + end, end, 4, &dir, error));
    uint32_t signature = signing_block(raw, dir.offset);
    if (!signature) {
        *error = TEXT("hybrid APK signature block is missing or malformed; sign with apksigner");
        return false;
    }
    return entries(raw, dir, end, signature, SIGNED_APK, out, error);
}

bool apk_preview(struct slice bytes, struct apk_archive *out, struct slice *error) {
    if (bytes.length < 22)
        return invalid_zip(SIGNED_APK, error);
    const uint8_t *raw = (const uint8_t *)bytes.at;
    uint32_t end = bytes.length - 22;
    struct apk_directory dir;
    TRY(directory(raw + end, end, 2, &dir, error));
    return entries(raw, dir, end, 0, RESOURCE_PREVIEW, out, error);
}

bool apk_library_entries(struct slice bytes, struct apk_archive *out, struct slice *error) {
    // A JAR or AAR may have a ZIP comment and use a data descriptor after the file payload.
    uint32_t end = bytes.length < 22 ? NONE : slice_rfind(slice_to(bytes, bytes.length - 18), TEXT("PK\005\006"));
    const uint8_t *raw = (const uint8_t *)bytes.at;
    struct apk_directory dir;
    if (end == NONE || !directory_record(raw + end, end, bytes.length - end - 22, &dir))
        return invalid_zip(LIBRARY_ARCHIVE, error);
    return entries(raw, dir, end, 0, LIBRARY_ARCHIVE, out, error);
}

const struct apk_entry *apk_find(const struct apk_archive *apk, struct slice name) {
    EACH (entry, *apk)
        if (slice_equal(entry->name, name))
            return entry;
    return nullptr;
}

bool apk_extract(const struct apk_entry *entry, struct slice *out, struct slice *error) {
    struct slice bytes = entry->data;
    if (entry->method == 8) {
        struct u8_list decoded;
        struct file_error io;
        if (!inflate_raw(bytes, (uint64_t)entry->size + 1, &decoded, &io)) {
            *error = format("{}: {}.", entry->name, io.text);
            return false;
        }
        bytes = text_of_bytes(decoded);
    }
    if (bytes.length != entry->size || crc32(0, bytes) != entry->crc) {
        *error = format("Bad CRC-32 for file '{}'.", entry->name);
        return false;
    }
    *out = bytes;
    return true;
}

bool apk_elf(const struct apk_entry *entry, struct slice *error) {
    if (entry->method != 0) {
        *error = format("{} must be stored uncompressed (zip -0)", entry->name);
        return false;
    }
    const uint8_t *bytes = (const uint8_t *)entry->data.at;
    uint64_t size = entry->data.length;
    struct slice invalid = TEXT("native library must be an ELF64 AArch64 shared object; rebuild with NDK clang");
    if (size < 64 || memcmp(bytes, "\177ELF\002\001\001", 7) || half(bytes + 16) != 3
        || half(bytes + 18) != 183 || half(bytes + 54) != 56) {
        *error = invalid;
        return false;
    }
    uint64_t table = word64(bytes + 32);
    uint32_t count = half(bytes + 56);
    if (table > size || count * 56 > size - table) {
        *error = invalid;
        return false;
    }
    bool loaded = false;
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *header = bytes + table + i * 56;
        if (word(header) != 1)
            continue;
        loaded = true;
        uint64_t offset = word64(header + 8), address = word64(header + 16);
        uint64_t file = word64(header + 32), memory = word64(header + 40), alignment = word64(header + 48);
        if (alignment < 16384 || (alignment & (alignment - 1)) || offset % alignment != address % alignment
            || file > memory || offset > size || file > size - offset) {
            *error = format("PT_LOAD #{} has invalid bounds or 16 KiB alignment; "
                            "relink with -Wl,-z,max-page-size=16384", i);
            return false;
        }
    }
    if (!loaded) {
        *error = TEXT("native library has no PT_LOAD segments; rebuild the shared object");
        return false;
    }
    return true;
}
