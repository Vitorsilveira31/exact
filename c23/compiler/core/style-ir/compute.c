// engine/core/src/style_ir/compute.rs
#include "../core.h"

static struct u32_option computed_style_grid_tracks(const struct computed_style *self,
                                                    struct style_prop_id axis);

static bool malformed_style_fault(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
    return false;
}

// The index of the lowest set bit. The caller passes a non-zero value.
static uint32_t trailing_zeros(unsigned __int128 bits) {
    uint64_t low = (uint64_t)bits;
    return low ? (uint32_t)__builtin_ctzll(low) : 64 + (uint32_t)__builtin_ctzll((uint64_t)(bits >> 64));
}

// `x as u32` of a float: NaN and negatives give 0, and large values give the maximum.
static uint32_t f32_to_u32_saturating(float x) {
    if (!(x > 0))
        return 0;
    if (x >= 4294967296.f)
        return UINT32_MAX;
    return (uint32_t)x;
}

// The value of an operand in the context of a computed style. A variable without a value takes its fallback.
static struct value_style_value_option resolve_winner(const struct computed_style *style,
                                                      struct style_operand_option winner) {
    if (!winner.some)
        return (struct value_style_value_option){};
    switch (winner.value.kind) {
    case STYLE_OPERAND_VALUE:
        return (struct value_style_value_option){true, winner.value.value};
    case STYLE_OPERAND_IMPLIED:
        return (struct value_style_value_option){true, winner.value.implied};
    case STYLE_OPERAND_VAR: {
        struct value_style_value_option value = computed_style_token(style, winner.value.var.token);
        return value.some ? value : winner.value.var.fallback;
    }
    }
    UNREACHABLE("internal error: entered unreachable code");
}

// Records one declaration. A property below 0x8000 is a style property; the others are custom tokens.
static void declare(struct style_operand_option *winners, unsigned __int128 *declared,
                    struct tokens_declaration_list *custom, uint16_t property, struct style_operand operand) {
    if (property < 0x8000) {
        uint32_t index = property - 1;
        winners[index] = (struct style_operand_option){true, operand};
        *declared |= (unsigned __int128)1 << index;
    } else {
        PUSH(custom, tokens_declaration(property & 0x7fff, custom->count, operand));
    }
}

// The value of a border width at the device grid of `scale`.
static struct value_style_value border_grid_resolve(float scale, struct value_style_value value) {
    float width;
    switch (value.kind) {
    case VALUE_STYLE_VALUE_HAIRLINE:
        width = 1.f / scale;
        break;
    case VALUE_STYLE_VALUE_FACTOR: {
        width = bits_float(value.factor);
        const float pixels = width * scale;
        // Match the kernel's tolerance near integral widths. Positive
        // f32 values from 2^23 on already have no fractional bits.
        if (pixels == 0.f || pixels >= 8388608.f)
            return value;
        uint32_t units = f32_to_u32_saturating(pixels + 0.001f);
        if (units < 1)
            units = 1;
        width = (float)units / scale;
        break;
    }
    default:
        return value;
    }
    return (struct value_style_value){.kind = VALUE_STYLE_VALUE_FACTOR, .factor = float_bits(width)};
}

// compute.rs:17-36
struct border_grid_option border_grid_new(float scale) {
    if (!(isfinite(scale) && scale >= 1.f))
        return (struct border_grid_option){};
    return (struct border_grid_option){true, {scale, border_grid_resolve}};
}

