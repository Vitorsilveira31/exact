// engine/core/src/style_ir.rs
#include "core.h"

// The keyword of a property, or zero when it is unset or is not a keyword.
static uint8_t computed_keyword(const struct computed_style *self, struct style_prop_id id) {
    struct value_style_value_option value = computed_style_extension(self, id);
    return value.some && value.value.kind == VALUE_STYLE_VALUE_KEYWORD ? (uint8_t)value.value.keyword : 0;
}

// The sorted token list; an absent one is empty.
static struct u16_value_style_value_option_pair_list computed_tokens(const struct computed_style *self) {
    return self->tokens.value ? *self->tokens.value : (struct u16_value_style_value_option_pair_list){};
}

// The entries before id 0x8000, which the list keeps first.
static uint32_t computed_custom_count(struct u16_value_style_value_option_pair_list tokens) {
    uint16_t extension = 0x8000;
    return sorted_place(tokens.at, tokens.count, sizeof *tokens.at, &extension, u16_order);
}

static uint16_t inherit_bit(bool changed, unsigned bit) {
    return (uint16_t)(changed << bit);
}

// Authored `Some(false)`.
static bool is_off(struct bool_option value) {
    return value.some && !value.value;
}

static struct f32_x2_option ratio_floats(struct u32_x2 bits) {
    return (struct f32_x2_option){true, {{bits_float(bits.at[0]), bits_float(bits.at[1])}}};
}

// The properties that the extension list stores as they are written.
static bool extension_only(struct style_prop_id p) {
    return p.value == STYLE_PROP_ID_GRID_COLUMNS.value || p.value == STYLE_PROP_ID_JUSTIFY_ITEMS.value
           || p.value == STYLE_PROP_ID_GRID_COLUMN.value || p.value == STYLE_PROP_ID_GRID_ROW.value
           || p.value == STYLE_PROP_ID_LETTER_SPACING.value || p.value == STYLE_PROP_ID_LINE_CLAMP.value
           || p.value == STYLE_PROP_ID_WHITE_SPACE.value || p.value == STYLE_PROP_ID_TEXT_OVERFLOW.value
           || p.value == STYLE_PROP_ID_TEXT_DECORATION.value || p.value == STYLE_PROP_ID_POINTER_EVENTS.value
           || p.value == STYLE_PROP_ID_SCROLLBAR_WIDTH.value
           || p.value == STYLE_PROP_ID_OVERSCROLL_BEHAVIOR_Y.value
           || p.value == STYLE_PROP_ID_SCROLL_SNAP_TYPE.value || p.value == STYLE_PROP_ID_SAFE_AREA.value
           || p.value == STYLE_PROP_ID_SCROLL_SNAP_STOP.value
           || p.value == STYLE_PROP_ID_SCROLL_SNAP_ALIGN.value || p.value == STYLE_PROP_ID_ASPECT_RATIO.value
           || p.value == STYLE_PROP_ID_OVERFLOW_WRAP.value || p.value == STYLE_PROP_ID_HYPHENS.value
           || p.value == STYLE_PROP_ID_TEXT_WRAP_STYLE.value || p.value == STYLE_PROP_ID_WRITING_MODE.value
           || p.value == STYLE_PROP_ID_TEXT_BOX_TRIM.value || p.value == STYLE_PROP_ID_TEXT_BOX_EDGE.value
           || p.value == STYLE_PROP_ID_FIXED_CONTAINER.value || p.value == STYLE_PROP_ID_FIELD_SIZING.value
           || p.value == STYLE_PROP_ID_TEXT_TRANSFORM.value || p.value == STYLE_PROP_ID_LANGUAGE.value;
}

// style_ir.rs:1018-1020
bool computed_style_has_custom_tokens(const struct computed_style *self) {
    struct u16_value_style_value_option_pair_list tokens = computed_tokens(self);
    return tokens.count && tokens.at[0].first < 0x8000;
}

// style_ir.rs:1022-1024
struct u16_value_style_value_option_pair_list computed_style_custom_tokens(
    const struct computed_style *self) {
    struct u16_value_style_value_option_pair_list tokens = computed_tokens(self);
    return SUBLIST(tokens, 0, computed_custom_count(tokens));
}

// style_ir.rs:1027-1033
struct i32_x4 computed_style_scroll_margins(const struct computed_style *self) {
    struct i32_x4 margins = {};
    for (uint32_t i = 0; i < 4; i++) {
        struct value_style_value_option value =
            computed_style_extension(self, STYLE_PROP_ID_SCROLL_MARGIN.at[i]);
        struct i32_option length = {};
        struct core_fault fault = {};
        if (value.some && value_style_value_length(value.value, 0, &length, &fault) && length.some)
            margins.at[i] = length.value;
    }
    return margins;
}

