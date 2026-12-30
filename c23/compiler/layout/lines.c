// layout/api/src/lines.rs
#include "layout.h"

// lines.rs:66-75
struct u32_x6 line_glyph_words(const struct line_glyph *self) {
    return (struct u32_x6){{self->glyph.id, self->glyph.cluster, self->face, float_bits(self->glyph.advance),
                            float_bits(self->glyph.x_offset), float_bits(self->glyph.y_offset)}};
}

// lines.rs:78-82
bool line_glyph_equal(const struct line_glyph *self, const struct line_glyph *other) {
    struct u32_x6 words = line_glyph_words(self), other_words = line_glyph_words(other);
    for (uint32_t i = 0; i < 6; i++)
        if (words.at[i] != other_words.at[i])
            return false;
    return size_range_equal(self->source, other->source)
           && layout_point_equal(self->position, other->position);
}

// lines.rs:486-490
void inline_cache_slot_evict_node(struct inline_cache_slot *self, struct node_key node,
                                  const struct fragment_arena *arena) {
    struct inline_cache_table *table = self->value;
    if (table)
        table->evict_node(table->self, node, arena);
}

// lines.rs:492-496
void inline_cache_slot_close(struct inline_cache_slot *self, const struct fragment_arena *arena) {
    struct inline_cache_table *table = TAKE(&self->value);
    if (table)
        table->close(table->self, arena);
}
