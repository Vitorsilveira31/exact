// Writes the tables of unicode.c from the scalar properties that the oracle
// prints for Unicode 17.0 (`unicode SCALARS`, see calls/check):
//
//     unicode-tables SCALARS > unicode-data.h
//     unicode-tables SCALARS pool > unicode-pool.h
//
// Each line of SCALARS is `HEX property...`, or `+ HEX HEX = HEX` for a canonical
// composition. The properties are ccc, gcb, incb, mn, ideo, pict, nfd and nfkd.
// Hangul syllables are left out of the class tables: their gcb and their
// decomposition follow from the syllable's index, and the generator checks that.
// The decomposition targets are in unicode-pool.h, which unicode-data.h includes.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CODES 0x110000
#define MAX_PAIRS 4096
#define MAX_MAPPINGS 8192
#define MAX_POOL 65536

// Numbers of the grapheme classes, as the header unicode.h names them.
enum gcb_class {
    GCB_OTHER,
    GCB_CR,
    GCB_LF,
    GCB_CONTROL,
    GCB_EXTEND,
    GCB_ZWJ,
    GCB_REGIONAL,
    GCB_PREPEND,
    GCB_SPACING,
    GCB_L,
    GCB_V,
    GCB_T,
    GCB_LV,
    GCB_LVT,
    GCB_COUNT
};
enum incb_class { INCB_OTHER, INCB_CONSONANT, INCB_LINKER, INCB_EXTEND };
enum flag_bit { FLAG_MARK = 1, FLAG_IDEO = 2, FLAG_PICT = 4 };

static uint8_t ccc_of[CODES], gcb_of[CODES], incb_of[CODES], flags_of[CODES];

// A decomposition of `key` is `length` code points of `raw` from `start`.
struct mapping {
    uint32_t key, start, length;
};
static struct mapping canonical[MAX_MAPPINGS], compat[MAX_MAPPINGS];
static uint32_t canonical_count, compat_count;
static uint32_t raw[MAX_POOL], raw_count;

struct pair {
    uint32_t first, second, composite;
};
static struct pair pairs[MAX_PAIRS];
static uint32_t pair_count;

static void fail(const char *what, uint32_t code) {
    fprintf(stderr, "unicode-tables: %s at %x\n", what, code);
    exit(1);
}

static int gcb_id(const char *name) {
    static const char *const names[GCB_COUNT] = {
        "Other",   "CR",          "LF", "Control", "Extend", "ZWJ", "RegionalIndicator",
        "Prepend", "SpacingMark", "L",  "V",       "T",      "LV",  "LVT",
    };
    for (int i = 1; i < GCB_COUNT; i++)
        if (!strcmp(name, names[i])) return i;
    fprintf(stderr, "unicode-tables: unknown gcb %s\n", name);
    exit(1);
}

static int incb_id(const char *name) {
    if (!strcmp(name, "Consonant")) return INCB_CONSONANT;
    if (!strcmp(name, "Linker")) return INCB_LINKER;
    if (!strcmp(name, "Extend")) return INCB_EXTEND;
    fprintf(stderr, "unicode-tables: unknown incb %s\n", name);
    exit(1);
}

static void read_mapping(const char *list, struct mapping *entry) {
    entry->start = raw_count;
    entry->length = 0;
    for (const char *at = list; *at;) {
        char *end;
        if (raw_count >= MAX_POOL) fail("pool is full", entry->key);
        raw[raw_count++] = (uint32_t)strtoul(at, &end, 16);
        entry->length++;
        at = *end == ',' ? end + 1 : end;
    }
}

static void read_line(char *line) {
    if (line[0] == '+') {
        if (pair_count >= MAX_PAIRS) fail("too many pairs", 0);
        struct pair *p = &pairs[pair_count++];
        if (sscanf(line, "+ %x %x = %x", &p->first, &p->second, &p->composite) != 3) fail("bad pair line", 0);
        return;
    }
    char *token = strtok(line, " \n");
    uint32_t code = (uint32_t)strtoul(token, nullptr, 16);
    if (code >= CODES) fail("code out of range", code);
    while ((token = strtok(nullptr, " \n"))) {
        if (!strncmp(token, "nfd=", 4)) {
            if (canonical_count >= MAX_MAPPINGS) fail("too many canonical", code);
            struct mapping *m = &canonical[canonical_count++];
            m->key = code;
            read_mapping(token + 4, m);
        } else if (!strncmp(token, "nfkd=", 5)) {
            if (compat_count >= MAX_MAPPINGS) fail("too many compat", code);
            struct mapping *m = &compat[compat_count++];
            m->key = code;
            read_mapping(token + 5, m);
        } else if (!strncmp(token, "ccc=", 4)) {
            ccc_of[code] = (uint8_t)atoi(token + 4);
        } else if (!strncmp(token, "gcb=", 4)) {
            gcb_of[code] = (uint8_t)gcb_id(token + 4);
        } else if (!strncmp(token, "incb=", 5)) {
            incb_of[code] = (uint8_t)incb_id(token + 5);
        } else if (!strcmp(token, "mn")) {
            flags_of[code] |= FLAG_MARK;
        } else if (!strcmp(token, "ideo")) {
            flags_of[code] |= FLAG_IDEO;
        } else if (!strcmp(token, "pict")) {
            flags_of[code] |= FLAG_PICT;
        }
    }
}

