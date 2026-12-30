// exact-scene/out/exgl.rs
#include "../scene.h"

// Little-endian, as `to_le_bytes`, in `width` bytes.
static void exgl_put_le(struct u8_list *out, uint64_t value, uint32_t width) {
    for (uint32_t i = 0; i < width; i++)
        PUSH(out, (uint8_t)(value >> (8 * i)));
}

// exgl.rs:56-104
struct u8_list exgl_encode_v3(const struct exgl_document *doc) {
    struct u8_list out = {};
    EXTEND(&out, EXGL_MAGIC);
    exgl_put_le(&out, MAX_VERSION, 2);
    exgl_put_le(&out, doc->rtl ? FLAG_RTL : 0, 2);
    exgl_put_le(&out, doc->lines.count, 4);
    exgl_put_le(&out, doc->source_text.length, 4);
    for (uint32_t i = 0; i < doc->source_text.length; i++)
        PUSH(&out, (uint8_t)doc->source_text.at[i]);
    EACH (line, doc->lines) {
        exgl_put_le(&out, float_bits(line->origin_x), 4);
        exgl_put_le(&out, float_bits(line->origin_y), 4);
        exgl_put_le(&out, float_bits(line->baseline), 4);
        exgl_put_le(&out, float_bits(line->used), 4);
        exgl_put_le(&out, float_bits(line->height), 4);
        exgl_put_le(&out, line->runs.count, 4);
        EACH (run, line->runs) {
            exgl_put_le(&out, run->face_index, 4);
            exgl_put_le(&out, run->size_bits, 4);
            exgl_put_le(&out, run->color_rgba, 4);
            PUSH(&out, run->decorations);
            exgl_put_le(&out, run->glyphs.count, 4);
            EACH (glyph, run->glyphs) {
                exgl_put_le(&out, glyph->gid, 2);
                exgl_put_le(&out, float_bits(glyph->x), 4);
                exgl_put_le(&out, float_bits(glyph->y), 4);
                exgl_put_le(&out, float_bits(glyph->advance), 4);
                exgl_put_le(&out, glyph->source_start, 4);
                exgl_put_le(&out, glyph->source_end, 4);
            }
        }
    }
    return out;
}
