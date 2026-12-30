// engine/core/src/style_ir/presentation.rs
#include "../core.h"

// presentation.rs:17-19
bool text_presentation_font(struct text_presentation self) {
    return (self.presence & 1) != 0;
}

// presentation.rs:20-22
bool text_presentation_colour(struct text_presentation self) {
    return (self.presence & 2) != 0;
}

// presentation.rs:23-31
struct u32_x2 text_presentation_ink(struct text_presentation self, uint32_t light, uint32_t dark) {
    if (text_presentation_role_ink(self))
        return (struct u32_x2){};
    if (text_presentation_paired_ink(self))
        return (struct u32_x2){{light, dark}};
    return (struct u32_x2){{light, light}};
}

// presentation.rs:32-34
bool text_presentation_role_ink(struct text_presentation self) {
    return (self.presence & 16) != 0;
}

// presentation.rs:35-37
bool text_presentation_paired_ink(struct text_presentation self) {
    return (self.presence & 32) != 0;
}

// presentation.rs:39-42
// The same text in a light and dark colour that a host found for its role.
struct text_presentation text_presentation_with_pair(struct text_presentation self) {
    self.presence = (uint8_t)((self.presence & ~16) | 32);
    return self;
}

// presentation.rs:43-45
uint8_t text_presentation_ink_flags(struct text_presentation self) {
    return (uint8_t)((self.presence & (16 | 32)) >> 1);
}

// presentation.rs:46-48
bool text_presentation_directed(struct text_presentation self) {
    return (self.presence & 4) != 0;
}

// presentation.rs:49-51
bool text_presentation_own_weight(struct text_presentation self) {
    return (self.presence & 8) != 0;
}

// presentation.rs:52-58
// Ownership can change without changing the inherited alignment value.
// This bit stays local to layout. The wire uses bit 7 for the font face.
// The bit is set because the build has `exact_native` on and `exact_core_product` off.
static const uint8_t TEXT_PRESENTATION_OWN_ALIGNMENT = 1 << 7;

// presentation.rs:59-61
bool text_presentation_own_alignment(struct text_presentation self) {
    return (self.presence & TEXT_PRESENTATION_OWN_ALIGNMENT) != 0;
}

// presentation.rs:62-64
bool text_presentation_aligned(struct text_presentation self) {
    return (self.presence & 64) != 0;
}

// The bit of a property in a set of properties: property `n` is bit `n - 1`.
static uint64_t prop_bit(struct style_prop_id p) {
    return UINT64_C(1) << (p.value - 1);
}

// A property that a native control supplies for itself: the author wrote no value for it.
static bool prop_stopped(bool control, uint64_t written, struct style_prop_id p) {
    return control && (written & prop_bit(p)) == 0;
}

static bool prop_unauthored(bool control, uint64_t implied, uint64_t written, struct style_prop_id p,
                            bool bounded) {
    return (implied & prop_bit(p)) != 0 || (bounded && prop_stopped(control, written, p));
}

