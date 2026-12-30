// engine/core/src/style_ir/modes.rs
#include "../core.h"

// modes.rs:26-36
struct modes modes_new(uint8_t window, uint32_t bits, struct value_style_value_list inks) {
    return (struct modes){.window = window, .bits = bits, .inks = inks};
}

// modes.rs:39-42
struct value_style_value_option modes_ink(const struct modes *self, uint16_t token, uint8_t mode) {
    if (!token)
        return (struct value_style_value_option){};
    size_t at = ((size_t)(token - 1) << self->bits) + mode;
    if (at >= self->inks.count)
        return (struct value_style_value_option){};
    return (struct value_style_value_option){true, self->inks.at[at]};
}

// modes.rs:46-50
uint8_t modes_own_dialled(const struct modes *self, uint16_t token) {
    if (!token || (size_t)(token - 1) >= self->dialled.count)
        return 0;
    return self->dialled.at[token - 1];
}

// modes.rs:53-55
// The pin is a keyword whose low byte is the mode and high byte the mask, as `from_le_bytes` lays it out.
struct value_style_value modes_own_pin(uint8_t mask, uint8_t mode) {
    uint16_t keyword = (uint16_t)((mode & mask) | (mask << 8));
    return (struct value_style_value){.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = keyword};
}

// modes.rs:58-78
bool modes_resolve(const struct modes *self, struct computed_style *style,
                   const struct computed_style *parent, struct core_fault *error) {
    style->mode = parent ? parent->mode : self->window;
    struct value_style_value_option pin = computed_style_extension(style, STYLE_PROP_ID_MODE);
    if (pin.some && pin.value.kind == VALUE_STYLE_VALUE_KEYWORD) {
        uint8_t mode = (uint8_t)(pin.value.keyword & 0xff), mask = (uint8_t)(pin.value.keyword >> 8);
        style->mode = (uint8_t)((style->mode & ~mask) | mode);
    }
    uint16_t token = style->ink;
    if (token != 0) {
        struct value_style_value_option value = modes_ink(self, token, style->mode);
        if (!value.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
            return false;
        }
        uint16_t inherits = style->inherits;
        uint8_t own = style->text.presence & 2;
        if (!computed_style_apply(style, STYLE_PROP_ID_COLOR, value.value, 0.0f, error))
            return false;
        style->ink = token;
        style->inherits = inherits;
        style->text.presence = (uint8_t)((style->text.presence & ~2) | own);
    }
    return true;
}

// modes.rs:82-85
uint16_t computed_style_mode_changes(const struct computed_style *self, const struct computed_style *other) {
    return (uint16_t)((self->mode != other->mode ? INHERITS_MODE : 0)
                      | (self->ink != other->ink ? INHERITS_COLOR : 0));
}
