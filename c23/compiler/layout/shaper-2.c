// layout/api/src/shaper.rs
#include "layout.h"

static const uint32_t FONT_INSTANCE_CUSTOM_STACK_BASE = 4294705152u;
static const uint32_t FONT_INSTANCE_CUSTOM_STACK_END = 4294836224u;
static const uint32_t FONT_INSTANCE_GENERIC_BASE = 4294967040u;

static struct u8_bool_pair_option font_instance_generic_spec(struct font_instance self);
static struct u16_bool_pair_option font_instance_custom_stack_spec(struct font_instance self);
static uint64_t shaper_hash_paragraph_str(uint64_t seed, struct slice text);

// shaper.rs:24-26
struct font_instance font_instance_default(void) {
    return shaper_font_id(0);
}

// shaper.rs:54-61
// Extract `(family, italic)` if this `FontId` is a portable generic request.
static struct u8_bool_pair_option font_instance_generic_spec(struct font_instance self) {
    if (self.first < FONT_INSTANCE_GENERIC_BASE)
        return (struct u8_bool_pair_option){};
    uint32_t bits = self.first - FONT_INSTANCE_GENERIC_BASE;
    return (struct u8_bool_pair_option){true, {(uint8_t)(bits & 0x07), (bits & 0x08) != 0}};
}

// shaper.rs:64-73
// Extract `(stack_index, italic)` if this `FontId` is a custom plan font-stack request.
static struct u16_bool_pair_option font_instance_custom_stack_spec(struct font_instance self) {
    if (self.first < FONT_INSTANCE_CUSTOM_STACK_BASE || self.first >= FONT_INSTANCE_CUSTOM_STACK_END)
        return (struct u16_bool_pair_option){};
    uint32_t bits = self.first - FONT_INSTANCE_CUSTOM_STACK_BASE;
    return (struct u16_bool_pair_option){true, {(uint16_t)(bits & 0xFFFF), (bits & 0x10000) != 0}};
}

// shaper.rs:110-115
struct shape_paragraph shape_paragraph_with_capacity(size_t capacity) {
    (void)capacity;
    return (struct shape_paragraph){BOX((struct paragraph_bytes){})};
}

// shaper.rs:116-120
void shape_paragraph_push(struct shape_paragraph *self, uint32_t ch) {
    OWN(&self->value, paragraph_bytes_clone(self->value));
    struct paragraph_bytes *bytes = self->value;
    struct builder text = {};
    put(&text, bytes->text);
    put_code_point(&text, ch);
    bytes->text = built(&text);
    bytes->hash = bytes->hash * UINT64_C(0x100000001b3) ^ ch;
}

// shaper.rs:122-126
void shape_paragraph_push_str(struct shape_paragraph *self, struct slice text) {
    OWN(&self->value, paragraph_bytes_clone(self->value));
    struct paragraph_bytes *bytes = self->value;
    struct builder joined = {};
    put(&joined, bytes->text);
    put(&joined, text);
    bytes->text = built(&joined);
    bytes->hash = shaper_hash_paragraph_str(bytes->hash, text);
}

// shaper.rs:128-130
bool shape_paragraph_ptr_eq(const struct shape_paragraph *self, const struct shape_paragraph *other) {
    return self->value == other->value;
}

// shaper.rs:132-134
uint64_t shape_paragraph_hash(const struct shape_paragraph *self) {
    return self->value->hash;
}

// shaper.rs:140-142
struct shape_paragraph shape_paragraph_default(void) {
    return shape_paragraph_with_capacity(0);
}

// shaper.rs:145-153
static uint64_t shaper_hash_paragraph_str(uint64_t seed, struct slice text) {
    // An ASCII byte is its own code point, so folding code points gives the byte fold of the ASCII branch too.
    uint64_t hash = seed;
    for (uint32_t i = 0; i < text.length;)
        hash = hash * UINT64_C(0x100000001b3) ^ next_code_point(text, &i);
    return hash;
}

