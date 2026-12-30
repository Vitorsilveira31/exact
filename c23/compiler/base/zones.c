// SPDX-License-Identifier: MIT-0 OR MIT OR Apache-2.0
// Time zone names and their TZif files, as tzdb 0.7.4 (IANA 2026f) gives them. The tables are
// zones.bin, which zones-tables.c packs from the crate's data.
#include "outside.h"

static const uint8_t tables[] = {
#if EXACT_ANDROID && !defined(__has_embed)
#include "zones.inc"
#else
#embed "zones.bin"
#endif
};

// The header holds the offset and the count of each table, as 32-bit little endian numbers.
enum header_field {
    ASSO_AT = 0,
    WORDLIST_AT = 2,
    WORDLIST_COUNT = 3,
    ORDER_AT = 4,
    ORDER_COUNT = 5,
    NAMES_AT = 6,
    BLOBS_AT = 8,
};

static uint32_t word32(size_t at) {
    return tables[at] | (uint32_t)tables[at + 1] << 8 | (uint32_t)tables[at + 2] << 16
           | (uint32_t)tables[at + 3] << 24;
}
static uint32_t word16(size_t at) {
    return tables[at] | (uint32_t)tables[at + 1] << 8;
}
static uint32_t header(enum header_field field) {
    return word32(4 * (size_t)field);
}

// A name of the tables and the index of its file. Index zero is the empty name.
struct name_entry {
    struct slice text;
    uint32_t blob;
};
static struct name_entry name_at(uint32_t index) {
    size_t at = header(NAMES_AT) + 12 * (size_t)index;
    struct slice text = {(const char *)tables + word32(at), word32(at + 4)};
    return (struct name_entry){text, word32(at + 8)};
}

// The hash of `tzdb_data`: the candidate's entry in the word list, given by a few bytes of the name.
static uint32_t asso(uint32_t index) {
    return word16(header(ASSO_AT) + 2 * (size_t)index);
}

// Equal after the bit 0x20 is set in both bytes, so `_` also matches DEL and `-` matches CR.
static bool same_folded(struct slice a, struct slice b) {
    if (a.length != b.length) return false;
    for (uint32_t i = 0; i < a.length; i++)
        if ((uint8_t)(a.at[i] | 0x20) != (uint8_t)(b.at[i] | 0x20)) return false;
    return true;
}

// The index of the name `text` names, or zero. The crate looks the name up through the hash only,
// so a name that the hash does not place where it is does not match, even when its letters do.
static uint32_t find_name(struct slice text) {
    uint32_t length = text.length;
    if (length < 2 || length > 32) return 0;
    const uint8_t *s = (const uint8_t *)text.at;
    size_t key = length;
    key += asso(s[length - 1]);
    key += asso(s[0]);
    key += asso(s[1] + 1u);
    if (length >= 4) key += asso(s[3]);
    if (length >= 6) key += asso(s[5] + 1u);
    if (length >= 8) key += asso(s[7] + 1u);
    if (length >= 9) key += asso(s[8]);
    if (length >= 11) key += asso(s[10]);
    if (length >= 12) key += asso(s[11]);
    if (length > 18) key += asso(s[18]);
    if (key >= header(WORDLIST_COUNT)) return 0;
    uint32_t index = word16(header(WORDLIST_AT) + 2 * key);
    if (!index) return 0;
    return same_folded(text, name_at(index).text) ? index : 0;
}

struct slice_list time_zone_names(void) {
    uint32_t count = header(ORDER_COUNT);
    struct slice *names = allocate(count * sizeof *names);
    for (uint32_t i = 0; i < count; i++)
        names[i] = name_at(word16(header(ORDER_AT) + 2 * (size_t)i)).text;
    return (struct slice_list){names, count, count};
}

bool time_zone_data(struct slice name, struct u8_list *out) {
    uint32_t index = find_name(name);
    if (!index) return false;
    struct name_entry entry = name_at(index);
    size_t blob = header(BLOBS_AT) + 8 * (size_t)entry.blob;
    uint32_t size = word32(blob + 4);
    uint8_t *bytes = copied(tables + word32(blob), size);
    *out = (struct u8_list){bytes, size, size};
    return true;
}
