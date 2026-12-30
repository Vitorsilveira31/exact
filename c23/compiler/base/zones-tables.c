// SPDX-License-Identifier: MIT-0 OR MIT OR Apache-2.0
// Packs the time zone tables into zones.bin, which zones.c embeds. The input is written by the
// oracle of tzdb_data 0.2.7 (its generated name lookup) and by tzdb 0.7.4 (the raw TZif files).
//
// Usage: zones-tables DATA OUT
//
// DATA has one line `asso` and one `wordlist` with the lookup tables, one `order` with the
// indices of the names in their order, and one `name INDEX NAME HEX` per name, whose raw file
// is HEX. OUT is the binary, little endian:
//   header: asso, wordlist, order, names and blobs, each as an offset and a count (10 u32);
//   asso: u16 each; wordlist: u16 each; order: u16 each;
//   names: u32 text offset, u32 text length, u32 blob index, for each index from 0;
//   blobs: u32 offset, u32 length, for each unique raw file;
//   then the text of the names and the bytes of the files, each file once.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    ASSO_COUNT = 257,
    WORDLIST_COUNT = 2522,
    NAME_COUNT = 599,
    ORDER_COUNT = 598,
    HEADER_SIZE = 40,
};

struct name_line {
    char *text;
    size_t length;
    uint8_t *raw;
    size_t raw_length;
    int seen;
};

struct packed {
    uint8_t *at;
    size_t count, room;
};

static void die(const char *message) {
    fprintf(stderr, "zones-tables: %s\n", message);
    exit(1);
}

static void put(struct packed *p, const void *data, size_t size) {
    if (p->count + size > p->room) {
        size_t room = (p->count + size) * 2 + 4096;
        p->at = realloc(p->at, room);
        if (!p->at) die("out of memory");
        p->room = room;
    }
    memcpy(p->at + p->count, data, size);
    p->count += size;
}

static void put_u16(struct packed *p, uint32_t value) {
    uint8_t b[2] = {(uint8_t)value, (uint8_t)(value >> 8)};
    put(p, b, 2);
}

static void put_u32(struct packed *p, uint32_t value) {
    uint8_t b[4] = {(uint8_t)value, (uint8_t)(value >> 8), (uint8_t)(value >> 16), (uint8_t)(value >> 24)};
    put(p, b, 4);
}

static int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static uint8_t *decode_hex(const char *hex, size_t length, size_t *out_length) {
    if (length % 2) die("odd hex length");
    uint8_t *bytes = malloc(length / 2 + 1);
    if (!bytes) die("out of memory");
    for (size_t i = 0; i < length / 2; i++) {
        int high = hex_value(hex[2 * i]), low = hex_value(hex[2 * i + 1]);
        if (high < 0 || low < 0) die("bad hex digit");
        bytes[i] = (uint8_t)(high * 16 + low);
    }
    *out_length = length / 2;
    return bytes;
}

// The numbers of a line after its keyword, in order; `count` must match.
static void read_numbers(const char *rest, size_t length, uint32_t *values, uint32_t count) {
    const char *end = rest + length;
    for (uint32_t i = 0; i < count; i++) {
        while (rest < end && *rest == ' ')
            rest++;
        if (rest == end) die("too few numbers");
        char *after = nullptr;
        unsigned long value = strtoul(rest, &after, 10);
        if (after == rest || after > end || value > UINT16_MAX) die("bad number");
        values[i] = (uint32_t)value;
        rest = after;
    }
    while (rest < end && *rest == ' ')
        rest++;
    if (rest != end) die("too many numbers");
}

static int starts(const char *line, size_t length, const char *word) {
    size_t n = strlen(word);
    return length >= n && memcmp(line, word, n) == 0 && (length == n || line[n] == ' ');
}

static char *read_file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) die("cannot open the data");
    char *text = nullptr;
    size_t count = 0, room = 0;
    for (;;) {
        if (count + 65536 + 1 > room) {
            room = (count + 65536) * 2;
            text = realloc(text, room);
            if (!text) die("out of memory");
        }
        size_t got = fread(text + count, 1, 65536, f);
        count += got;
        if (got == 0) break;
    }
    fclose(f);
    text[count] = '\0';
    *size = count;
    return text;
}