// compute.rs:40-337
bool style_site_compute(const struct style_site *self, const struct selector_state *state,
                        const struct inline_style *inline_, const struct computed_style *parent,
                        struct font_column column, enum layout_kind kind, struct body_font body,
                        const struct token_work *work, const struct insets *environment,
                        struct border_grid_option borders, struct computed_style *out,
                        struct core_fault *error) {
    struct computed_style style = computed_style_default();
    style.font_size = body.size.units;
    style.text.precise_size = body.size.precise;
    if (parent) {
        style.text = parent->text;
        style.text.presence &= (uint8_t)~8;
        style.direction = parent->direction;
        style.font_size = parent->font_size;
        style.system_line = parent->system_line;
    }
    const struct style_rule_list rules = self->value ? self->value->rules : (struct style_rule_list){};
    const bool metadata = kind == LAYOUT_KIND_METADATA;
    const bool safe_area = environment != nullptr;
    unsigned __int128 declared = 0;
    uint64_t implied = 0;
    if (rules.count == 0 && inline_style_is_empty(inline_)) {
        if (parent && computed_style_has_custom_tokens(parent))
            TRY(tokens_resolve_tokens((struct tokens_declaration_list){}, parent, work, &style.tokens,
                                      error));
        if (safe_area) {
            if (!metadata)
                style.inherits |= INHERITS_INSET_VISIBILITY;
            style.inset_hidden = metadata || (parent && parent->inset_hidden);
        }
    } else {
        // The winner of each property, indexed by its id. The Rust asserts that LAST is at most 128.
        struct style_operand_option winners[128] = {};
        struct tokens_declaration_list custom = {};
        EACH (rule, rules) {
            if (selector_state_matches(state, rule->selector))
                declare(winners, &declared, &custom, rule->property.value, rule->operand);
        }
        struct u16_style_operand_pair_list inline_list = inline_style_as_slice(inline_);
        EACH (pair, inline_list)
            declare(winners, &declared, &custom, pair->first, pair->second);
        if (custom.count || (parent && computed_style_has_custom_tokens(parent)))
            TRY(tokens_resolve_tokens(custom, parent, work, &style.tokens, error));

        if (safe_area) {
            struct value_style_value_option display =
                resolve_winner(&style, winners[STYLE_PROP_ID_DISPLAY.value - 1]);
            const bool hidden_here =
                metadata
                || (display.some
                    && value_style_value_equal(display.value,
                                               (struct value_style_value){.kind = VALUE_STYLE_VALUE_DISPLAY,
                                                                          .display = VALUE_DISPLAY_NONE}));
            if (!hidden_here)
                style.inherits |= INHERITS_INSET_VISIBILITY;
            style.inset_hidden = hidden_here || (parent && parent->inset_hidden);
        }

        // Resolve before recording written edges or deferring em lengths. An
        // authored logical side overrides the box's implied physical default.
        unsigned __int128 logical = declared & STYLE_PROP_ID_INLINE_MASK;
        if (logical != 0) {
            struct value_style_value_option direction_value =
                resolve_winner(&style, winners[STYLE_PROP_ID_DIRECTION.value - 1]);
            const enum value_direction direction =
                direction_value.some && direction_value.value.kind == VALUE_STYLE_VALUE_DIRECTION
                    ? direction_value.value.direction
                    : style.direction;
            declared &= ~logical;
            while (logical != 0) {
                uint32_t i = trailing_zeros(logical);
                logical &= logical - 1;
                const struct style_prop_id edge =
                    style_prop_id_physical((struct style_prop_id){(uint16_t)(i + 1)}, direction);
                const uint32_t target = edge.value - 1;
                // Lowering refuses both kinds of side on one element, so an explicit
                // left or right is the place the engine gives a native pane.
                if ((style_prop_id_equal(edge, STYLE_PROP_ID_LEFT)
                     || style_prop_id_equal(edge, STYLE_PROP_ID_RIGHT))
                    && winners[target].some && winners[target].value.kind == STYLE_OPERAND_VALUE)
                    continue;
                winners[target] = winners[i];
                declared |= (unsigned __int128)1 << target;
            }
        }

        struct u16_f32_pair_option named = {};
        bool shorthand = false;
        unsigned __int128 relative = 0;
        uint16_t insets_read = 0;
        const float parent_font =
            parent ? text_presentation_size(parent->text, parent->font_size) : body_font_points(body);
        unsigned __int128 mask = declared;
        while (mask != 0) {
            uint32_t i = trailing_zeros(mask);
            mask &= mask - 1;
            if (!winners[i].some)
                continue;
            const struct style_operand op = winners[i].value;
            const struct style_prop_id prop = {(uint16_t)(i + 1)};
            const struct value_style_value_option resolved = resolve_winner(&style, winners[i]);
            if (!(resolved.some && style_prop_id_accepts(prop, resolved.value)))
                continue;
            struct value_style_value v = resolved.value;
            if (i < 64) {
                if (op.kind == STYLE_OPERAND_IMPLIED)
                    implied |= (uint64_t)1 << i;
                else
                    style.written |= (uint64_t)1 << i;
            }
            if (v.kind == VALUE_STYLE_VALUE_EM) {
                // Keep resolved variables in the winner table until the font is final.
                winners[i] = (struct style_operand_option){true, {.kind = STYLE_OPERAND_VALUE, .value = v}};
                relative |= (unsigned __int128)1 << i;
                continue;
            }
            if (v.kind == VALUE_STYLE_VALUE_OVERLAY_WIDTH) {
                const struct size_option side = style_prop_id_border_width_side(prop);
                if (!side.some)
                    return malformed_style_fault(error);
                style.overlay_edges |= (uint8_t)(1u << side.value);
                v = (struct value_style_value){.kind = VALUE_STYLE_VALUE_FACTOR, .factor = v.overlay_width};
            } else if (v.kind == VALUE_STYLE_VALUE_LENGTH_RAMP) {
                style.named = true;
                float length;
                TRY(font_column_length(column, v.length_ramp, body, &length, error));
                v = (struct value_style_value){.kind = VALUE_STYLE_VALUE_POINTS,
                                               .points = float_bits(length)};
            } else if (v.kind == VALUE_STYLE_VALUE_REM) {
                style.named = font_column_tracks_body(column);
                float length;
                TRY(range_em_length(body_font_points(body), bits_float(v.rem), &length, error));
                if (style_prop_id_border_width_side(prop).some)
                    v = (struct value_style_value){.kind = VALUE_STYLE_VALUE_FACTOR,
                                                   .factor = float_bits(length)};
                else
                    v = (struct value_style_value){.kind = VALUE_STYLE_VALUE_POINTS,
                                                   .points = float_bits(length)};
            } else if (v.kind == VALUE_STYLE_VALUE_INSET) {
                if (style.inset_hidden)
                    continue;
                if (!environment)
                    return malformed_style_fault(error);
                const struct inset_length inset = v.inset;
                insets_read |= (uint16_t)(1u << inset.edge);
                // Preserve the winning padding's source after resolving its length.
                // The low byte remains the subscription mask.
                const struct size_option padding = style_prop_id_padding_side(prop);
                if (padding.some && padding.value == inset.edge)
                    insets_read |= (uint16_t)(1u << (8 + inset.edge));
                int32_t units;
                if (__builtin_add_overflow(environment->values.at[inset.edge], inset.adjustment, &units)) {
                    *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
                    return false;
                }
                v = (struct value_style_value){
                    .kind = VALUE_STYLE_VALUE_LENGTH,
                    .length = style_prop_id_signed_inset(prop) ? units : (units < 0 ? 0 : units)};
            }

            // The arms of a match on the property and the value, in the order of the Rust.
            const struct u16_f32_pair_option named_font = style_prop_id_equal(prop, STYLE_PROP_ID_FONT_SIZE)
                                                              ? value_style_value_named_font(v)
                                                              : (struct u16_f32_pair_option){};
            const struct u32_f64_pair_option input = style_prop_id_font_math(prop)
                                                         ? value_style_value_math_input(v)
                                                         : (struct u32_f64_pair_option){};
            if (named_font.some) {
                named = named_font;
            } else if (input.some) {
                if (!environment)
                    return malformed_style_fault(error);
                const struct font_calculation_option font =
                    insets_font(environment, input.value, body_font_points(body), parent_font);
                if (!font.some)
                    return malformed_style_fault(error);
                if (style_prop_id_equal(prop, STYLE_PROP_ID_LINE_HEIGHT)) {
                    TRY(computed_style_apply(
                        &style, prop,
                        (struct value_style_value){.kind = VALUE_STYLE_VALUE_POINTS,
                                                   .points = float_bits(font.value.points)},
                        parent_font, error));
                } else {
                    TRY(computed_style_set_font_points(&style, font.value.points, error));
                    if (!font.value.reads_parent)
                        style.inherits &= (uint16_t)~2;
                }
                if (font.value.reads_root)
                    insets_read |= FONT_ROOT;
                if (font.value.reads_viewport)
                    insets_read |= FONT_VIEWPORT;
            } else if (style_prop_id_equal(prop, STYLE_PROP_ID_FONT_SIZE)
                       && v.kind == VALUE_STYLE_VALUE_FACTOR) {
                TRY(computed_style_set_font_points(&style, parent_font * bits_float(v.factor), error));
            } else if (style_prop_id_equal(prop, STYLE_PROP_ID_FONT_SIZE)
                       && v.kind == VALUE_STYLE_VALUE_POINTS) {
                TRY(computed_style_set_font_points(&style, bits_float(v.points), error));
                style.inherits &= (uint16_t)~2;
            } else if (style_prop_id_equal(prop, STYLE_PROP_ID_SHORTHAND)
                       && v.kind == VALUE_STYLE_VALUE_KEYWORD) {
                shorthand = v.keyword == 1;
            } else if (borders.some && style_prop_id_border_width_side(prop).some) {
                TRY(computed_style_apply(&style, prop, borders.value.resolve(borders.value.scale, v),
                                         parent_font, error));
            } else if (style_prop_id_equal(prop, STYLE_PROP_ID_WEIGHT)
                       && v.kind == VALUE_STYLE_VALUE_HEADING_WEIGHT) {
                if (font_column_heading(column) != 0)
                    TRY(computed_style_apply(
                        &style, prop,
                        (struct value_style_value){.kind = VALUE_STYLE_VALUE_KEYWORD,
                                                   .keyword = font_column_heading(column)},
                        0.f, error));
            } else {
                TRY(computed_style_apply(&style, prop, v, parent_font, error));
            }
        }

        if (named.some) {
            const bool own_leading =
                ((style.written | implied) & ((uint64_t)1 << (STYLE_PROP_ID_LINE_HEIGHT.value - 1))) != 0;
            TRY(font_column_start(column, &style, named.value, shorthand, own_leading, body, error));
            style.named = true;
        }
        while (relative != 0) {
            uint32_t i = trailing_zeros(relative);
            relative &= relative - 1;
            const struct style_operand em = winners[i].value;
            if (!(winners[i].some && em.kind == STYLE_OPERAND_VALUE && em.value.kind == VALUE_STYLE_VALUE_EM))
                UNREACHABLE("internal error: entered unreachable code");
            const float size = text_presentation_size(style.text, style.font_size);
            float length;
            TRY(range_em_length(size, bits_float(em.value.em), &length, error));
            TRY(computed_style_apply(
                &style, (struct style_prop_id){(uint16_t)(i + 1)},
                (struct value_style_value){.kind = VALUE_STYLE_VALUE_POINTS, .points = float_bits(length)},
                0.f, error));
        }
        if (insets_read != 0)
            TRY(computed_style_set_extension(
                &style, INSETS_READ,
                (struct value_style_value){.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = insets_read},
                error));
        if (computed_style_grid_columns(&style).some || computed_style_grid_rows(&style).some) {
            style.named |= font_column_tracks_body(column);
            TRY(computed_style_set_extension(
                &style, GRID_REM,
                (struct value_style_value){.kind = VALUE_STYLE_VALUE_POINTS,
                                           .points = float_bits(body_font_points(body))},
                error));
        }
    }
    if (metadata)
        style.display = VALUE_DISPLAY_NONE;
    // A link without href gets the browser's button default. A sheet
    // that resolves to unset still declares alignment and blocks it.
    const uint64_t align = (uint64_t)1 << (STYLE_PROP_ID_TEXT_ALIGN.value - 1);
    if (kind == LAYOUT_KIND_BUTTON_BOX && (declared & align) == 0) {
        TRY(computed_style_apply(&style, STYLE_PROP_ID_TEXT_ALIGN,
                                 (struct value_style_value){.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = 2},
                                 0.f, error));
        implied |= align;
    }
    TRY(computed_style_finish_typography(&style, parent, kind, error));
    const struct bool_option parent_interactive =
        parent ? computed_style_interactive(parent) : (struct bool_option){};
    if (parent_interactive.some && !parent_interactive.value && !computed_style_interactive(&style).some)
        TRY(computed_style_set_extension(
            &style, STYLE_PROP_ID_POINTER_EVENTS,
            (struct value_style_value){.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = 0}, error));
    // A style that is not computed again when the body changes cannot rely on having its size.
    const bool at_body =
        style.named && text_presentation_size(style.text, style.font_size) == body_font_points(body);
    text_presentation_author(&style.text, implied, style.written, kind, style.appearance, at_body,
                             &style.inherits);
    if (parent && (style.inherits & INHERITS_COLOR) != 0) {
        style.color = parent->color;
        style.dark = parent->dark;
        style.ink = parent->ink;
    }
    if (ANDROID_IMAGE_SIZES && !layout_kind_is_top_layer(kind)) {
        const struct bool_option definite = value_style_value_definite_image_height(
            style.height, !(style.position == 2 || style.position == 4));
        bool definite_height;
        if (definite.some) {
            definite_height = definite.value;
        } else {
            style.inherits |= INHERITS_IMAGE_HEIGHT;
            definite_height = !parent || computed_style_has_image_height(parent);
        }
        if (definite_height)
            style.inherits |= DEFINITE_IMAGE_HEIGHT;
    }
    *out = style;
    return true;
}