// style_ir.rs:1036-1046
uint8_t computed_style_snap(const struct computed_style *self) {
    uint8_t align = computed_keyword(self, STYLE_PROP_ID_SCROLL_SNAP_ALIGN);
    bool stop = align != 0 && computed_keyword(self, STYLE_PROP_ID_SCROLL_SNAP_STOP) == 1;
    return (uint8_t)(computed_keyword(self, STYLE_PROP_ID_SCROLL_SNAP_TYPE) | (stop ? SNAP_STOP_ALWAYS : 0)
                     | (align << 4));
}

// style_ir.rs:1048-1053
bool computed_style_has_intrinsic_bounds(const struct computed_style *self) {
    bool found = false;
    for (uint32_t group = 0; group < 2; group++)
        for (uint32_t axis = 0; axis < 2; axis++)
            if (self->limits.at[group].at[axis].kind == VALUE_STYLE_VALUE_KEYWORD)
                found = true;
    return found;
}

// style_ir.rs:1067-1073
struct bool_f32_x2_option_pair computed_style_aspect_ratio(const struct computed_style *self) {
    struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_ASPECT_RATIO);
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_RATIO)
        return (struct bool_f32_x2_option_pair){false, ratio_floats(value.value.ratio)};
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_AUTO_RATIO)
        return (struct bool_f32_x2_option_pair){true, ratio_floats(value.value.auto_ratio)};
    return (struct bool_f32_x2_option_pair){true, {}};
}

// style_ir.rs:1075-1081
struct value_style_value_option computed_style_extension(const struct computed_style *self,
                                                         struct style_prop_id property) {
    uint16_t key = property.value | 0x8000;
    struct u16_value_style_value_option_pair_list tokens = computed_tokens(self);
    if (!tokens.count || tokens.at[tokens.count - 1].first < key)
        return (struct value_style_value_option){};
    return computed_style_token(self, key);
}

// style_ir.rs:1083-1098
bool computed_style_set_extension(struct computed_style *self, struct style_prop_id property,
                                  struct value_style_value value, struct core_fault *error) {
    uint16_t id = property.value | 0x8000;
    if (!self->tokens.value)
        self->tokens.value = NEW(struct u16_value_style_value_option_pair_list);
    if (is_shared(self->tokens.value)) {
        struct u16_value_style_value_option_pair_list copy = {};
        TRY(inline_copy_slice_u16_value_style_value_option_pair(*self->tokens.value, &copy, error));
        self->tokens.value = BOX(copy);
    }
    struct u16_value_style_value_option_pair_list *tokens = self->tokens.value;
    uint32_t place = sorted_place(tokens->at, tokens->count, sizeof *tokens->at, &id, u16_order);
    if (place < tokens->count && tokens->at[place].first == id)
        tokens->at[place].second = (struct value_style_value_option){true, value};
    else
        INSERT(tokens, place, ((struct u16_value_style_value_option_pair){id, {true, value}}));
    return true;
}

// style_ir.rs:1100-1105
struct value_style_value_option computed_style_token(const struct computed_style *self, uint16_t k) {
    struct u16_value_style_value_option_pair_list tokens = computed_tokens(self);
    uint32_t index = sorted_find(tokens.at, tokens.count, sizeof *tokens.at, &k, u16_order);
    return index == NONE ? (struct value_style_value_option){} : tokens.at[index].second;
}

