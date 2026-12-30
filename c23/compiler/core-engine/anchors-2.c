// engine/core-engine/src/anchors.rs
#include "core-engine.h"

#if EXACT_ANDROID_CANVAS && EXACT_POPOVER_ANCHOR
// The physical side of a popover side word, 0 when the word names none.
static uint32_t anchors_side(struct slice word, bool rtl) {
    struct u32_option popover = paint_popover_side(word);
    return paint_physical_side(popover.some ? popover.value : 0, rtl);
}

// anchors.rs:54-63
// `position-area` as a number for a host that places its own window: the physical side of the
// box, 1 to 4 for top, bottom, left and right, or 0 to lie over it. The next three bits hold the
// side toward which the popover extends from the opposite edge, or that side plus 4 in a corner.
uint32_t anchors_area(struct slice words, bool rtl) {
    struct slice first, cross;
    if (!slice_split_once(words, TEXT(" "), &first, &cross)) {
        first = words;
        cross = TEXT("span-all");
    }
    uint32_t cross_bits;
    struct slice toward;
    if (slice_strip_prefix(cross, TEXT("span-"), &toward))
        cross_bits = anchors_side(toward, rtl);
    else
        cross_bits = 4 + anchors_side(cross, rtl);
    return anchors_side(first, rtl) | (cross_bits << 3);
}
#endif