// The values the Hangul block must have, as the syllable's index says.
static void check_hangul(void) {
    for (uint32_t c = 0xac00; c <= 0xd7a3; c++) {
        int want = (c - 0xac00) % 28 == 0 ? GCB_LV : GCB_LVT;
        if (gcb_of[c] != want) fail("hangul class is not computed", c);
        gcb_of[c] = 0;
    }
    for (uint32_t c = 0; c < CODES; c++)
        if (gcb_of[c] == GCB_LV || gcb_of[c] == GCB_LVT) fail("hangul class outside the block", c);
}

static int canonical_key(uint32_t code) {
    for (uint32_t i = 0; i < canonical_count; i++)
        if (canonical[i].key == code) return 1;
    return 0;
}

static int compat_key(uint32_t code) {
    for (uint32_t i = 0; i < compat_count; i++)
        if (compat[i].key == code) return 1;
    return 0;
}

// Every decomposition is complete: no target decomposes again under its own form.
static void check_complete(void) {
    for (uint32_t i = 0; i < canonical_count; i++)
        for (uint32_t j = 0; j < canonical[i].length; j++)
            if (canonical_key(raw[canonical[i].start + j]))
                fail("a canonical decomposition is not complete", canonical[i].key);
    for (uint32_t i = 0; i < compat_count; i++)
        for (uint32_t j = 0; j < compat[i].length; j++) {
            uint32_t target = raw[compat[i].start + j];
            if (canonical_key(target) || compat_key(target))
                fail("a compatibility decomposition is not complete", compat[i].key);
        }
}

// Prints the runs of the nonzero values, six to a line.
static void print_runs(const char *name, const uint8_t *value) {
    uint32_t runs = 0;
    printf("static const struct unicode_run %s[] = {\n    ", name);
    for (uint32_t c = 0; c < CODES;) {
        if (!value[c]) {
            c++;
            continue;
        }
        uint32_t end = c;
        while (end < CODES && value[end] == value[c] && end - c < 65535)
            end++;
        printf("{0x%x, %u, %u},%s", c, end - c, value[c], ++runs % 6 ? " " : "\n    ");
        c = end;
    }
    printf("\n};\n");
    fprintf(stderr, "%s: %u runs\n", name, runs);
}

static void print_flag_runs(const char *name, uint8_t mask) {
    static uint8_t value[CODES];
    for (uint32_t c = 0; c < CODES; c++)
        value[c] = (flags_of[c] & mask) != 0;
    print_runs(name, value);
}

// Writes the targets of `list` into `out` as 16-bit units: a code point above
// 0xfffe is 0xffff followed by its high and low halves. `starts` gets the unit
// where each entry begins, and the end after the last one. Returns the new count.
static uint32_t encode(uint16_t *out, uint32_t count, const struct mapping *list, uint32_t entries,
                       uint32_t *starts) {
    for (uint32_t i = 0; i < entries; i++) {
        starts[i] = count;
        for (uint32_t j = 0; j < list[i].length; j++) {
            uint32_t code = raw[list[i].start + j];
            if (code < 0xffff) {
                out[count++] = (uint16_t)code;
            } else {
                out[count++] = 0xffff;
                out[count++] = (uint16_t)(code >> 16);
                out[count++] = (uint16_t)code;
            }
        }
    }
    starts[entries] = count;
    return count;
}

// Prints `count` values, `per_row` to a line, in the format `format`.
static void print_values(const char *type, const char *name, const char *format, const uint32_t *values,
                         uint32_t count, uint32_t per_row) {
    printf("static const %s %s[%u] = {\n", type, name, count);
    for (uint32_t i = 0; i < count; i++) {
        if (i % per_row == 0) printf("    ");
        printf(format, values[i]);
        printf("%s", i % per_row == per_row - 1 || i + 1 == count ? "\n" : " ");
    }
    printf("};\n");
}

