// Writes web-host-data.bin, the UTS 46 tables that web-host.c embeds, from the mapping that the url oracle
// prints for each code point.
// Usage: web-host-tables MAP OUT, where MAP holds lines `M <code> <status> <mapped…>`, `K <code> <flags>` and
// `B <code> <group>`. Build: cc -std=c2x -O2 -Wall -Wextra -o web-host-tables web-host-tables.c
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_RANGES 400000
#define MAX_MAPPED 400000

struct range {
    uint32_t first, last;
    char status;
    int32_t value;
    uint32_t count;
};

static struct range ranges[MAX_RANGES];
static uint32_t range_count;
static uint32_t mapped[MAX_MAPPED];
static uint32_t mapped_count;

struct property {
    uint32_t first, last;
    uint8_t flags;
};
static struct property properties[MAX_RANGES];
static uint32_t joining_count;

struct bidi {
    uint32_t first, last;
    uint8_t group;
};
static struct bidi bidis[MAX_RANGES];
static uint32_t bidi_count;

static void add_bidi(uint32_t code, uint8_t group) {
    struct bidi *last = bidi_count ? &bidis[bidi_count - 1] : nullptr;
    if (last && last->last + 1 == code && last->group == group) {
        last->last = code;
        return;
    }
    bidis[bidi_count++] = (struct bidi){code, code, group};
}

static void add_property(uint32_t code, uint8_t flags) {
    struct property *last = joining_count ? &properties[joining_count - 1] : nullptr;
    if (last && last->last + 1 == code && last->flags == flags) {
        last->last = code;
        return;
    }
    properties[joining_count++] = (struct property){code, code, flags};
}

static struct range *last_range(void) {
    return range_count ? &ranges[range_count - 1] : nullptr;
}

static void add_plain(uint32_t code, char status) {
    struct range *last = last_range();
    if (last && last->last + 1 == code && last->status == status
        && (status == 'V' || status == 'I' || status == 'J')) {
        last->last = code;
        return;
    }
    ranges[range_count++] = (struct range){code, code, status, 0, 0};
}

static void add_single(uint32_t code, uint32_t target) {
    struct range *last = last_range();
    int32_t delta = (int32_t)target - (int32_t)code;
    if (last && last->status == 'M' && last->last + 1 == code && last->value == delta) {
        last->last = code;
        return;
    }
    ranges[range_count++] = (struct range){code, code, 'M', delta, 0};
}

static void add_sequence(uint32_t code, const uint32_t *targets, uint32_t count) {
    if (mapped_count + count > MAX_MAPPED || range_count >= MAX_RANGES) {
        fprintf(stderr, "web-host-tables: table too large\n");
        exit(1);
    }
    ranges[range_count++] = (struct range){code, code, 'N', (int32_t)mapped_count, count};
    for (uint32_t i = 0; i < count; i++)
        mapped[mapped_count++] = targets[i];
}

static void read_line(char *line) {
    uint32_t code = 0, targets[64], count = 0;
    char status = 0;
    char *cursor = line + 2;
    if (sscanf(cursor, "%" SCNx32 " %c", &code, &status) != 2) return;
    cursor = strchr(cursor, status) + 1;
    if (status == 'D') return;
    if (status == 'M' || status == 'J') {
        while (*cursor) {
            while (*cursor == ' ')
                cursor++;
            if (!*cursor || *cursor == '\n') break;
            targets[count++] = (uint32_t)strtoul(cursor, &cursor, 16);
        }
    }
    if (status == 'M' && count == 1) {
        add_single(code, targets[0]);
    } else if (status == 'M') {
        add_sequence(code, targets, count);
    } else {
        add_plain(code, status);
    }
}

static void write_u32(FILE *out, uint32_t value) {
    for (int i = 0; i < 4; i++)
        fputc((int)((value >> (8 * i)) & 255), out);
}

// The file layout, all integers little-endian: the four counts (ranges, properties, bidi groups, mapped code
// points), then the ranges (first, last, value, count, status: 17 bytes), the properties (first, last, flags:
// 9 bytes), the bidi groups (first, last, group: 9 bytes) and the mapped code points (4 bytes each).
static void write_tables(FILE *out) {
    write_u32(out, range_count);
    write_u32(out, joining_count);
    write_u32(out, bidi_count);
    write_u32(out, mapped_count);
    for (uint32_t i = 0; i < range_count; i++) {
        write_u32(out, ranges[i].first);
        write_u32(out, ranges[i].last);
        write_u32(out, (uint32_t)ranges[i].value);
        write_u32(out, ranges[i].count);
        fputc(ranges[i].status, out);
    }
    for (uint32_t i = 0; i < joining_count; i++) {
        write_u32(out, properties[i].first);
        write_u32(out, properties[i].last);
        fputc(properties[i].flags, out);
    }
    for (uint32_t i = 0; i < bidi_count; i++) {
        write_u32(out, bidis[i].first);
        write_u32(out, bidis[i].last);
        fputc(bidis[i].group, out);
    }
    for (uint32_t i = 0; i < mapped_count; i++)
        write_u32(out, mapped[i]);
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: web-host-tables MAP OUT\n");
        return 2;
    }
    FILE *input = fopen(argv[1], "r");
    if (!input) {
        perror(argv[1]);
        return 1;
    }
    static char line[4096];
    while (fgets(line, sizeof line, input))
        if (line[0] == 'M')
            read_line(line);
        else if (line[0] == 'K')
            add_property((uint32_t)strtoul(line + 2, nullptr, 16),
                         (uint8_t)strtoul(strchr(line + 2, ' ') + 1, nullptr, 10));
        else if (line[0] == 'B')
            add_bidi((uint32_t)strtoul(line + 2, nullptr, 16),
                     (uint8_t)strtoul(strchr(line + 2, ' ') + 1, nullptr, 10));
    fclose(input);

    FILE *out = fopen(argv[2], "wb");
    if (!out) {
        perror(argv[2]);
        return 1;
    }
    write_tables(out);
    if (fclose(out) != 0) {
        perror(argv[2]);
        return 1;
    }
    return 0;
}