int main(int argc, char **argv) {
    if (argc != 3) die("usage: zones-tables DATA OUT");
    size_t size = 0;
    char *text = read_file(argv[1], &size);

    uint32_t asso[ASSO_COUNT] = {0}, wordlist[WORDLIST_COUNT] = {0}, order[ORDER_COUNT] = {0};
    int have_asso = 0, have_wordlist = 0, have_order = 0;
    struct name_line names[NAME_COUNT] = {0};
    names[0].text = "";

    char *line = text;
    while (line < text + size) {
        char *end = strchr(line, '\n');
        if (!end) end = text + size;
        size_t length = (size_t)(end - line);
        if (starts(line, length, "asso")) {
            read_numbers(line + 4, length - 4, asso, ASSO_COUNT);
            have_asso = 1;
        } else if (starts(line, length, "wordlist")) {
            read_numbers(line + 8, length - 8, wordlist, WORDLIST_COUNT);
            have_wordlist = 1;
        } else if (starts(line, length, "order")) {
            read_numbers(line + 5, length - 5, order, ORDER_COUNT);
            have_order = 1;
        } else if (starts(line, length, "name")) {
            char *after = nullptr;
            unsigned long index = strtoul(line + 5, &after, 10);
            if (after == line + 5 || *after != ' ' || index == 0 || index >= NAME_COUNT) die("bad name line");
            char *name = after + 1;
            char *space = memchr(name, ' ', (size_t)(line + length - name));
            if (!space) die("name without its file");
            struct name_line *entry = &names[index];
            if (entry->seen) die("name listed twice");
            entry->seen = 1;
            entry->text = name;
            entry->length = (size_t)(space - name);
            entry->raw = decode_hex(space + 1, (size_t)(line + length - space - 1), &entry->raw_length);
        }
        line = end + 1;
    }
    if (!have_asso || !have_wordlist || !have_order) die("a table is missing");
    for (uint32_t k = 1; k < NAME_COUNT; k++)
        if (!names[k].seen) die("a name is missing");

    // Each distinct file once; a name refers to its file by index.
    uint32_t blob_of[NAME_COUNT] = {0};
    struct name_line *blobs[NAME_COUNT] = {0};
    uint32_t blob_count = 0;
    for (uint32_t k = 1; k < NAME_COUNT; k++) {
        uint32_t found = blob_count;
        for (uint32_t b = 0; b < blob_count; b++) {
            struct name_line *other = blobs[b];
            if (other->raw_length == names[k].raw_length
                && memcmp(other->raw, names[k].raw, names[k].raw_length) == 0) {
                found = b;
                break;
            }
        }
        if (found == blob_count) blobs[blob_count++] = &names[k];
        blob_of[k] = found;
    }

    struct packed out = {0};
    size_t asso_at = HEADER_SIZE;
    size_t wordlist_at = asso_at + 2 * ASSO_COUNT;
    size_t order_at = wordlist_at + 2 * WORDLIST_COUNT;
    size_t names_at = order_at + 2 * ORDER_COUNT;
    size_t blobs_at = names_at + 12 * NAME_COUNT;
    size_t text_at = blobs_at + 8 * blob_count;
    size_t text_size = 0;
    for (uint32_t k = 0; k < NAME_COUNT; k++)
        text_size += names[k].length;
    size_t raw_at = text_at + text_size;

    // Each table as its offset and its count, in the order of the header.
    uint32_t header[10] = {
        (uint32_t)asso_at,  ASSO_COUNT,  (uint32_t)wordlist_at, WORDLIST_COUNT,
        (uint32_t)order_at, ORDER_COUNT, (uint32_t)names_at,    NAME_COUNT,
        (uint32_t)blobs_at, blob_count,
    };
    for (int i = 0; i < 10; i++)
        put_u32(&out, header[i]);
    for (uint32_t i = 0; i < ASSO_COUNT; i++)
        put_u16(&out, asso[i]);
    for (uint32_t i = 0; i < WORDLIST_COUNT; i++)
        put_u16(&out, wordlist[i]);
    for (uint32_t i = 0; i < ORDER_COUNT; i++)
        put_u16(&out, order[i]);
    size_t text_offset = text_at;
    size_t raw_offset = raw_at;
    for (uint32_t k = 0; k < NAME_COUNT; k++) {
        put_u32(&out, (uint32_t)text_offset);
        put_u32(&out, (uint32_t)names[k].length);
        put_u32(&out, k == 0 ? 0 : blob_of[k]);
        text_offset += names[k].length;
    }
    for (uint32_t b = 0; b < blob_count; b++) {
        put_u32(&out, (uint32_t)raw_offset);
        put_u32(&out, (uint32_t)blobs[b]->raw_length);
        raw_offset += blobs[b]->raw_length;
    }
    for (uint32_t k = 0; k < NAME_COUNT; k++)
        put(&out, names[k].text, names[k].length);
    for (uint32_t b = 0; b < blob_count; b++)
        put(&out, blobs[b]->raw, blobs[b]->raw_length);
    if (out.count != raw_offset) die("layout does not add up");

    FILE *f = fopen(argv[2], "wb");
    if (!f) die("cannot write the output");
    if (fwrite(out.at, 1, out.count, f) != out.count) die("short write");
    fclose(f);
    fprintf(stderr, "zones.bin: %zu bytes, %u distinct files\n", out.count, blob_count);
    return 0;
}