// compute.rs:363-365
bool computed_style_system_gap(const struct computed_style *self) {
    return SYSTEM_SPACING && value_style_value_equal(self->gap.at[0], VALUE_STYLE_VALUE_SYSTEM_GAP);
}

// compute.rs:368-376
bool computed_style_horizontal_scroll(const struct computed_style *self) {
    // Layout computes visible (0) opposite hidden (1) as auto (3).
    // Clip (4) leaves it visible. Scroll (2) is always explicit.
    const uint16_t x = self->overflow.at[0], y = self->overflow.at[1];
    if (((x == 2 || x == 3) && (y == 0 || y == 1 || y == 4)) || (x == 0 && y == 1))
        return true;
    if (((x == 1 || x == 4) && (y == 2 || y == 3)) || (x == 1 && y == 0))
        return false;
    return self->display == VALUE_DISPLAY_FLEX && self->flex_direction == VALUE_FLEX_DIRECTION_ROW;
}

// compute.rs:381-387
bool computed_style_scrolls_left(const struct computed_style *self) {
    const bool wraps_back = self->display == VALUE_DISPLAY_FLEX
                            && self->flex_direction == VALUE_FLEX_DIRECTION_COLUMN && self->wrap == 2;
    return !(self->overflow.at[0] == 1 || self->overflow.at[0] == 4)
           && ((self->direction == VALUE_DIRECTION_RTL) != wraps_back);
}

