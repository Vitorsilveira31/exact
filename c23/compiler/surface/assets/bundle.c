// game/asset/src/{bundle,catalogue}.rs and game/fixtures/plant-life/src/contract_hud.rs
#include "bundle.h"
#include "model.h"
#include "mips.h"
#include "../game-hash.h"
#include <stdlib.h>
#include <string.h>

#define INVALID(code) "invalid plant-life asset bundle: " code
enum { HEADER = 28, ROW = 64, RECT = 32, KEPT = 8 };
static const char allocation[] = "insufficient memory for plant-life asset bundle";

static uint32_t word(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint64_t wide(const uint8_t *p) {
    return word(p) | (uint64_t)word(p + 4) << 32;
}

uint64_t game_asset_hash(const uint8_t *bytes, size_t len) {
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    for (size_t i = 0; i < len; ++i)
        hash = (hash ^ bytes[i]) * UINT64_C(0x100000001b3);
    return hash;
}

// game/data/src/codec.rs. Hasher::bytes prefixes the payload with its u64 length.
uint64_t game_asset_digest(const uint8_t *bytes, size_t len) {
    uint64_t v[4];
    game_hash_begin(v);
    game_hash_absorb(v, len);
    uint64_t tail = ((uint64_t)len + 8) << 56;
    while (len >= 8) {
        game_hash_absorb(v, wide(bytes));
        len -= 8;
        bytes += 8;
    }
    for (size_t i = 0; i < len; ++i)
        tail |= (uint64_t)bytes[i] << (8 * i);
    return game_hash_finish(v, tail);
}

const struct game_asset_entry *game_asset_find(const struct game_asset_family *family, uint64_t handle) {
    size_t lo = 0, hi = family->count;
    while (lo < hi) {
        size_t at = lo + (hi - lo) / 2;
        const struct game_asset_entry *entry = &family->entries[at];
        if (entry->handle == handle)
            return entry;
        if (entry->handle < handle)
            lo = at + 1;
        else
            hi = at;
    }
    return nullptr;
}

const struct game_asset_record *game_asset_record(const struct game_asset_family *family, uint64_t key) {
    size_t lo = 0, hi = family->record_count;
    while (lo < hi) {
        size_t at = lo + (hi - lo) / 2;
        const struct game_asset_record *record = &family->records[at];
        if (record->digest == key)
            return record;
        if (record->digest < key)
            lo = at + 1;
        else
            hi = at;
    }
    return nullptr;
}

static struct game_asset_entry read_entry(const uint8_t *row) {
    return (struct game_asset_entry){
        .handle = wide(row),
        .digest = wide(row + 8),
        .group = wide(row + 16),
        .bytes = word(row + 24),
        .kind = row[28],
        .place = row[29],
        .sampling = row[30],
        .border = row[32],
        .keepers = row[33],
        .layer = word(row + 36),
        .origin = {word(row + 40), word(row + 44)},
        .size = {word(row + 48), word(row + 52)},
        .cells = {word(row + 56), word(row + 60)},
    };
}

static bool picture_size(struct game_asset_entry e) {
    uint32_t index = game_mip_class(e.size[0]);
    return e.keepers <= GAME_ASSET_BC7 && index != UINT32_MAX && e.cells[0] == 9 + index
           && e.bytes == 16 + game_mip_length((enum game_asset_encoding)e.keepers, e.size[0]);
}

static const char *check_entry(const uint8_t *cat, const uint8_t *row, uint32_t *next) {
    const struct game_asset_entry e = read_entry(row);
    uint32_t w = e.size[0], h = e.size[1], x = e.origin[0], y = e.origin[1];
    uint32_t a = e.cells[0], b = e.cells[1], form = row[31];
    if (row[34] || row[35])
        return INVALID("E0824");
    if (e.kind == GAME_ASSET_MODEL_PICTURE) {
        bool valid = e.place == 3 && e.sampling == 1 && !form && !x && !y && w == h
                     && b == 1 && e.border <= 1 && picture_size(e);
        return valid ? nullptr : INVALID("E0824");
    }
    bool unplaced = e.place == 3 && !e.sampling && !form && !e.border && !e.keepers && !e.layer && !x && !y;
    if (e.kind == GAME_ASSET_MODEL) {
        uint64_t size = GAME_MODEL_HEADER + (uint64_t)w * GAME_MODEL_VERTEX + (uint64_t)h * 4
                        + (uint64_t)a * GAME_MODEL_PART + (uint64_t)b * GAME_MODEL_MATERIAL;
        bool valid = unplaced && w && h && h % 3 == 0 && a && a <= 256 && b && b <= 65535
                     && size <= e.bytes && e.bytes <= GAME_MODEL_MAX_BYTES;
        return valid ? nullptr : INVALID("E0824");
    }
    if (e.kind == GAME_ASSET_SOUND) {
        if (!unplaced || b)
            return INVALID("E0824");
        if (!w || !h || !a)
            return INVALID("E0825");
        return h <= 2 && w % h == 0 ? nullptr : INVALID("E0830");
    }
    if (e.kind != GAME_ASSET_PICTURE)
        return INVALID("E0822");
    if (e.place > 2 || e.sampling > 1 || form > 1)
        return INVALID("E0824");
    if (!w || !h)
        return INVALID("E0825");
    if ((uint64_t)w * h > (UINT64_C(1) << 28))
        return INVALID("E0826");
    if (e.place == 2) {
        if (e.layer != UINT32_MAX || x || y || e.border || !e.keepers || e.keepers > KEPT)
            return INVALID("E0832");
    } else {
        uint32_t layer = word(cat + 16), pool = word(cat + 20 + 4 * e.place);
        if (e.place != e.sampling || e.keepers || e.layer >= pool
            || (uint64_t)x + w > layer || (uint64_t)y + h > layer)
            return INVALID("E0832");
    }
    if (!form) {
        bool fits = a && b && !(w % a) && !(h % b) && w / a > 2 * e.border && h / b > 2 * e.border;
        return fits ? nullptr : INVALID("E0828");
    }
    if (*next != a || !b || (uint64_t)a + b > word(cat + 12))
        return INVALID("E0829");
    const uint8_t *rects = cat + HEADER + (size_t)word(cat + 8) * ROW;
    for (size_t i = a; i < a + b; ++i) {
        const uint8_t *r = rects + i * RECT;
        uint32_t rx = word(r + 8), ry = word(r + 12), rw = word(r + 16), rh = word(r + 20);
        if (!rw || !rh || rx < x || ry < y || (uint64_t)rx + rw > (uint64_t)x + w
            || (uint64_t)ry + rh > (uint64_t)y + h)
            return INVALID("E0829");
    }
    *next += b;
    return nullptr;
}

static const char *check_catalogue(const uint8_t *cat, size_t len, uint8_t encoding) {
    if (len < HEADER)
        return INVALID("E0820");
    if (memcmp(cat, "EXAC", 4))
        return INVALID("E0821");
    if (cat[4] != 2)
        return INVALID("E0823");
    if (cat[5] || cat[6] || cat[7])
        return INVALID("E0824");
    uint32_t count = word(cat + 8), rects = word(cat + 12);
    if (HEADER + (uint64_t)count * ROW + (uint64_t)rects * RECT != len)
        return INVALID("E0827");
    uint64_t last = 0;
    uint32_t next = 0;
    bool matches = true;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *row = cat + HEADER + i * ROW;
        uint64_t handle = wide(row);
        if (i && handle <= last)
            return INVALID("E0831");
        last = handle;
        const char *error = check_entry(cat, row, &next);
        if (error)
            return error;
        if (row[28] == GAME_ASSET_MODEL_PICTURE && row[33] != encoding)
            matches = false;
    }
    if (next != rects)
        return INVALID("E0829");
    return matches ? nullptr : INVALID("E0824");
}

