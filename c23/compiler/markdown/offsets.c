// markdown/src/offsets.rs
#include "markdown.h"

// offsets.rs:12-32
struct offsets offsets_new(struct slice source) {
    size_t bytes = source.length;
    bool ascii = true;
    for (uint32_t i = 0; i < source.length && ascii; i++)
        ascii = (unsigned char)source.at[i] < 0x80;
    if (ascii)
        return (struct offsets){.table = {}, .bytes = bytes};
    // Every byte of a character carries the character's own offset, so a
    // search for a code unit lands on a character boundary.
    struct u32_list table = {};
    uint32_t units = 0;
    for (uint32_t at = 0; at < source.length;) {
        uint32_t start = at;
        uint32_t c = next_code_point(source, &at);
        for (uint32_t k = start; k < at; k++)
            PUSH(&table, units);
        units += c >= 0x10000 ? 2 : 1;
    }
    PUSH(&table, units);
    return (struct offsets){.table = {true, table}, .bytes = bytes};
}

// offsets.rs:34-40
uint32_t offsets_to16(const struct offsets *self, size_t byte) {
    size_t at = byte < self->bytes ? byte : self->bytes;
    if (!self->table.some)
        return (uint32_t)at;
    return self->table.value.at[at];
}

// offsets.rs:49-51
struct range offsets_range16(const struct offsets *self, struct size_range bytes) {
    return range_new(offsets_to16(self, bytes.start), offsets_to16(self, bytes.end));
}