// compute.rs:389-394
struct u16_option computed_style_justify_items(const struct computed_style *self) {
    const struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_JUSTIFY_ITEMS);
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_KEYWORD)
        return (struct u16_option){true, value.value.keyword};
    return (struct u16_option){};
}

// compute.rs:397-402
int32_t computed_style_order(const struct computed_style *self) {
    const struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_ORDER);
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_INTEGER)
        return (int32_t)value.value.integer;
    return 0;
}

// compute.rs:404-406
struct u32_option computed_style_grid_columns(const struct computed_style *self) {
    return computed_style_grid_tracks(self, STYLE_PROP_ID_GRID_COLUMNS);
}

// compute.rs:409-415
struct u32_option computed_style_grid_rows(const struct computed_style *self) {
    return computed_style_grid_tracks(self, STYLE_PROP_ID_GRID_ROWS);
}

// compute.rs:417-422
static struct u32_option computed_style_grid_tracks(const struct computed_style *self,
                                                    struct style_prop_id axis) {
    const struct value_style_value_option value = computed_style_extension(self, axis);
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_GRID_TRACKS)
        return (struct u32_option){true, value.value.grid_tracks};
    return (struct u32_option){};
}

// compute.rs:424-429
struct u32_x2_option computed_style_grid_column(const struct computed_style *self) {
    const struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_GRID_COLUMN);
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_GRID_PLACEMENT)
        return (struct u32_x2_option){true, value.value.grid_placement};
    return (struct u32_x2_option){};
}

// compute.rs:431-436
struct u32_x2_option computed_style_grid_row(const struct computed_style *self) {
    const struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_GRID_ROW);
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_GRID_PLACEMENT)
        return (struct u32_x2_option){true, value.value.grid_placement};
    return (struct u32_x2_option){};
}

// compute.rs:438-443
float computed_style_grid_rem(const struct computed_style *self) {
    const struct value_style_value_option value = computed_style_extension(self, GRID_REM);
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_POINTS)
        return bits_float(value.value.points);
    return 16.f;
}
