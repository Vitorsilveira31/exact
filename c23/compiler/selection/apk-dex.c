// android/tool/src/game.rs and hybrid_verify.rs
#include "apk-dex.h"
#include <string.h>

uint32_t apk_dex_index(struct slice name) {
    if (slice_is(name, "classes.dex"))
        return 1;
    struct slice digits;
    if (!slice_strip_prefix(name, TEXT("classes"), &digits)
        || !slice_strip_suffix(digits, TEXT(".dex"), &digits) || !digits.length || digits.at[0] == '0')
        return 0;
    for (uint32_t i = 0; i < digits.length; i++)
        if (!is_ascii_digit(digits.at[i]))
            return 0;
    uint32_t index;
    return slice_u32(digits, &index) && index >= 2 ? index : 0;
}

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static uint32_t word(const uint8_t *p) {
    return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

struct dex_table {
    uint32_t count, offset;
};

static bool table(struct slice dex, uint32_t header, uint32_t at, uint32_t width, const char *name,
                  struct dex_table *out, struct slice *error) {
    const uint8_t *p = (const uint8_t *)dex.at + at;
    uint32_t count = word(p), offset = word(p + 4);
    uint64_t end = offset + (uint64_t)count * width;
    if (count && (offset < header || end > dex.length))
        return refuse(error, format("malformed DEX: {} table ({}..{}) exceeds DEX size {}",
                                    name, offset, end, dex.length));
    *out = (struct dex_table){count, offset};
    return true;
}

static bool string_length(const uint8_t **at, const uint8_t *end, uint32_t *length, struct slice *error) {
    uint32_t units = 0;
    for (uint32_t shift = 0; shift <= 28; shift += 7) {
        if (*at == end)
            return refuse(error, TEXT("malformed DEX: string_data_off out of bounds"));
        uint8_t byte = *(*at)++;
        if (shift == 28 && (byte & 0xf0))
            return refuse(error, TEXT("malformed DEX: ULEB128 string length overflow"));
        units |= (uint32_t)(byte & 0x7f) << shift;
        if (!(byte & 0x80)) {
            if (shift && !byte)
                return refuse(error, TEXT("malformed DEX: non-canonical overlong ULEB128 string length"));
            *length = units;
            return true;
        }
    }
    return refuse(error, TEXT("malformed DEX: unterminated ULEB128 string length"));
}

static bool three_bytes(const uint8_t **at, const uint8_t *end, uint32_t *out, struct slice *error) {
    const uint8_t *p = *at;
    if (end - p < 3 || (p[0] & 0xf0) != 0xe0 || (p[1] & 0xc0) != 0x80 || (p[2] & 0xc0) != 0x80)
        return refuse(error, TEXT("malformed DEX: invalid 3-byte MUTF-8 sequence"));
    if (p[0] == 0xe0 && p[1] < 0xa0)
        return refuse(error, TEXT("malformed DEX: overlong 3-byte MUTF-8 sequence"));
    *out = ((p[0] & 15) << 12) | ((p[1] & 63) << 6) | (p[2] & 63);
    *at += 3;
    return true;
}

// DEX counts UTF-16 code units. A supplementary scalar uses two encoded surrogates.
static bool descriptor(const uint8_t *p, const uint8_t *end, struct slice *name, struct slice *error) {
    uint32_t length;
    TRY(string_length(&p, end, &length, error));
    const uint8_t *nul = memchr(p, 0, end - p);
    if (!nul)
        return refuse(error, TEXT("malformed DEX: string_data missing NUL terminator"));
    struct builder text = {};
    uint32_t units = 0;
    while (p < nul) {
        uint32_t code;
        if (*p < 0x80) {
            code = *p++;
        } else if ((*p & 0xe0) == 0xc0) {
            if (nul - p < 2 || (p[1] & 0xc0) != 0x80)
                return refuse(error, TEXT("malformed DEX: invalid 2-byte MUTF-8 sequence"));
            if (p[0] < 0xc2 && !(p[0] == 0xc0 && p[1] == 0x80))
                return refuse(error, TEXT("malformed DEX: overlong 2-byte MUTF-8 sequence"));
            code = ((p[0] & 31) << 6) | (p[1] & 63);
            p += 2;
        } else if ((*p & 0xf0) == 0xe0) {
            TRY(three_bytes(&p, nul, &code, error));
            if (code >= 0xd800 && code <= 0xdbff) {
                uint32_t low;
                TRY(three_bytes(&p, nul, &low, error));
                if (low < 0xdc00 || low > 0xdfff)
                    return refuse(error, TEXT("malformed DEX: unpaired high surrogate in MUTF-8"));
                code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
            } else if (code >= 0xdc00 && code <= 0xdfff) {
                return refuse(error, TEXT("malformed DEX: unpaired low surrogate in MUTF-8"));
            }
        } else {
            return refuse(error, TEXT("malformed DEX: invalid MUTF-8 leading byte"));
        }
        units += code > 0xffff ? 2 : 1;
        put_code_point(&text, code);
    }
    if (units != length)
        return refuse(error, format("malformed DEX: string_data utf16_size {} != decoded {}", length, units));
    struct slice inner, invalid = TEXT("malformed DEX: invalid class descriptor");
    if (!slice_strip_prefix(built(&text), TEXT("L"), &inner)
        || !slice_strip_suffix(inner, TEXT(";"), &inner) || !inner.length
        || slice_starts(inner, TEXT("/")) || slice_ends(inner, TEXT("/")) || slice_contains(inner, TEXT("//")))
        return refuse(error, invalid);
    for (uint32_t i = 0; i < inner.length; i++) {
        uint8_t byte = (uint8_t)inner.at[i];
        if (byte < 0x20 || byte == ';' || byte == '[' || byte == '.')
            return refuse(error, invalid);
    }
    *name = slice_replace(inner, TEXT("/"), TEXT("."));
    return true;
}

static bool collect_classes(struct slice dex, struct slice_set *out, struct slice *error) {
    const uint8_t *bytes = (const uint8_t *)dex.at;
    if (dex.length < 0x70 || memcmp(bytes, "dex\n", 4) || bytes[7])
        return refuse(error, TEXT("malformed DEX: invalid magic or header shorter than 112 bytes"));
    struct slice version = slice_range(dex, 4, 7);
    if (!slice_in(version, "035", "037", "038", "039", "040", "041"))
        return refuse(error, format("malformed DEX: unsupported version {:?}", lossy_utf8(version.at, 3)));
    uint32_t header = word(bytes + 0x24), expected = slice_is(version, "041") ? 0x78 : 0x70;
    if (header != expected)
        return refuse(error, format("malformed DEX: header_size 0x{:x} != expected 0x{:x}", header, expected));
    uint32_t size = word(bytes + 0x20);
    if (size < header || size != dex.length)
        return refuse(error, format("malformed DEX: header file_size {} != actual {} (min {})",
                                    size, dex.length, header));
    if (header == 0x78) {
        uint32_t container = word(bytes + 0x70), offset = word(bytes + 0x74);
        if (container != size || offset)
            return refuse(error, format("malformed DEX: unsupported DEX 041 container "
                                        "(container_size={}, header_offset={}, file_size={})",
                                        container, offset, size));
    }
    uint32_t endian = word(bytes + 0x28);
    if (endian != 0x12345678)
        return refuse(error, format("malformed DEX: unsupported endian_tag 0x{:x}", endian));
    struct dex_table strings, types, classes;
    TRY(table(dex, header, 0x38, 4, "string_ids", &strings, error));
    TRY(table(dex, header, 0x40, 4, "type_ids", &types, error));
    TRY(table(dex, header, 0x60, 32, "class_defs", &classes, error));
    for (uint32_t i = 0; i < classes.count; i++) {
        uint32_t type = word(bytes + classes.offset + i * 32);
        if (type >= types.count)
            return refuse(error, format("malformed DEX: class_def[{}] class_idx {} >= type_ids_size {}",
                                        i, type, types.count));
        uint32_t index = word(bytes + types.offset + type * 4);
        if (index >= strings.count)
            return refuse(error, format("malformed DEX: type_id[{}] descriptor_idx {} >= string_ids_size {}",
                                        type, index, strings.count));
        uint32_t at = word(bytes + strings.offset + index * 4);
        if (at < header || at >= size)
            return refuse(error, format("malformed DEX: string_data_off 0x{:x} out of data bounds", at));
        struct slice name;
        TRY(descriptor(bytes + at, bytes + size, &name, error));
        if (!slice_set_add(out, name))
            return refuse(error, TEXT("hybrid APK contains duplicate DEX class definitions; rebuild the APK"));
    }
    return true;
}

bool apk_dex_classes(const struct apk_archive *apk, struct slice_set *dex, struct slice *error) {
    struct slice invalid = TEXT("hybrid APK DEX entries must be canonical contiguous classes.dex, classes2.dex, ...");
    const struct apk_entry **ordered = allocate(apk->count * sizeof *ordered);
    uint32_t count = 0;
    EACH (entry, *apk) {
        uint32_t index = apk_dex_index(entry->name);
        if (!index)
            continue;
        if (entry->method)
            return refuse(error, format("{} must be stored uncompressed (zip -0)", entry->name));
        if (index > apk->count || ordered[index - 1])
            return refuse(error, invalid);
        ordered[index - 1] = entry;
        count++;
    }
    if (!count)
        return refuse(error, invalid);
    for (uint32_t i = 0; i < count; i++)
        if (!ordered[i])
            return refuse(error, invalid);
    struct slice_set names = {};
    for (uint32_t i = 0; i < count; i++)
        TRY(collect_classes(ordered[i]->data, &names, error));
    *dex = names;
    return true;
}