// style_ir.rs:1111-1158
uint16_t computed_style_inherited_changes(const struct computed_style *self,
                                          const struct computed_style *other) {
    return inherit_bit(
               self->color != other->color || self->dark != other->dark
                   || text_presentation_paired_ink(self->text) != text_presentation_paired_ink(other->text)
                   || text_presentation_role_ink(self->text) != text_presentation_role_ink(other->text)
                   || text_presentation_colour(self->text) != text_presentation_colour(other->text),
               0)
           | inherit_bit(self->font_size != other->font_size
                             || self->text.precise_size != other->text.precise_size
                             || !system_line_equal(self->system_line, other->system_line)
                             || text_presentation_font(self->text) != text_presentation_font(other->text),
                         1)
           | inherit_bit(self->direction != other->direction
                             || text_presentation_directed(self->text)
                                    != text_presentation_directed(other->text),
                         2)
           | inherit_bit(!u16_value_style_value_option_pair_list_equal(computed_style_custom_tokens(self),
                                                                       computed_style_custom_tokens(other)),
                         3)
           | inherit_bit(self->text.alignment != other->text.alignment
                             || text_presentation_aligned(self->text)
                                    != text_presentation_aligned(other->text),
                         4)
           | inherit_bit(self->text.weight != other->text.weight
                             || self->text.start.weight != other->text.start.weight
                             || self->text.start.weight_said != other->text.start.weight_said,
                         5)
           | inherit_bit(self->text.start.leading != other->text.start.leading
                             || self->text.start.leading_kind != other->text.start.leading_kind,
                         6)
           | inherit_bit(self->text.face.slant != other->text.face.slant, 7)
           | inherit_bit(self->text.face.numeric != other->text.face.numeric, 8)
           | inherit_bit(self->text.face.family != other->text.face.family, 9)
           | inherit_bit(computed_style_typography_changes(self, other), 10)
           | inherit_bit(
               is_off(computed_style_interactive(self)) != is_off(computed_style_interactive(other)), 11)
           // Android: INHERITS_IMAGE_HEIGHT when the image height changes. ANDROID_IMAGE_SIZES is false
           // here, so that branch contributes nothing and is left out.
           | (self->inset_hidden != other->inset_hidden ? INHERITS_INSET_VISIBILITY : 0)
           | computed_style_mode_changes(self, other);
}

// style_ir.rs:1160-1216
bool computed_style_apply_box(struct computed_style *self, struct style_prop_id p,
                              struct value_style_value v) {
    struct size_size_pair_option limit = style_prop_id_limit(p);
    if (limit.some) {
        self->limits.at[limit.value.first].at[limit.value.second] = v;
        return true;
    }
    struct size_option side = style_prop_id_padding_side(p);
    if (side.some) {
        self->padding.at[side.value] = v;
        return true;
    }
    side = style_prop_id_margin_side(p);
    if (side.some) {
        self->margin.at[side.value] = v;
        return true;
    }
    side = style_prop_id_border_style_side(p);
    if (side.some && v.kind == VALUE_STYLE_VALUE_KEYWORD) {
        self->border_style.at[side.value] = (uint8_t)v.keyword;
        return true;
    }
    side = style_prop_id_border_width_side(p);
    if (side.some) {
        // Admission and hosts without a pixel grid use one logical unit.
        if (v.kind == VALUE_STYLE_VALUE_FACTOR)
            self->border_width.at[side.value] = v.factor;
        else if (v.kind == VALUE_STYLE_VALUE_HAIRLINE)
            self->border_width.at[side.value] = float_bits(1.0f);
        else
            return false;
        return true;
    }
    if (p.value == STYLE_PROP_ID_BOX_SIZING.value && v.kind == VALUE_STYLE_VALUE_KEYWORD)
        self->border_box = v.keyword == 1;
    else if (p.value == STYLE_PROP_ID_POSITION.value && v.kind == VALUE_STYLE_VALUE_KEYWORD) {
        self->position = (uint8_t)v.keyword;
        self->relative = v.keyword != 0;
    } else if (p.value == STYLE_PROP_ID_SHRINK.value && v.kind == VALUE_STYLE_VALUE_FACTOR)
        self->shrink_bits = v.factor;
    else if (p.value == STYLE_PROP_ID_FLEX_GROW.value && v.kind == VALUE_STYLE_VALUE_FACTOR)
        self->grow_bits = v.factor;
    else if (p.value == STYLE_PROP_ID_FLEX_BASIS.value)
        self->flex_basis = v;
    else if (p.value == STYLE_PROP_ID_WIDTH.value)
        self->width = v;
    else if (p.value == STYLE_PROP_ID_HEIGHT.value)
        self->height = v;
    else if (p.value == STYLE_PROP_ID_PADDING.value)
        self->padding = (struct value_style_value_x4){{v, v, v, v}};
    else if (p.value == STYLE_PROP_ID_GAP.value)
        self->gap = (struct value_style_value_x2){{v, v}};
    else if (p.value == STYLE_PROP_ID_ROW_GAP.value)
        self->gap.at[0] = v;
    else if (p.value == STYLE_PROP_ID_COLUMN_GAP.value)
        self->gap.at[1] = v;
    else if (p.value == STYLE_PROP_ID_JUSTIFY.value && v.kind == VALUE_STYLE_VALUE_KEYWORD)
        self->justify = v.keyword;
    else if ((p.value == STYLE_PROP_ID_OVERFLOW_X.value || p.value == STYLE_PROP_ID_OVERFLOW_Y.value)
             && v.kind == VALUE_STYLE_VALUE_KEYWORD)
        self->overflow.at[p.value == STYLE_PROP_ID_OVERFLOW_Y.value] = v.keyword;
    else if (p.value == STYLE_PROP_ID_ALIGN_SELF.value && v.kind == VALUE_STYLE_VALUE_KEYWORD)
        self->align_self = v.keyword;
    else if (p.value == STYLE_PROP_ID_ALIGN_CONTENT.value && v.kind == VALUE_STYLE_VALUE_KEYWORD)
        self->align_content = v.keyword;
    else if (p.value == STYLE_PROP_ID_BORDER.value)
        self->border = v;
    else if (p.value == STYLE_PROP_ID_DISPLAY.value && v.kind == VALUE_STYLE_VALUE_DISPLAY)
        self->display = v.display;
    else if (p.value == STYLE_PROP_ID_FLEX_DIRECTION.value && v.kind == VALUE_STYLE_VALUE_FLEX_DIRECTION)
        self->flex_direction = v.flex_direction;
    else if (p.value == STYLE_PROP_ID_WRAP.value && v.kind == VALUE_STYLE_VALUE_KEYWORD)
        self->wrap = v.keyword;
    else if (p.value == STYLE_PROP_ID_ALIGN.value && v.kind == VALUE_STYLE_VALUE_ALIGN)
        self->align = v.align;
    else
        return false;
    return true;
}

