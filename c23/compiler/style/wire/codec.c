// kernel/style/src/wire/codec.rs
#include "../style.h"

// Append the low `width` bytes of `v`, least significant first (`to_le_bytes`).
static void codec_put_le(struct codec_writer *self, uint64_t v, uint32_t width) {
    for (uint32_t i = 0; i < width; i++)
        PUSH(&self->buf, (uint8_t)(v >> (8 * i)));
}

// codec.rs:49-51
struct codec_reader codec_reader_new(struct u8_list bytes) {
    return (struct codec_reader){.bytes = bytes, .pos = 0};
}

// codec.rs:429-431
struct codec_writer codec_writer_new(void) {
    return (struct codec_writer){};
}

// codec.rs:434-436
size_t codec_writer_len(const struct codec_writer *self) {
    return self->buf.count;
}

// codec.rs:444-446
struct u8_list codec_writer_as_slice(const struct codec_writer *self) {
    return self->buf;
}

// codec.rs:449-451
void codec_writer_clear(struct codec_writer *self) {
    self->buf.count = 0;
}

// codec.rs:459-461
void codec_writer_bytes(struct codec_writer *self, struct u8_list b) {
    EXTEND(&self->buf, b);
}

// codec.rs:470-472
void codec_writer_u8(struct codec_writer *self, uint8_t v) {
    PUSH(&self->buf, v);
}

// codec.rs:475-477
void codec_writer_u16(struct codec_writer *self, uint16_t v) {
    codec_put_le(self, v, 2);
}

// codec.rs:480-482
void codec_writer_u32(struct codec_writer *self, uint32_t v) {
    codec_put_le(self, v, 4);
}

// codec.rs:485-487
void codec_writer_u64(struct codec_writer *self, uint64_t v) {
    codec_put_le(self, v, 8);
}

// codec.rs:510-512
void codec_writer_f64(struct codec_writer *self, double v) {
    uint64_t bits;
    memcpy(&bits, &v, sizeof bits);
    codec_writer_u64(self, bits);
}

// codec.rs:515-518
void codec_writer_string(struct codec_writer *self, struct slice s) {
    codec_writer_u32(self, (uint32_t)s.length);
    codec_writer_bytes(self, (struct u8_list){(uint8_t *)s.at, s.length, 0});
}
