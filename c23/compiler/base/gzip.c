// A gzip file of one member, as flate2's `GzBuilder::new().mtime(0).operating_system(255)` writes it at a level:
// no name, no comment, time 0, system 255. The extra flags are 2 at level 9 and above, 4 at level 1 and below
// (RFC 1952 §2.3.1).
#include "command.h"
#include "base.h"

static void push_le32(struct u8_list *out, uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8)
        PUSH(out, (uint8_t)(value >> shift));
}

struct u8_list deflate_gzip(struct slice bytes, uint8_t level) {
    struct u8_list out = {};
    PUSH(&out, 0x1f);
    PUSH(&out, 0x8b);
    PUSH(&out, 8);
    PUSH(&out, 0);
    push_le32(&out, 0);
    PUSH(&out, level >= 9 ? 2 : level <= 1 ? 4 : 0);
    PUSH(&out, 255);
    struct u8_list body = deflate_raw(bytes, level);
    EXTEND(&out, body);
    push_le32(&out, crc32(0, bytes));
    push_le32(&out, bytes.length);
    return out;
}