// shaper.rs:155-163
// Both `From<&str>` and `From<String>`: a slice is already the text, so the two are one function.
struct shape_paragraph shape_paragraph_from_slice(struct slice text) {
    uint64_t hash = shaper_hash_paragraph_str(0, text);
    return (struct shape_paragraph){BOX((struct paragraph_bytes){text, hash})};
}

// core::str::slice_error_fail, for a range that the asserts let through: it starts after it ends, or it
// cuts a character. A text of more than 256 bytes is shown cut at a character boundary, followed by `[...]`.
[[noreturn]] static void shaper_slice_fail(struct slice text, size_t begin, size_t end) {
    uint32_t shown = text.length < 256 ? text.length : 256;
    while (!slice_is_boundary(text, shown))
        shown--;
    struct slice trunc = slice_to(text, shown);
    struct slice ellipsis = shown < text.length ? TEXT("[...]") : TEXT("");
    if (begin > end)
        panic(format("begin <= end ({} <= {}) when slicing `{}`{}", begin, end, trunc, ellipsis));
    uint32_t index = slice_is_boundary(text, begin) ? end : begin;
    uint32_t char_start = index;
    while (!slice_is_boundary(text, char_start))
        char_start--;
    uint32_t char_end = char_start;
    uint32_t code = next_code_point(text, &char_end);
    struct builder quoted = {};
    put_byte(&quoted, '\'');
    put_code_point(&quoted, code);
    put_byte(&quoted, '\'');
    panic(format("byte index {} is not a char boundary; it is inside {} (bytes {}..{}) of `{}`{}", index,
                 built(&quoted), char_start, char_end, trunc, ellipsis));
}

// shaper.rs:417-451
struct shaped_run deterministic_shaper_shape(struct deterministic_shaper *self,
                                             const struct shape_request *req) {
    if (!(req->context.start <= req->target.start && req->target.end <= req->context.end
          && req->context.end <= req->paragraph.length))
        panic(TEXT("assertion failed: req.context.start <= req.target.start && req.target.end <= "
                   "req.context.end && req.context.end <= req.paragraph.len()"));
    if (req->target.start > req->target.end || !slice_is_boundary(req->paragraph, req->target.start)
        || !slice_is_boundary(req->paragraph, req->target.end))
        shaper_slice_fail(req->paragraph, req->target.start, req->target.end);
    struct slice slice = slice_range(req->paragraph, req->target.start, req->target.end);
    struct glyph_list glyphs = {};
    for (uint32_t i = 0; i < slice.length;) {
        uint32_t at = i;
        uint32_t ch = next_code_point(slice, &i);
        PUSH(&glyphs, ((struct glyph){.id = ch,
                                      .advance = self->em,
                                      .x_offset = 0.f,
                                      .y_offset = 0.f,
                                      .cluster = (uint32_t)(req->target.start + at)}));
    }
    if (req->level.value % 2 == 1)
        REVERSE(&glyphs);
    struct bool_list_option safe = {true, {}};
    for (uint32_t i = 0; i < glyphs.count; i++)
        PUSH(&safe.value, false);
    return (struct shaped_run){
        .font = req->font,
        .glyphs = glyphs,
        .unsafe_to_break = bool_list_option_clone(safe),
        .unsafe_to_concat = safe,
    };
}

// shaper.rs:452-462
struct font_metrics deterministic_shaper_metrics(struct deterministic_shaper *self,
                                                 struct font_instance arg1) {
    (void)arg1;
    return (struct font_metrics){
        .ascent = 0.8f * self->em,
        .descent = 0.2f * self->em,
        .line_gap = 0.f,
        .x_height = 0.8f * self->em,
        .alphabetic_baseline = 0.f,
        .ideographic_baseline = -0.2f * self->em,
        .hanging_baseline = 0.8f * self->em,
    };
}