// presentation.rs:68-147
// The nearest declaration decides each text property, even when implied.
// At a native control, inheritance stops for colour, size, weight,
// alignment, leading and face so the platform supplies omitted values.
void text_presentation_author(struct text_presentation *self, uint64_t implied, uint64_t written,
                              enum layout_kind kind, uint8_t appearance, bool at_body, uint16_t *inherits) {
    // The keyword of `appearance: none`.
    const uint8_t PLAIN = 2;
    bool control = kind == LAYOUT_KIND_BUTTON
                   || ((kind == LAYOUT_KIND_FIELD || kind == LAYOUT_KIND_TEXT_AREA) && appearance != PLAIN);
    // A label paints the resolved colour, including a grouped header's
    // default. Only a native control needs to supply its own ink.
    if (prop_stopped(control, written, STYLE_PROP_ID_COLOR)) {
        self->presence &= (uint8_t)~(2 | 16 | 32);
        *inherits &= (uint16_t)~INHERITS_COLOR;
    }
    // A host draws a text without a size row at its body size. Any other
    // implied size is sent, or the text would wrap at another size than
    // the one it is measured at.
    if (prop_stopped(control, written, STYLE_PROP_ID_FONT_SIZE)
        || (at_body && (implied & prop_bit(STYLE_PROP_ID_FONT_SIZE)) != 0))
        self->presence &= (uint8_t)~1;
    if (prop_unauthored(control, implied, written, STYLE_PROP_ID_WEIGHT, true))
        self->weight = 0;
    if (prop_stopped(control, written, STYLE_PROP_ID_WEIGHT)) {
        self->start.weight = 0;
        self->start.weight_said = false;
        *inherits &= (uint16_t)~32;
    }
    if ((written & prop_bit(STYLE_PROP_ID_WEIGHT)) == 0)
        self->presence &= (uint8_t)~8;
    uint64_t align = prop_bit(STYLE_PROP_ID_TEXT_ALIGN);
    self->presence = (uint8_t)((self->presence & ~TEXT_PRESENTATION_OWN_ALIGNMENT)
                               | ((written & align) != 0 ? TEXT_PRESENTATION_OWN_ALIGNMENT : 0));
    // A painted button keeps its implied centre even when href makes it a link.
    bool button = kind == LAYOUT_KIND_BUTTON_BOX || (kind == LAYOUT_KIND_LINK && self->alignment == 2);
    if ((written & align) != 0 || (button && (implied & align) != 0))
        self->presence |= 64;
    else if (prop_unauthored(control, implied, written, STYLE_PROP_ID_TEXT_ALIGN, true))
        self->presence &= (uint8_t)~64;
    if (prop_stopped(control, written, STYLE_PROP_ID_TEXT_ALIGN)) {
        self->alignment = 0;
        *inherits &= (uint16_t)~16;
    }
    if (prop_stopped(control, written, STYLE_PROP_ID_LINE_HEIGHT)) {
        self->start.leading = 0;
        self->start.leading_kind = LEADING_KIND_FALLBACK;
        *inherits &= (uint16_t)~64;
    }
    if (prop_stopped(control, written, STYLE_PROP_ID_FONT_STYLE)) {
        self->face.slant = 0;
        *inherits &= (uint16_t)~(1 << 7);
    }
    if (prop_stopped(control, written, STYLE_PROP_ID_FONT_VARIANT_NUMERIC)) {
        self->face.numeric = 0;
        *inherits &= (uint16_t)~(1 << 8);
    }
    if (prop_stopped(control, written, STYLE_PROP_ID_FONT_FAMILY)) {
        self->face.family = 0;
        *inherits &= (uint16_t)~(1 << 9);
    }
    if (prop_unauthored(control, implied, written, STYLE_PROP_ID_DIRECTION, false))
        self->presence &= (uint8_t)~4;
}

// presentation.rs:148-150
float text_presentation_size(struct text_presentation self, int32_t fixed) {
    return range_points(fixed, self.precise_size);
}

// presentation.rs:153-157
// This text drawn at another size, which the row then states in layout units.
struct text_presentation text_presentation_resized(struct text_presentation self) {
    self.presence |= 1;
    self.precise_size = 0;
    return self;
}

// presentation.rs:158-168
uint16_t text_presentation_scene_weight(struct text_presentation self, bool heading) {
    if (heading)
        return 0;
    if (self.weight != 0)
        return self.weight;
    if (self.start.weight != 0 && self.start.weight != 400)
        return self.start.weight;
    return 0;
}

// presentation.rs:170-181
// Resolve the scene's alignment against the text direction.
uint32_t text_presentation_alignment(struct text_presentation self, enum value_direction direction) {
    if (!text_presentation_aligned(self) && !text_presentation_directed(self))
        return 0;
    bool ltr = direction == VALUE_DIRECTION_LTR;
    if ((self.alignment == 0 || self.alignment == 5) && text_presentation_directed(self))
        return ltr ? 1 : 3;
    if (self.alignment == 6)
        return ltr ? 3 : 1;
    return self.alignment;
}

// presentation.rs:182-187
uint8_t text_presentation_flags(struct text_presentation self) {
    bool started = !font_start_equal(self.start, (struct font_start){});
    bool faced = !text_face_equal(self.face, (struct text_face){}) || text_presentation_ink_flags(self) != 0;
    return (uint8_t)((self.presence & ~(16 | 32 | TEXT_PRESENTATION_OWN_ALIGNMENT)) | ((uint8_t)started << 4)
                     | ((uint8_t)(self.precise_size != 0) << 5) | ((uint8_t)faced << 7));
}
