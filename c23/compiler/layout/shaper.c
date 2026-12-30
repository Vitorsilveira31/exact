// layout/api/src/shaper.rs
#include "layout.h"

static const uint32_t FONT_INSTANCE_CUSTOM_STACK_BASE = 4294705152u;
static const uint32_t FONT_INSTANCE_GENERIC_BASE = 4294967040u;

static int compare_size(size_t a, size_t b) {
    return (a > b) - (a < b);
}
static int compare_u32(uint32_t a, uint32_t b) {
    return (a > b) - (a < b);
}
static int compare_u64(uint64_t a, uint64_t b) {
    return (a > b) - (a < b);
}

// Whether `text.get(range)` finds a part: both ends inside the text and on character boundaries.
static bool text_range_valid(struct slice text, struct size_range range) {
    return range.start <= range.end && range.end <= text.length
           && slice_is_boundary(text, (uint32_t)range.start) && slice_is_boundary(text, (uint32_t)range.end);
}

// shaper.rs:20-22
struct font_instance shaper_font_id(uint32_t index) {
    return (struct font_instance){index, float_bits(16.0f)};
}

// shaper.rs:42-45
struct font_instance font_instance_generic(uint8_t family, bool italic) {
    uint32_t bits = ((uint32_t)family & 0x07) | (italic ? 0x08 : 0);
    return shaper_font_id(FONT_INSTANCE_GENERIC_BASE | bits);
}

// shaper.rs:48-51
struct font_instance font_instance_custom_stack(uint16_t stack, bool italic) {
    uint32_t bits = (uint32_t)stack | (italic ? 0x10000 : 0);
    return shaper_font_id(FONT_INSTANCE_CUSTOM_STACK_BASE | bits);
}

// shaper.rs:75-77
struct font_instance font_instance_at_size(struct font_instance self, float px) {
    return (struct font_instance){self.first, float_bits(px)};
}

// shaper.rs:78-80
float font_instance_size(struct font_instance self) {
    return bits_float(self.second);
}

// shaper.rs:135-137
struct slice shape_paragraph_as_str(const struct shape_paragraph *self) {
    return self->value->text;
}

// shaper.rs:177-179
struct slice shape_paragraph_deref(const struct shape_paragraph *self) {
    return shape_paragraph_as_str(self);
}

// shaper.rs:182-185
bool shape_paragraph_equal(const struct shape_paragraph *self, const struct shape_paragraph *other) {
    return self->value == other->value
           || (self->value->hash == other->value->hash
               && slice_equal(shape_paragraph_as_str(self), shape_paragraph_as_str(other)));
}

// shaper.rs:188-190
bool shape_paragraph_equal_slice(const struct shape_paragraph *self, struct slice other) {
    return slice_equal(shape_paragraph_as_str(self), other);
}

// shaper.rs:255-277
int shape_input_compare(const struct shape_input *self, const struct shape_input *other) {
    int order = compare_size(self->target.start, other->target.start);
    if (!order)
        order = compare_size(self->target.end, other->target.end);
    if (!order)
        order = compare_size(self->context.start, other->context.start);
    if (!order)
        order = compare_size(self->context.end, other->context.end);
    if (!order)
        order = compare_u32(self->font.first, other->font.first);
    if (!order)
        order = compare_u32(self->font.second, other->font.second);
    if (!order)
        order = compare_u32(self->features.value, other->features.value);
    if (!order)
        order = compare_u32(self->level.value, other->level.value);
    if (!order)
        order = compare_u32(self->script.value, other->script.value);
    if (!order)
        order = compare_u32(self->lang.value, other->lang.value);
    if (!order)
        order = compare_u64(self->metric_revision, other->metric_revision);
    if (order)
        return order;
    const struct paragraph_bytes *a = self->paragraph.value;
    const struct paragraph_bytes *b = other->paragraph.value;
    if (a == b)
        return 0;
    order = compare_u64(a->hash, b->hash);
    if (!order)
        order = slice_compare(a->text, b->text);
    return order;
}

// shaper.rs:285-297
struct shape_request shape_input_request(const struct shape_input *self) {
    return (struct shape_request){
        .paragraph = shape_paragraph_as_str(&self->paragraph),
        .shared = &self->paragraph,
        .target = self->target,
        .context = self->context,
        .font = self->font,
        .features = self->features,
        .level = self->level,
        .script = self->script,
        .lang = self->lang,
    };
}

// shaper.rs:300-308
bool shape_request_is_valid(const struct shape_request *self) {
    float size = font_instance_size(self->font);
    return isfinite(size) && size >= 0.0f && self->target.end <= UINT32_MAX
           && self->context.start <= self->target.start && self->target.end <= self->context.end
           && text_range_valid(self->paragraph, self->context)
           && text_range_valid(self->paragraph, self->target);
}

// shaper.rs:310-318
bool shape_request_accepts(const struct shape_request *self, const struct shaped_run *run) {
    if (!shape_request_accepts_font(self, run))
        return false;
    struct u32_option previous = {};
    EACH (glyph, run->glyphs) {
        if (!shape_request_accepts_glyph(self, *glyph, previous))
            return false;
        previous = (struct u32_option){true, glyph->cluster};
    }
    return true;
}

// shaper.rs:320-323
bool shape_request_accepts_font(const struct shape_request *self, const struct shaped_run *run) {
    // A substituted face is shaped at the requested size.
    return shape_request_is_valid(self) && run->font.second == self->font.second;
}

// shaper.rs:325-339
bool shape_request_accepts_glyph(const struct shape_request *self, struct glyph glyph,
                                 struct u32_option previous) {
    uint32_t cluster = glyph.cluster;
    bool in_order = !previous.some
                    || ((self->level.value & 1) == 1 ? cluster <= previous.value : cluster >= previous.value);
    return in_order && cluster >= self->target.start && cluster < self->target.end
           && slice_is_boundary(self->paragraph, cluster) && isfinite(glyph.advance)
           && isfinite(glyph.x_offset) && isfinite(glyph.y_offset);
}
