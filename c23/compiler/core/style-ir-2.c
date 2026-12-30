// engine/core/src/style_ir.rs
#include "core.h"

static struct f32_x4 computed_style_border_widths(const struct computed_style *self, uint8_t excluded);

// The values a fresh style starts with: `auto`, and a zero length.
static const struct value_style_value FRESH_AUTO = {.kind = VALUE_STYLE_VALUE_AUTO};
static const struct value_style_value FRESH_ZERO = {.kind = VALUE_STYLE_VALUE_LENGTH};

// The bit of a property in `written`.
static uint64_t written_bit(struct style_prop_id property) {
    return (uint64_t)1 << (property.value - 1);
}

static bool u32_x2_same(struct u32_x2 a, struct u32_x2 b) {
    return a.at[0] == b.at[0] && a.at[1] == b.at[1];
}

// Stable declaration order, including ties in a single declaration block.
static int rule_order(const void *a, const void *b) {
    const struct style_rule *x = a, *y = b;
    if (x->specificity != y->specificity)
        return x->specificity < y->specificity ? -1 : 1;
    return u32_order(&x->order, &y->order);
}

static int subscription_order(const void *a, const void *b) {
    const struct core_style_ir_input_size_pair *x = a, *y = b;
    int c = core_style_ir_input_compare(x->first, y->first);
    return c ? c : size_order(&x->second, &y->second);
}

