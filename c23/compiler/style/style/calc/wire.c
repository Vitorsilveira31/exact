// kernel/style/src/style/calc/wire.rs
#include "../../style.h"

static void wire_node_out(const struct calc_node *n, struct codec_writer *w);

// A sum, product, min or max: its tag, its count, then each child.
static void wire_list_out(uint8_t tag, const struct calc_node_list *c, struct codec_writer *w) {
    codec_writer_u8(w, tag);
    codec_writer_u8(w, (uint8_t)c->count);
    for (uint32_t i = 0; i < c->count; i++)
        wire_node_out(&c->at[i], w);
}

// wire.rs:29-38
void wire_encode(const struct style_style_calc_entry *entry, struct codec_writer *w) {
    switch (entry->kind) {
    case STYLE_STYLE_CALC_ENTRY_TREE:
        wire_node_out(&entry->tree, w);
        break;
    // A text whose `env()` has a fallback, as written
    case STYLE_STYLE_CALC_ENTRY_TEXT:
        codec_writer_u8(w, 9);
        codec_writer_string(w, entry->text.text);
        break;
    }
}

// wire.rs:44-103
static void wire_node_out(const struct calc_node *n, struct codec_writer *w) {
    switch (n->kind) {
    case CALC_NODE_VALUE: {
        codec_writer_u8(w, 0);
        codec_writer_f64(w, n->value.value);
        uint8_t tag = 0;
        switch (n->value.unit.kind) {
        case CALC_UNIT_NUMBER:
            tag = 0;
            break;
        case CALC_UNIT_PERCENT:
            tag = 1;
            break;
        case CALC_UNIT_PX:
            tag = 2;
            break;
        case CALC_UNIT_VIEWPORT:
            tag = 3 + (uint8_t)n->value.unit.viewport;
            break;
        case CALC_UNIT_CONTAINER:
            tag = 13 + (uint8_t)n->value.unit.container;
            break;
        case CALC_UNIT_REM:
            tag = REM;
            break;
        case CALC_UNIT_LH:
            tag = LH;
            break;
        }
        codec_writer_u8(w, tag);
        break;
    }
    case CALC_NODE_ENV:
        codec_writer_u8(w, 1);
        switch (n->env.kind) {
        case ENV_TERM_INPUT:
            UNREACHABLE("binding inputs exist only during linking");
        case ENV_TERM_INLINE:
        case ENV_TERM_BAR:
        case ENV_TERM_KEYBOARD_BOTTOM:
        case ENV_TERM_LOCAL_REGION:
        case ENV_TERM_WINDOW_INSET:
        case ENV_TERM_TITLE_BAR_OR:
            UNREACHABLE("owner expressions travel as authored text");
        case ENV_TERM_INSET:
            codec_writer_u8(w, (uint8_t)n->env.inset);
            break;
        // A local inset (LLP 1123 D5): 4 + edge
        case ENV_TERM_LOCAL:
            codec_writer_u8(w, 4 + (uint8_t)n->env.local);
            break;
        case ENV_TERM_SEGMENT:
            codec_writer_u8(w, 8 + (uint8_t)n->env.segment.first);
            codec_writer_u8(w, n->env.segment.second);
            codec_writer_u8(w, n->env.segment.third);
            break;
        // A layout region's inset (LLP 1123 D10): 16 + region × 4 + edge
        case ENV_TERM_REGION:
            codec_writer_u8(w, 16 + (uint8_t)n->env.region.region * 4 + (uint8_t)n->env.region.edge);
            break;
        case ENV_TERM_TITLE_BAR:
            codec_writer_u8(w, 36 + (uint8_t)n->env.title_bar);
            break;
        }
        break;
    case CALC_NODE_SUM:
        wire_list_out(2, &n->sum, w);
        break;
    case CALC_NODE_PRODUCT:
        wire_list_out(3, &n->product, w);
        break;
    case CALC_NODE_MIN:
        wire_list_out(6, &n->min, w);
        break;
    case CALC_NODE_MAX:
        wire_list_out(7, &n->max, w);
        break;
    case CALC_NODE_NEGATE:
        codec_writer_u8(w, 4);
        wire_node_out(n->negate, w);
        break;
    case CALC_NODE_INVERT:
        codec_writer_u8(w, 5);
        wire_node_out(n->invert, w);
        break;
    case CALC_NODE_CLAMP:
        codec_writer_u8(w, 8);
        for (uint32_t i = 0; i < 3; i++) {
            const struct calc_node_option *a = &n->clamp->at[i];
            wire_optional(a->some ? &a->value : nullptr, w);
        }
        break;
    }
}

// wire.rs:105-113
void wire_optional(const struct calc_node *n, struct codec_writer *w) {
    if (n) {
        codec_writer_u8(w, 1);
        wire_node_out(n, w);
    } else {
        codec_writer_u8(w, 0);
    }
}

// wire.rs:151-154
bool wire_within_author_limits(const struct calc_node *tree) {
    struct size_size_pair authored = wire_authored(tree, true);
    return authored.first <= CALC_MAX_VALUES && authored.second <= STYLE_CALC_MAX_DEPTH;
}

// wire.rs:159-170
struct size_size_pair wire_authored(const struct calc_node *n, bool opened) {
    bool function = n->kind == CALC_NODE_MIN || n->kind == CALC_NODE_MAX || n->kind == CALC_NODE_CLAMP;
    bool product = n->kind == CALC_NODE_PRODUCT;
    size_t values = n->kind == CALC_NODE_VALUE || n->kind == CALC_NODE_ENV;
    size_t deepest = 0;
    struct calc_node_ref_list children = calc_node_children(n);
    for (uint32_t i = 0; i < children.count; i++) {
        const struct calc_node *c = children.at[i];
        struct size_size_pair inner = wire_authored(c, product && c->kind == CALC_NODE_SUM);
        values += inner.first;
        deepest = deepest > inner.second ? deepest : inner.second;
    }
    return (struct size_size_pair){values, deepest + (size_t)(function || opened)};
}
