// kernel/schema/src/scroll_edge.rs
#include "schema.h"

// The text before and after the last ASCII whitespace byte, as `rsplit_once` gives them.
static bool split_last_space(struct slice text, struct slice *before, struct slice *after) {
    for (uint32_t i = text.length; i-- > 0;) {
        if (is_ascii_space((unsigned char)text.at[i])) {
            *before = slice_to(text, i);
            *after = slice_from(text, i + 1);
            return true;
        }
    }
    return false;
}

// scroll_edge.rs:7-31
struct u16_option scroll_edge_effect_parse_style(struct slice text) {
    struct scroll_edge_effect_option uniform = scroll_edge_effect_from_name(slice_trim(text));
    if (uniform.some)
        return (struct u16_option){true, (uint16_t)uniform.value};
    uint8_t soft = 0, hard = 0, automatic = 0;
    struct slice_list items = slice_split(text, TEXT(","));
    for (uint32_t i = 0; i < items.count; i++) {
        struct slice names, word;
        if (!split_last_space(slice_trim(items.at[i]), &names, &word))
            return (struct u16_option){};
        struct u8_option bits = safe_area_edges_bits(names);
        if (!bits.some)
            return (struct u16_option){};
        if (bits.value == 0 || ((soft | hard | automatic) & bits.value) != 0)
            return (struct u16_option){};
        struct scroll_edge_effect_option effect = scroll_edge_effect_from_name(word);
        if (!effect.some)
            return (struct u16_option){};
        switch (effect.value) {
        case SCROLL_EDGE_EFFECT_AUTOMATIC:
            automatic |= bits.value;
            break;
        case SCROLL_EDGE_EFFECT_SOFT:
            soft |= bits.value;
            break;
        case SCROLL_EDGE_EFFECT_HARD:
            hard |= bits.value;
            break;
        case SCROLL_EDGE_EFFECT_NONE:
            return (struct u16_option){};
        }
    }
    uint8_t logical = safe_area_edges_keyword_bits(SAFE_AREA_EDGES_START)
                      | safe_area_edges_keyword_bits(SAFE_AREA_EDGES_END);
    uint8_t sides = safe_area_edges_keyword_bits(SAFE_AREA_EDGES_LEFT)
                    | safe_area_edges_keyword_bits(SAFE_AREA_EDGES_RIGHT);
    if ((automatic & logical) != 0 && ((soft | hard) & sides) != 0)
        return (struct u16_option){};
    return (struct u16_option){true, (uint16_t)((soft << 2) | (hard << 8))};
}