// style_ir.rs:1217-1358
bool computed_style_apply(struct computed_style *self, struct style_prop_id p, struct value_style_value v,
                          float parent_font, struct core_fault *error) {
    if (computed_style_apply_box(self, p, v))
        return true;
    if (p.value == STYLE_PROP_ID_COLOR.value) {
        self->text.presence |= 2;
        self->inherits &= (uint16_t)~INHERITS_COLOR;
        self->ink = 0;
    } else if (p.value == STYLE_PROP_ID_TEXT_ALIGN.value) {
        self->inherits &= (uint16_t)~16;
    } else if (p.value == STYLE_PROP_ID_WEIGHT.value) {
        self->inherits &= (uint16_t)~32;
    } else if (p.value == STYLE_PROP_ID_FONT_SIZE.value && v.kind == VALUE_STYLE_VALUE_LENGTH) {
        self->inherits &= (uint16_t)~2;
    } else if (p.value == STYLE_PROP_ID_DIRECTION.value) {
        self->inherits &= (uint16_t)~4;
    }

    if (style_prop_id_offset(p)) {
        if (v.kind == VALUE_STYLE_VALUE_LENGTH && v.length == INT32_MIN) {
            *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
            return false;
        }
        self->insets.at[p.value - STYLE_PROP_ID_TOP.value] = v;
    } else if (p.value == STYLE_PROP_ID_COLOR.value && v.kind == VALUE_STYLE_VALUE_MODE_COLOR) {
        self->ink = v.mode_color.first;
    } else if (p.value == STYLE_PROP_ID_COLOR.value && v.kind == VALUE_STYLE_VALUE_COLOR) {
        self->color = v.color;
        self->dark = 0;
        self->text.presence &= (uint8_t)~(16 | 32);
    } else if (p.value == STYLE_PROP_ID_COLOR.value && v.kind == VALUE_STYLE_VALUE_COLOR_ROLE) {
        self->color = v.color_role;
        self->dark = 0;
        self->text.presence = (uint8_t)((self->text.presence & (uint8_t)~32) | 16);
    } else if (p.value == STYLE_PROP_ID_COLOR.value && v.kind == VALUE_STYLE_VALUE_COLOR_PAIR) {
        self->color = v.color_pair.at[0];
        self->dark = v.color_pair.at[1];
        self->text.presence = (uint8_t)((self->text.presence & (uint8_t)~16) | 32);
    } else if (p.value == STYLE_PROP_ID_TEXT_ALIGN.value && v.kind == VALUE_STYLE_VALUE_KEYWORD) {
        self->text.alignment = (uint8_t)v.keyword;
    } else if (p.value == STYLE_PROP_ID_FONT_STYLE.value && v.kind == VALUE_STYLE_VALUE_KEYWORD) {
        self->text.face.slant = (uint8_t)v.keyword;
        self->inherits &= (uint16_t)~(1 << 7);
    } else if (p.value == STYLE_PROP_ID_FONT_VARIANT_NUMERIC.value && v.kind == VALUE_STYLE_VALUE_KEYWORD) {
        self->text.face.numeric = (uint8_t)v.keyword;
        self->inherits &= (uint16_t)~(1 << 8);
    } else if (p.value == STYLE_PROP_ID_FONT_FAMILY.value && v.kind == VALUE_STYLE_VALUE_AUTO) {
        // Explicit inheritance keeps both the parent's family and its dependency bit.
    } else if (p.value == STYLE_PROP_ID_FONT_FAMILY.value && v.kind == VALUE_STYLE_VALUE_KEYWORD) {
        self->text.face.family = v.keyword;
        self->inherits &= (uint16_t)~(1 << 9);
    } else if (p.value == STYLE_PROP_ID_LINE_HEIGHT.value) {
        TRY(font_start_set_leading(&self->text.start, v, error));
        self->inherits &= (uint16_t)~64;
    } else if (p.value == STYLE_PROP_ID_WEIGHT.value && v.kind == VALUE_STYLE_VALUE_KEYWORD) {
        self->text.weight = v.keyword;
        self->text.start.weight_said = true;
        self->text.start.weight = v.keyword;
        self->text.presence |= 8;
    } else if (p.value == STYLE_PROP_ID_CONTROL_SIZE.value
               || p.value == STYLE_PROP_ID_CONTROL_CORNER_STYLE.value
               || p.value == STYLE_PROP_ID_BUTTON_STYLE.value) {
        TRY(computed_style_set_extension(self, p, v, error));
    } else if (style_prop_id_scroll_spacing(p)) {
        TRY(computed_style_set_extension(self, p, v, error));
    } else if (p.value == STYLE_PROP_ID_TEXT_FIT.value) {
        TRY(computed_style_set_extension(self, p, v, error));
    } else if (p.value == STYLE_PROP_ID_MODE.value) {
        TRY(computed_style_set_extension(self, p, v, error));
    } else if (p.value == STYLE_PROP_ID_GRID_ROWS.value) {
        TRY(computed_style_set_extension(self, p, v, error));
    } else if (p.value == STYLE_PROP_ID_ORDER.value) {
        TRY(computed_style_set_extension(self, p, v, error));
    } else if (p.value == STYLE_PROP_ID_APPEARANCE.value && v.kind == VALUE_STYLE_VALUE_KEYWORD) {
        self->appearance = (uint8_t)v.keyword;
    } else if (p.value == STYLE_PROP_ID_LETTER_SPACING.value && v.kind == VALUE_STYLE_VALUE_POINTS) {
        struct value_style_value factor = {.kind = VALUE_STYLE_VALUE_FACTOR, .factor = v.points};
        TRY(computed_style_set_extension(self, p, factor, error));
    } else if (extension_only(p)) {
        TRY(computed_style_set_extension(self, p, v, error));
    }
    // Resolve the share against the parent's binary32 size before rounding the result to layout units.
    else if (p.value == STYLE_PROP_ID_FONT_SIZE.value && v.kind == VALUE_STYLE_VALUE_LENGTH) {
        TRY(computed_style_set_font(self, (double)v.length / 64.0, error));
    } else if (p.value == STYLE_PROP_ID_FONT_SIZE.value && v.kind == VALUE_STYLE_VALUE_PERCENT) {
        TRY(computed_style_set_font(self, fmax(value_font_share(parent_font, v.percent), 0.0), error));
    } else if (p.value == STYLE_PROP_ID_FONT_SIZE.value && v.kind == VALUE_STYLE_VALUE_CALC) {
        double points = (double)v.calc.length / 64.0 + value_font_share(parent_font, v.calc.basis_points);
        TRY(computed_style_set_font(self, fmax(points, 0.0), error));
    } else if (p.value == STYLE_PROP_ID_DIRECTION.value && v.kind == VALUE_STYLE_VALUE_DIRECTION) {
        self->text.presence |= 4;
        self->direction = v.direction;
    } else if (p.value == STYLE_PROP_ID_OPACITY.value && v.kind == VALUE_STYLE_VALUE_FACTOR) {
        float opacity = bits_float(v.factor);
        if (opacity < 0.0f)
            opacity = 0.0f;
        if (opacity > 1.0f)
            opacity = 1.0f;
        float scaled = opacity * 255.0f + 0.5f;
        // `as u8` saturates, and NaN gives zero.
        self->opacity_u8 = scaled >= 255.0f ? 255 : scaled > 0.0f ? (uint8_t)scaled : 0;
    } else {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    return true;
}

// style_ir.rs:1378-1381
bool style_ir_valid_aspect_ratio(struct f32_x2 arg0) {
    float w = arg0.at[0], h = arg0.at[1];
    float r = w / h;
    return w > 0.0f && h > 0.0f && __builtin_isfinite(r) && r > 0.0f;
}