// The number of subscriptions before `input`, or before it and equal to it when `through`.
static uint32_t subscriptions_before(struct core_style_ir_input_size_pair_list list,
                                     struct core_style_ir_input input, bool through) {
    uint32_t low = 0, high = list.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        int c = core_style_ir_input_compare(list.at[middle].first, input);
        if (c < 0 || (through && c == 0))
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

// style_ir.rs:509-525
bool style_prop_id_validate_operand(struct style_prop_id self, struct style_operand operand,
                                    struct core_fault *error) {
    if (!style_prop_id_available(self)) {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    struct value_style_value_option value = {};
    switch (operand.kind) {
    case STYLE_OPERAND_IMPLIED:
        if (style_prop_id_equal(self, STYLE_PROP_ID_TEXT_ALIGN)
            && value_style_value_equal(operand.implied, VALUE_STYLE_VALUE_UNSET_ALIGNMENT))
            break;
        value = (struct value_style_value_option){true, operand.implied};
        break;
    case STYLE_OPERAND_VALUE:
        value = (struct value_style_value_option){true, operand.value};
        break;
    case STYLE_OPERAND_VAR: {
        struct style_prop_id property;
        if (!style_prop_id_custom(operand.var.token, &property, error))
            return false;
        value = operand.var.fallback;
        break;
    }
    }
    if (value.some && !style_prop_id_accepts(self, value.value)) {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    return true;
}

// style_ir.rs:535-544
struct core_style_ir_input_list selector_inputs(struct selector self) {
    struct core_style_ir_input_list inputs = {};
    if (self.hover)
        PUSH(&inputs, {CORE_STYLE_IR_INPUT_HOVER});
    if (self.focus)
        PUSH(&inputs, {CORE_STYLE_IR_INPUT_FOCUS});
    if (self.last_child)
        PUSH(&inputs, {CORE_STYLE_IR_INPUT_LAST});
    if (self.attribute.some)
        PUSH(&inputs, {.kind = CORE_STYLE_IR_INPUT_ATTRIBUTE, .attribute = self.attribute.value.first});
    return inputs;
}

// style_ir.rs:568-589
bool style_ir_compile(struct style_rule_list rules, struct style_ir *out, struct core_fault *error) {
    EACH (rule, rules)
        TRY(style_rule_validate(*rule, error));
    // The Rust reserves the vector first (`try_reserve_exact`); an allocation here is never refused.
    struct style_rule_list sorted = {};
    EXTEND(&sorted, rules);
    SORT(&sorted, rule_order);
    // The Rust reserves here too (`try_reserve`); an allocation is never refused.
    struct core_style_ir_input_size_pair_list subscriptions = {};
    for (uint32_t i = 0; i < sorted.count; i++) {
        struct core_style_ir_input_list inputs = selector_inputs(sorted.at[i].selector);
        EACH (input, inputs)
            PUSH(&subscriptions, {*input, i});
    }
    SORT(&subscriptions, subscription_order);
    *out = (struct style_ir){.rules = sorted, .subscriptions = subscriptions};
    return true;
}

// style_ir.rs:590-594
struct core_style_ir_input_size_pair_list style_ir_subscribers(const struct style_ir *self,
                                                               struct core_style_ir_input input) {
    struct core_style_ir_input_size_pair_list all = self->subscriptions;
    uint32_t start = subscriptions_before(all, input, false);
    uint32_t end = subscriptions_before(all, input, true);
    return SUBLIST(all, start, end);
}

// style_ir.rs:599-605
struct style_site style_site_new(struct style_ir program) {
    if (!program.rules.count)
        return (struct style_site){};
    return (struct style_site){.value = BOX(program)};
}

// style_ir.rs:606-626
bool style_site_update(const struct style_site *self, struct selector_state *state,
                       struct core_style_ir_input input, struct u16_option value, bool *out,
                       struct core_fault *error) {
    struct core_style_ir_input_size_pair_list subscribers =
        self->value ? style_ir_subscribers(self->value, input)
                    : (struct core_style_ir_input_size_pair_list){};
    bool changed;
    if (!subscribers.count) {
        TRY(selector_state_set(state, input, value, &changed, error));
        *out = false;
        return true;
    }
    const struct style_ir *ir = self->value;
    struct u16_option old = selector_state_get(state, input);
    TRY(selector_state_set(state, input, value, &changed, error));
    *out = false;
    if (!changed)
        return true;
    struct core_style_ir_input_u16_option_pair_option prior = {true, {input, old}};
    EACH (subscriber, subscribers) {
        struct selector selector = ir->rules.at[subscriber->second].selector;
        if (selector_state_matches_with(state, selector, prior) != selector_state_matches(state, selector)) {
            *out = true;
            break;
        }
    }
    return true;
}

// style_ir.rs:635-639
bool style_site_reads_state(const struct style_site *self) {
    return self->value != nullptr && self->value->subscriptions.count != 0;
}

// style_ir.rs:640-642
size_t style_site_ptr_key(const struct style_site *self) {
    return self->value ? (size_t)(uintptr_t)self->value : 0;
}

// style_ir.rs:643-645
bool style_site_last(const struct style_site *self, struct selector_state *state, bool last, bool *out,
                     struct core_fault *error) {
    struct u16_option value = last ? (struct u16_option){true, 1} : (struct u16_option){};
    return style_site_update(self, state, (struct core_style_ir_input){CORE_STYLE_IR_INPUT_LAST}, value, out,
                             error);
}

// style_ir.rs:660-663
void token_work_visit(const struct token_work *self) {
    (void)self;
}

// style_ir.rs:677-679
bool border_paint_painted(const struct border_paint *self) {
    return self->widths.at[0] || self->widths.at[1] || self->widths.at[2] || self->widths.at[3];
}

// style_ir.rs:703-705
struct u16_value_style_value_option_pair_list style_ir_tokens_deref(const struct style_ir_tokens *self) {
    return self->value ? *self->value : (struct u16_value_style_value_option_pair_list){};
}

// style_ir.rs:761-806
struct computed_style computed_style_default(void) {
    return (struct computed_style){
        .limits = {.at = {{.at = {FRESH_AUTO, FRESH_AUTO}}, {.at = {FRESH_AUTO, FRESH_AUTO}}}},
        .width = FRESH_AUTO,
        .height = FRESH_AUTO,
        .padding = {.at = {FRESH_ZERO, FRESH_ZERO, FRESH_ZERO, FRESH_ZERO}},
        .margin = {.at = {FRESH_ZERO, FRESH_ZERO, FRESH_ZERO, FRESH_ZERO}},
        .gap = {.at = {FRESH_ZERO, FRESH_ZERO}},
        .justify = 0,
        .align_content = 0,
        .align_self = 0,
        .overflow = {.at = {0, 0}},
        .border = FRESH_ZERO,
        .border_style = {.at = {0, 0, 0, 0}},
        .overlay_edges = 0,
        .border_width = {.at = {float_bits(3.0f), float_bits(3.0f), float_bits(3.0f), float_bits(3.0f)}},
        .color = 0x000000ff,
        .dark = 0,
        .mode = 0,
        .ink = 0,
        .font_size = 16 * 64,
        .direction = VALUE_DIRECTION_LTR,
        .display = VALUE_DISPLAY_BLOCK,
        .flex_direction = VALUE_FLEX_DIRECTION_ROW,
        .align = VALUE_ALIGN_STRETCH,
        .wrap = 0,
        .border_box = true,
        .relative = false,
        .position = 0,
        .opacity_u8 = 255,
        .insets = {.at = {FRESH_AUTO, FRESH_AUTO, FRESH_AUTO, FRESH_AUTO}},
        .shrink_bits = float_bits(1.0f),
        .grow_bits = float_bits(0.0f),
        .flex_basis = FRESH_AUTO,
        .text = {},
        .appearance = 0,
        .written = 0,
        .inherits = 4095 | INHERITS_MODE,
        .named = false,
        .inset_hidden = false,
        .system_line = {},
        .tokens = {},
    };
}

// style_ir.rs:815-820
uint8_t computed_style_inset_readers(const struct computed_style *self) {
    struct value_style_value_option extension = computed_style_extension(self, INSETS_READ);
    if (extension.some && extension.value.kind == VALUE_STYLE_VALUE_KEYWORD)
        return (uint8_t)extension.value.keyword;
    return 0;
}

// style_ir.rs:822-829
bool computed_style_reads_controller_margins(const struct computed_style *self) {
    return self->margin.at[0].kind == VALUE_STYLE_VALUE_CONTROLLER_MARGIN
           || self->margin.at[1].kind == VALUE_STYLE_VALUE_CONTROLLER_MARGIN
           || self->margin.at[3].kind == VALUE_STYLE_VALUE_CONTROLLER_MARGIN
           || self->padding.at[1].kind == VALUE_STYLE_VALUE_CONTROLLER_PADDING
           || self->padding.at[3].kind == VALUE_STYLE_VALUE_CONTROLLER_PADDING;
}

// style_ir.rs:831-837
bool computed_style_reads_list_margins(const struct computed_style *self) {
    for (uint32_t side = 1; side < 4; side += 2)
        if (self->padding.at[side].kind == VALUE_STYLE_VALUE_READABLE_INSET
            || self->margin.at[side].kind == VALUE_STYLE_VALUE_READABLE_INSET)
            return true;
    return false;
}

// style_ir.rs:839-847
struct i32_option_x4 computed_style_window_inset_padding(const struct computed_style *self) {
    struct i32_option_x4 out = {};
    struct value_style_value_option extension = computed_style_extension(self, INSETS_READ);
    if (!extension.some || extension.value.kind != VALUE_STYLE_VALUE_KEYWORD)
        return out;
    uint16_t mask = extension.value.keyword;
    for (uint32_t edge = 0; edge < 4; edge++) {
        struct value_style_value padding = self->padding.at[edge];
        if (padding.kind == VALUE_STYLE_VALUE_LENGTH && (mask & (1u << (8 + edge))))
            out.at[edge] = (struct i32_option){true, padding.length};
    }
    return out;
}

// style_ir.rs:849-851
struct f32_x4 computed_style_layout_border(const struct computed_style *self) {
    return computed_style_border_widths(self, self->overlay_edges);
}

// style_ir.rs:853-855
struct f32_x4 computed_style_painted_border(const struct computed_style *self) {
    return computed_style_border_widths(self, 0);
}

// style_ir.rs:857-865
static struct f32_x4 computed_style_border_widths(const struct computed_style *self, uint8_t excluded) {
    struct f32_x4 widths = {};
    for (uint32_t i = 0; i < 4; i++)
        if (self->border_style.at[i] >= 2 && !(excluded & (1u << i)))
            widths.at[i] = bits_float(self->border_width.at[i]);
    return widths;
}

// style_ir.rs:871-888
struct border_paint computed_style_border_paint(const struct computed_style *self) {
    struct border_paint paint = {};
    struct f32_x4 painted = computed_style_painted_border(self);
    for (uint32_t i = 0; i < 4; i++) {
        if (painted.at[i] == 0.0f)
            continue;
        paint.widths.at[i] = float_bits(painted.at[i]);
        if (self->border_style.at[i] == 3) {
            paint.colours.at[i] = INSET_SHADES.at[i];
        } else if (!text_presentation_role_ink(self->text)
                   && (text_presentation_colour(self->text) || text_presentation_paired_ink(self->text))) {
            struct u32_x2 ink = text_presentation_ink(self->text, self->color, self->dark);
            paint.colours.at[i] = (struct u32_u32_pair){ink.at[0], ink.at[1]};
        } else {
            paint.roles = (uint8_t)(paint.roles | (1u << i));
        }
    }
    return paint;
}

// style_ir.rs:891-898
bool computed_style_set_font(struct computed_style *self, double points, struct core_fault *error) {
    struct ranged size = {};
    if (!range_font_size(points, &size, error))
        return false;
    self->system_line = (struct system_line){};
    self->font_size = size.units;
    self->text.presence |= 1;
    self->text.precise_size = size.precise;
    return true;
}

// style_ir.rs:900-902
bool computed_style_set_font_points(struct computed_style *self, float size, struct core_fault *error) {
    return computed_style_set_font(self, (double)size, error);
}

// style_ir.rs:903-905
float computed_style_shrink(const struct computed_style *self) {
    return bits_float(self->shrink_bits);
}

// style_ir.rs:906-908
float computed_style_grow(const struct computed_style *self) {
    return bits_float(self->grow_bits);
}

// style_ir.rs:909-911
bool computed_style_written(const struct computed_style *self, struct style_prop_id property) {
    return property.value >= 1 && property.value <= 64 && (self->written & written_bit(property)) != 0;
}

// style_ir.rs:912-1016
bool computed_style_layout_equal(const struct computed_style *self, const struct computed_style *other) {
    // Properties whose authored-vs-implied presence changes default box sizing or
    // scroll overflow even when their computed value equals the initial value.
#if EXACT_BUTTON_METRICS
    const uint64_t layout_written =
        written_bit(STYLE_PROP_ID_WIDTH) | written_bit(STYLE_PROP_ID_HEIGHT)
        | written_bit(STYLE_PROP_ID_MIN_WIDTH) | written_bit(STYLE_PROP_ID_MAX_WIDTH)
        | written_bit(STYLE_PROP_ID_DISPLAY) | written_bit(STYLE_PROP_ID_ALIGN)
        | written_bit(STYLE_PROP_ID_BOX_SIZING) | written_bit(STYLE_PROP_ID_OVERFLOW_Y)
        | written_bit(STYLE_PROP_ID_PADDING) | written_bit(STYLE_PROP_ID_PAD_TOP)
        | written_bit(STYLE_PROP_ID_PAD_RIGHT) | written_bit(STYLE_PROP_ID_PAD_BOTTOM)
        | written_bit(STYLE_PROP_ID_PAD_LEFT) | written_bit(STYLE_PROP_ID_MARGIN_TOP)
        | written_bit(STYLE_PROP_ID_MARGIN_RIGHT) | written_bit(STYLE_PROP_ID_MARGIN_BOTTOM)
        | written_bit(STYLE_PROP_ID_MARGIN_LEFT) | written_bit(STYLE_PROP_ID_GAP)
        | written_bit(STYLE_PROP_ID_ROW_GAP) | written_bit(STYLE_PROP_ID_COLUMN_GAP)
        | written_bit(STYLE_PROP_ID_TEXT_ALIGN) | written_bit(STYLE_PROP_ID_FONT_SIZE)
        | written_bit(STYLE_PROP_ID_WEIGHT) | written_bit(STYLE_PROP_ID_LINE_HEIGHT)
        | written_bit(STYLE_PROP_ID_FONT_STYLE) | written_bit(STYLE_PROP_ID_FONT_VARIANT_NUMERIC)
        | written_bit(STYLE_PROP_ID_FONT_FAMILY) | written_bit(STYLE_PROP_ID_LETTER_SPACING)
        | written_bit(STYLE_PROP_ID_WHITE_SPACE) | written_bit(STYLE_PROP_ID_LINE_CLAMP);
#else
    const uint64_t layout_written =
        written_bit(STYLE_PROP_ID_WIDTH) | written_bit(STYLE_PROP_ID_HEIGHT)
        | written_bit(STYLE_PROP_ID_MIN_WIDTH) | written_bit(STYLE_PROP_ID_MAX_WIDTH)
        | written_bit(STYLE_PROP_ID_DISPLAY) | written_bit(STYLE_PROP_ID_ALIGN)
        | written_bit(STYLE_PROP_ID_BOX_SIZING) | written_bit(STYLE_PROP_ID_OVERFLOW_Y)
        | written_bit(STYLE_PROP_ID_PADDING) | written_bit(STYLE_PROP_ID_PAD_TOP)
        | written_bit(STYLE_PROP_ID_PAD_RIGHT) | written_bit(STYLE_PROP_ID_PAD_BOTTOM)
        | written_bit(STYLE_PROP_ID_PAD_LEFT) | written_bit(STYLE_PROP_ID_MARGIN_TOP)
        | written_bit(STYLE_PROP_ID_MARGIN_RIGHT) | written_bit(STYLE_PROP_ID_MARGIN_BOTTOM)
        | written_bit(STYLE_PROP_ID_MARGIN_LEFT)
#if BUTTON_SUBTITLES
        | written_bit(STYLE_PROP_ID_FONT_SIZE)
#endif
#if EXACT_IOS || EXACT_HOST_APPKIT || !EXACT_CORE_PRODUCT
        // A native button asks which of its title's styles writes them.
        | written_bit(STYLE_PROP_ID_WHITE_SPACE) | written_bit(STYLE_PROP_ID_LINE_CLAMP)
#endif
        ;
#endif
    return (self->written & layout_written) == (other->written & layout_written)
           && value_style_value_x2_x2_equal(&self->limits, &other->limits)
           && value_style_value_equal(self->width, other->width)
           && value_style_value_equal(self->height, other->height)
#if ANDROID_IMAGE_SIZES
           && computed_style_has_image_height(self) == computed_style_has_image_height(other)
#endif
           && value_style_value_x4_equal(&self->padding, &other->padding)
           && value_style_value_x4_equal(&self->margin, &other->margin) && self->justify == other->justify
           && u16_x2_equal(&self->overflow, &other->overflow) && self->align_self == other->align_self
           && self->align_content == other->align_content
           && value_style_value_x2_equal(&self->gap, &other->gap)
           && u8_x4_equal(&self->border_style, &other->border_style)
           && self->overlay_edges == other->overlay_edges
           && u32_x4_equal(&self->border_width, &other->border_width)
           && value_style_value_equal(self->border, other->border) && self->display == other->display
           && self->font_size == other->font_size && self->text.precise_size == other->text.precise_size
           && system_line_equal(self->system_line, other->system_line)
           && self->text.weight == other->text.weight && text_face_equal(self->text.face, other->text.face)
           && font_start_equal(self->text.start, other->text.start)
           && self->text.alignment == other->text.alignment && self->direction == other->direction
           && self->flex_direction == other->flex_direction && self->border_box == other->border_box
           && self->shrink_bits == other->shrink_bits && self->grow_bits == other->grow_bits
           && value_style_value_equal(self->flex_basis, other->flex_basis)
           && self->position == other->position && value_style_value_x4_equal(&self->insets, &other->insets)
           && self->wrap == other->wrap
           && self->align == other->align
           // The look of a field on AppKit decides whether its height holds the system's border.
           && (!EXACT_HOST_APPKIT || self->appearance == other->appearance)
           && (self->tokens.value == other->tokens.value
               || (value_style_value_option_equal(computed_style_extension(self, STYLE_PROP_ID_SAFE_AREA),
                                                  computed_style_extension(other, STYLE_PROP_ID_SAFE_AREA))
#if EXACT_BUTTON_METRICS || BUTTON_SUBTITLES
                   && u32_x2_same(computed_style_button_configuration(self),
                                  computed_style_button_configuration(other))
                   && computed_style_control_corner_style(self) == computed_style_control_corner_style(other)
#endif
                   && value_style_value_option_equal(
                       computed_style_extension(self, STYLE_PROP_ID_FIXED_CONTAINER),
                       computed_style_extension(other, STYLE_PROP_ID_FIXED_CONTAINER))
                   && computed_style_content_sized_field(self) == computed_style_content_sized_field(other)
                   && u32_option_equal(computed_style_grid_columns(self), computed_style_grid_columns(other))
                   && u32_option_equal(computed_style_grid_rows(self), computed_style_grid_rows(other))
                   && u16_option_equal(computed_style_justify_items(self),
                                       computed_style_justify_items(other))
                   && computed_style_order(self) == computed_style_order(other)
                   && u32_x2_option_equal(computed_style_grid_column(self), computed_style_grid_column(other))
                   && u32_x2_option_equal(computed_style_grid_row(self), computed_style_grid_row(other))
                   && float_bits(computed_style_grid_rem(self)) == float_bits(computed_style_grid_rem(other))
                   && value_style_value_option_equal(
                       computed_style_extension(self, STYLE_PROP_ID_ASPECT_RATIO),
                       computed_style_extension(other, STYLE_PROP_ID_ASPECT_RATIO))
                   && computed_style_measures_text_as(self, other)));
}