struct bytes {
    const uint8_t *at;
    size_t len;
};

static const uint8_t *take(struct bytes *source, size_t n) {
    if (source->len < n)
        return nullptr;
    const uint8_t *start = source->at;
    source->at += n;
    source->len -= n;
    return start;
}

struct catalogue {
    const uint8_t *bytes;
    uint32_t len;
    uint8_t encoding;
};

static const char *read_records(struct bytes source, struct game_asset_family *all) {
    const uint8_t *count = take(&source, 4);
    if (!count || word(count) > source.len / 12)
        return INVALID("E0820");
    all->record_count = word(count);
    all->records = calloc(all->record_count, sizeof *all->records);
    if (all->record_count && !all->records)
        return allocation;
    for (size_t i = 0; i < all->record_count; ++i) {
        const uint8_t *key = take(&source, 8);
        if (!key)
            return INVALID("E0820");
        struct game_asset_record *r = &all->records[i];
        r->digest = wide(key);
        if (i && r->digest <= all->records[i - 1].digest)
            return INVALID("E0831");
        const uint8_t *size = take(&source, 4);
        if (!size)
            return INVALID("E0820");
        r->len = word(size);
        r->bytes = take(&source, r->len);
        if (!r->bytes)
            return INVALID("E0820");
        if (game_asset_digest(r->bytes, r->len) != r->digest)
            return INVALID("E0835");
    }
    return source.len ? INVALID("E0827") : nullptr;
}

static const char *complete(const struct game_asset_family *all, struct catalogue cat) {
    uint32_t count = word(cat.bytes + 8);
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *row = cat.bytes + HEADER + i * ROW;
        const struct game_asset_record *record = game_asset_record(all, wide(row + 8));
        if (!record)
            return INVALID("E0837");
        if (record->len != word(row + 24))
            return INVALID("E0827");
    }
    return nullptr;
}

void game_assets_drop(struct game_asset_family *family) {
    if (!family)
        return;
    free((void *)family->catalogue);
    free(family->entries);
    free(family->records);
    free(family);
}

