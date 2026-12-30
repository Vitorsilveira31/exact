// engine/core/src/style_ir/wire.rs (LLP 1210.000 D1.3)
#include "../base/flags.h"
#if EXACT_SDUI
#include "codec-read.h"
#include "../core/core.h"

static void read_pair(struct sdui_reader *r, struct u32_x2 *pair) {
    pair->at[0] = word(r);
    pair->at[1] = word(r);
}

static bool read_value(struct sdui_reader *r, uint8_t kind, struct value_style_value *v) {
    switch (kind) {
    case 1:
        v->kind = VALUE_STYLE_VALUE_LENGTH;
        v->length = (int32_t)word(r);
        break;
    case 2:
        v->kind = VALUE_STYLE_VALUE_PERCENT;
        v->percent = (int32_t)word(r);
        break;
    case 3:
        v->kind = VALUE_STYLE_VALUE_AUTO;
        break;
    case 4:
        v->kind = VALUE_STYLE_VALUE_COLOR;
        v->color = word(r);
        break;
    case 5:
        v->kind = VALUE_STYLE_VALUE_DISPLAY;
        v->display = byte(r);
        if (v->display > VALUE_DISPLAY_GRID)
            return false;
        break;
    case 6:
        v->kind = VALUE_STYLE_VALUE_FLEX_DIRECTION;
        v->flex_direction = byte(r);
        if (v->flex_direction > VALUE_FLEX_DIRECTION_COLUMN_REVERSE)
            return false;
        break;
    case 7:
        v->kind = VALUE_STYLE_VALUE_ALIGN;
        v->align = byte(r);
        if (v->align > VALUE_ALIGN_BASELINE)
            return false;
        break;
    case 8:
        v->kind = VALUE_STYLE_VALUE_DIRECTION;
        v->direction = byte(r);
        if (v->direction > VALUE_DIRECTION_RTL)
            return false;
        break;
    case 9:
        if (byte(r) != 1)
            return false;
        v->kind = VALUE_STYLE_VALUE_CALC;
        v->calc.length = (int32_t)word(r);
        v->calc.basis_points = (int32_t)word(r);
        break;
    case 12:
        v->kind = VALUE_STYLE_VALUE_KEYWORD;
        v->keyword = half(r);
        break;
    case 13:
        v->kind = VALUE_STYLE_VALUE_FACTOR;
        v->factor = word(r);
        break;
    case 14:
        v->kind = VALUE_STYLE_VALUE_NAMED_FONT;
        v->named_font = half(r);
        break;
    case 15:
        v->kind = VALUE_STYLE_VALUE_HEADING_WEIGHT;
        break;
    case 16:
        v->kind = VALUE_STYLE_VALUE_EM;
        v->em = word(r);
        break;
    case 17:
        v->kind = VALUE_STYLE_VALUE_POINTS;
        v->points = word(r);
        break;
    case 18:
        v->kind = VALUE_STYLE_VALUE_COLOR_ROLE;
        v->color_role = byte(r);
        break;
    case 19:
        v->kind = VALUE_STYLE_VALUE_COLOR_PAIR;
        read_pair(r, &v->color_pair);
        break;
    case 20:
        v->kind = VALUE_STYLE_VALUE_GRID_TRACKS;
        v->grid_tracks = word(r);
        break;
    case 21:
        v->kind = VALUE_STYLE_VALUE_INTEGER;
        v->integer = word(r);
        break;
    case 22:
        v->kind = VALUE_STYLE_VALUE_INSET;
        v->inset.edge = byte(r);
        v->inset.adjustment = (int32_t)word(r);
        break;
    case 23:
        v->kind = VALUE_STYLE_VALUE_RATIO;
        read_pair(r, &v->ratio);
        break;
    case 24:
        v->kind = VALUE_STYLE_VALUE_AUTO_RATIO;
        read_pair(r, &v->auto_ratio);
        break;
    case 25:
        v->kind = VALUE_STYLE_VALUE_MATH;
        v->math = word(r);
        break;
    case 26:
        v->kind = VALUE_STYLE_VALUE_REM;
        v->rem = word(r);
        break;
    case 27:
        v->kind = VALUE_STYLE_VALUE_GRID_PLACEMENT;
        read_pair(r, &v->grid_placement);
        break;
    case 28:
        v->kind = VALUE_STYLE_VALUE_CAPPED_FONT;
        v->capped_font.first = half(r);
        v->capped_font.second = word(r);
        break;
    case 29:
        v->kind = VALUE_STYLE_VALUE_LENGTH_RAMP;
        v->length_ramp = byte(r);
        break;
    case 30:
        v->kind = VALUE_STYLE_VALUE_CONTROLLER_MARGIN;
        v->controller_margin = (int32_t)word(r);
        break;
    case 31:
        v->kind = VALUE_STYLE_VALUE_MATH_PX;
        v->math_px.first = half(r);
        for (unsigned i = 0; i < 8; ++i)
            v->math_px.second.at[i] = byte(r);
        break;
    case 32:
        v->kind = VALUE_STYLE_VALUE_HAIRLINE;
        break;
    case 33:
        v->kind = VALUE_STYLE_VALUE_CONTROLLER_PADDING;
        v->controller_padding.first = (int32_t)word(r);
        v->controller_padding.second = (int32_t)word(r);
        break;
    case 34:
        v->kind = VALUE_STYLE_VALUE_OVERLAY_WIDTH;
        v->overlay_width = word(r);
        break;
    case 35:
        v->kind = VALUE_STYLE_VALUE_SAFE_PADDING;
        for (unsigned i = 0; i < 4; ++i)
            v->safe_padding.at[i] = half(r);
        break;
    case 36:
        v->kind = VALUE_STYLE_VALUE_SAFE_ADJUSTMENT;
        v->safe_adjustment.first = half(r);
        for (unsigned i = 0; i < 4; ++i)
            v->safe_adjustment.second.at[i] = (int16_t)half(r);
        break;
    case 37:
        v->kind = VALUE_STYLE_VALUE_CONTROLLER_ADJUSTMENT;
        v->controller_adjustment.first = half(r);
        for (unsigned i = 0; i < 4; ++i)
            v->controller_adjustment.second.at[i] = (int16_t)half(r);
        break;
#if CORE_TEXT_LANGUAGE
    case 38: {
        v->kind = VALUE_STYLE_VALUE_LANGUAGE;
        struct u8_x11 lang = {};
        for (unsigned i = 0; i < sizeof lang.at; ++i)
            lang.at[i] = byte(r);
        v->language = language_new(lang);
        break;
    }
#endif
    case 39:
        v->kind = VALUE_STYLE_VALUE_MODE_COLOR;
        v->mode_color.first = half(r);
        v->mode_color.second = byte(r) != 0;
        break;
    case 40:
        v->kind = VALUE_STYLE_VALUE_READABLE_INSET;
        v->readable_inset = (int32_t)word(r);
        break;
    default:
        return false;
    }
    return !r->error;
}

