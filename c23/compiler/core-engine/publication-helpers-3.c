// engine/core-engine/src/publication_helpers.rs
#include "core-engine.h"

#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_IOS)
// publication_helpers.rs:682-702
uint32_t helpers_grouped_edges(uint32_t policy, const struct computed_style *style) {
    const struct {
        uint32_t edge;
        struct style_prop_id width;
        struct style_prop_id border_style;
    } borders[] = {
        {2, STYLE_PROP_ID_BORDER_WIDTH_TOP, STYLE_PROP_ID_BORDER_STYLE_TOP},
        {4, STYLE_PROP_ID_BORDER_WIDTH_BOTTOM, STYLE_PROP_ID_BORDER_STYLE_BOTTOM},
    };
    uint32_t edges = policy;
    for (size_t i = 0; i < sizeof borders / sizeof borders[0]; i++) {
        uint32_t edge = borders[i].edge;
        uint32_t asked = edge << GROUPED_ASKED;
        if (policy & asked) {
            edges &= ~asked;
            if (style && !computed_style_written(style, borders[i].width)
                && !computed_style_written(style, borders[i].border_style))
                edges &= ~edge;
        }
    }
    return edges;
}
#endif