// A loose catalogue arrives before the records it names.
const char *game_asset_catalogue(const uint8_t *bytes, size_t len, enum game_asset_encoding encoding,
                                 struct game_asset_family **out) {
    *out = nullptr;
    const char *error = check_catalogue(bytes, len, encoding);
    if (error)
        return error + sizeof INVALID("") - 1;
    struct game_asset_family *family = calloc(1, sizeof *family);
    if (!family)
        return "E0101";
    family->encoding = encoding;
    family->count = word(bytes + 8);
    family->entries = calloc(family->count, sizeof *family->entries);
    if (family->count && !family->entries) {
        game_assets_drop(family);
        return "E0101";
    }
    for (size_t i = 0; i < family->count; ++i)
        family->entries[i] = read_entry(bytes + HEADER + i * ROW);
    *out = family;
    return nullptr;
}

// Every selected digest occurs once in the source, including records shared by several handles.
// The catalogue and the kept records fit in a single buffer no larger than the original bundle.
static const char *retain(const struct game_asset_family *all, struct catalogue cat,
                          struct game_asset_family **out) {
    struct game_asset_family *family = calloc(1, sizeof *family);
    if (!family)
        return allocation;
    family->count = word(cat.bytes + 8);
    family->entries = calloc(family->count, sizeof *family->entries);
    bool *keep = calloc(all->record_count, sizeof *keep);
    if ((all->record_count && !keep) || (family->count && !family->entries))
        goto fail;
    size_t length = cat.len;
    for (size_t i = 0; i < family->count; ++i) {
        struct game_asset_entry entry = read_entry(cat.bytes + HEADER + i * ROW);
        family->entries[i] = entry;
        const struct game_asset_record *record = game_asset_record(all, entry.digest);
        size_t at = (size_t)(record - all->records);
        if (!keep[at]) {
            keep[at] = true;
            ++family->record_count;
            length += record->len;
        }
    }
    family->records = calloc(family->record_count, sizeof *family->records);
    if (family->record_count && !family->records)
        goto fail;
    uint8_t *buffer = malloc(length);
    if (!buffer)
        goto fail;
    family->encoding = (enum game_asset_encoding)cat.encoding;
    family->catalogue = buffer;
    family->catalogue_len = cat.len;
    memcpy(buffer, cat.bytes, cat.len);
    buffer += cat.len;
    size_t next = 0;
    for (size_t i = 0; i < all->record_count; ++i) {
        if (!keep[i])
            continue;
        struct game_asset_record r = all->records[i];
        memcpy(buffer, r.bytes, r.len);
        r.bytes = buffer;
        family->records[next++] = r;
        buffer += r.len;
    }
    free(keep);
    *out = family;
    return nullptr;

fail:
    free(keep);
    game_assets_drop(family);
    return allocation;
}

const char *game_select_assets(const uint8_t *bytes, size_t len, bool astc, struct game_asset_family **out) {
    *out = nullptr;
    struct bytes source = {bytes, len};
    const uint8_t *magic = take(&source, 8);
    if (!magic)
        return INVALID("E0820");
    if (memcmp(magic, "EXASBND1", 8))
        return INVALID("E0821");
    const uint8_t *count = take(&source, 1);
    if (!count)
        return INVALID("E0820");
    if (!*count)
        return INVALID("E0825");
    struct catalogue families[GAME_ASSET_BC7 + 1] = {};
    unsigned seen = 0;
    const struct catalogue *chosen = nullptr;
    for (unsigned i = 0; i < *count; ++i) {
        const uint8_t *tag = take(&source, 1);
        if (!tag)
            return INVALID("E0820");
        if (*tag > GAME_ASSET_BC7)
            return INVALID("E0824");
        if (seen & (1u << *tag))
            return INVALID("E0831");
        seen |= 1u << *tag;
        const uint8_t *size = take(&source, 4);
        if (!size)
            return INVALID("E0820");
        const uint8_t *cat = take(&source, word(size));
        if (!cat)
            return INVALID("E0820");
        const char *error = check_catalogue(cat, word(size), *tag);
        if (error)
            return error;
        families[i] = (struct catalogue){cat, word(size), *tag};
        if (*tag == GAME_ASSET_RGBA8 && !chosen)
            chosen = &families[i];
        if (astc && (*tag == GAME_ASSET_ASTC4X4
                     || (*tag == GAME_ASSET_ASTC8X8 && (!chosen || chosen->encoding == GAME_ASSET_RGBA8))))
            chosen = &families[i];
    }
    struct game_asset_family all = {};
    const char *error = read_records(source, &all);
    for (unsigned i = 0; !error && i < *count; ++i)
        error = complete(&all, families[i]);
    if (!error)
        error = chosen ? retain(&all, *chosen, out) : "plant-life asset bundle contains no matching family";
    free(all.records);
    return error;
}