static bool read_rule(struct sdui_reader *r, struct style_rule *rule) {
    rule->specificity = half(r);
    rule->order = word(r);
    rule->property.value = half(r);
    uint8_t flags = byte(r);
    if (flags > 15)
        return false;
    rule->selector.hover = flags & 1;
    rule->selector.focus = flags & 2;
    rule->selector.last_child = flags & 4;
    if (flags & 8) {
        rule->selector.attribute.some = true;
        rule->selector.attribute.value.first = half(r);
        rule->selector.attribute.value.second = half(r);
    }
    struct style_operand *op = &rule->operand;
    uint8_t kind = byte(r);
    if (kind == 10) {
        op->kind = STYLE_OPERAND_VAR;
        op->var.token = half(r);
        uint8_t fallback = byte(r);
        op->var.fallback.some = fallback != 0;
        if (fallback)
            TRY(read_value(r, fallback, &op->var.fallback.value));
    } else if (kind == 11) {
        op->kind = STYLE_OPERAND_IMPLIED;
        TRY(read_value(r, byte(r), &op->implied));
    } else {
        op->kind = STYLE_OPERAND_VALUE;
        TRY(read_value(r, kind, &op->value));
    }
    struct core_fault error = {};
    return !r->error && !r->input.length && style_rule_validate(*rule, &error);
}

static bool subscribes(const struct selector *selector, uint32_t input) {
    if (input == 0)
        return selector->hover;
    if (input == 1)
        return selector->focus;
    if (input == 2)
        return selector->last_child;
    return selector->attribute.some && input == 65536u + selector->attribute.value.first;
}

bool sdui_valid_style_ir(struct slice bytes) {
    if (bytes.length < 12 || !slice_starts(bytes, TEXT("SIR1")))
        return false;
    struct sdui_reader r = {.input = slice_from(bytes, 4)};
    uint32_t count = word(&r);
    uint32_t length = word(&r);
    if (length != r.input.length || count > 1024 || count > length / 12)
        return false;
    struct selector *selectors = count ? allocate(count * sizeof *selectors) : nullptr;
    uint64_t prior_rank = 0;
    uint32_t expected = 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint16_t size = half(&r);
        struct sdui_reader record = {.input = take(&r, size)};
        struct style_rule rule = {};
        if (r.error || !read_rule(&record, &rule))
            return false;
        uint64_t rank = (uint64_t)rule.specificity << 32 | rule.order;
        if (rank < prior_rank)
            return false;
        prior_rank = rank;
        struct selector sel = rule.selector;
        expected += sel.hover + sel.focus + sel.last_child + sel.attribute.some;
        selectors[i] = sel;
    }
    // Exact count, strict order and membership prove that the inverse index is complete.
    if (r.input.length != expected * 8)
        return false;
    uint64_t prior_pair = 0;
    for (uint32_t i = 0; i < expected; ++i) {
        uint32_t input = word(&r);
        uint32_t ordinal = word(&r);
        uint64_t pair = (uint64_t)input << 32 | ordinal;
        if ((i && pair <= prior_pair) || ordinal >= count || !subscribes(&selectors[ordinal], input))
            return false;
        prior_pair = pair;
    }
    return true;
}
#endif