static int by_pair(const void *a, const void *b) {
    const struct pair *x = a, *y = b;
    if (x->first != y->first) return x->first < y->first ? -1 : 1;
    return x->second < y->second ? -1 : x->second > y->second;
}

// The decompositions: keys, the unit where each one's targets start, and the pool.
static void print_decompositions(void) {
    static uint16_t units[MAX_POOL];
    static uint32_t canonical_starts[MAX_MAPPINGS + 1], compat_starts[MAX_MAPPINGS + 1];
    static uint32_t canonical_keys[MAX_MAPPINGS], compat_keys[MAX_MAPPINGS];
    uint32_t count = encode(units, 0, canonical, canonical_count, canonical_starts);
    count = encode(units, count, compat, compat_count, compat_starts);
    for (uint32_t i = 0; i < canonical_count; i++)
        canonical_keys[i] = canonical[i].key;
    for (uint32_t i = 0; i < compat_count; i++)
        compat_keys[i] = compat[i].key;
    print_values("uint32_t", "unicode_canonical_keys", "0x%x,", canonical_keys, canonical_count, 16);
    print_values("uint32_t", "unicode_compat_keys", "0x%x,", compat_keys, compat_count, 16);
    print_values("uint16_t", "unicode_canonical_starts", "%u,", canonical_starts, canonical_count + 1, 16);
    print_values("uint16_t", "unicode_compat_starts", "%u,", compat_starts, compat_count + 1, 16);
    printf("static const uint16_t unicode_pool[%u] = {\n", count);
    for (uint32_t i = 0; i < count; i++) {
        if (i % 16 == 0) printf("    ");
        printf("0x%x,%s", units[i], i % 16 == 15 || i + 1 == count ? "\n" : " ");
    }
    printf("};\n");
    fprintf(stderr, "pool %u units, canonical %u, compat %u\n", count, canonical_count, compat_count);
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3 || (argc == 3 && strcmp(argv[2], "pool"))) {
        fprintf(stderr, "usage: unicode-tables SCALARS [pool] > FILE\n");
        return 2;
    }
    FILE *file = fopen(argv[1], "r");
    if (!file) return 2;
    static char line[1024];
    while (fgets(line, sizeof line, file))
        read_line(line);
    fclose(file);
    check_hangul();
    check_complete();
    if (argc == 3) {
        printf("// Generated by unicode-tables.c from the Unicode 17.0 character data, which is\n");
        printf("// under the UNICODE LICENSE V3 (Copyright (c) 1991-2025 Unicode, Inc.).\n");
        printf("// The decomposition targets of unicode-data.h.\n\n");
        print_decompositions();
        return 0;
    }
    qsort(pairs, pair_count, sizeof pairs[0], by_pair);
    printf("// Generated by unicode-tables.c from the Unicode 17.0 character data, which is\n");
    printf("// under the UNICODE LICENSE V3 (Copyright (c) 1991-2025 Unicode, Inc.).\n");
    printf("// The decomposition targets are in unicode-pool.h.\n");
    printf("#ifndef ENGINE_UNICODE_DATA_H\n#define ENGINE_UNICODE_DATA_H\n#include <stdint.h>\n\n");
    printf("// A run of `count` codes from `first` that share `value`.\n");
    printf("struct unicode_run {\n    uint32_t first;\n    uint16_t count;\n    uint8_t value;\n};\n");
    printf("struct unicode_pair {\n    uint32_t first, second, composite;\n};\n\n");
    print_runs("unicode_ccc_runs", ccc_of);
    print_runs("unicode_gcb_runs", gcb_of);
    print_runs("unicode_incb_runs", incb_of);
    print_flag_runs("unicode_mark_runs", FLAG_MARK);
    print_flag_runs("unicode_ideo_runs", FLAG_IDEO);
    print_flag_runs("unicode_pict_runs", FLAG_PICT);
    printf("static const struct unicode_pair unicode_pairs[%u] = {\n", pair_count);
    for (uint32_t i = 0; i < pair_count; i++) {
        if (i % 3 == 0) printf("    ");
        printf("{0x%x, 0x%x, 0x%x},%s", pairs[i].first, pairs[i].second, pairs[i].composite,
               i % 3 == 2 || i + 1 == pair_count ? "\n" : " ");
    }
    printf("};\n\n#include \"unicode-pool.h\"\n#endif\n");
    fprintf(stderr, "pairs %u\n", pair_count);
    return 0;
}
