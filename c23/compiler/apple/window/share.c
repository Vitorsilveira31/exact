// apple/src/window/share.rs
#include "../apple.h"

// Push each character of `text` as a pair of `kind` and its code point.
static void share_push_chars(struct u32_u32_pair_list *parts, uint32_t kind, struct slice text) {
    for (uint32_t i = 0; i < text.length;) {
        uint32_t c = next_code_point(text, &i);
        PUSH(parts, {kind, c});
    }
}

// Keep a node's full width, including node zero. The finish word is the
// only one that can present a picker (LLP 1258.001 D3).
// share.rs:5-21
struct u32_u32_pair share_encode(struct share_request_u32 request, struct u32_u32_pair_list *parts) {
    if (request.url.some && slice_equal(request.url.value, TEXT("")))
        return (struct u32_u32_pair){15, 0};
    struct u32_u32_pair start =
        request.origin.some ? (struct u32_u32_pair){10, request.origin.value} : (struct u32_u32_pair){53, 0};
    share_push_chars(parts, 11, request.title);
    share_push_chars(parts, 12, request.text);
#if !EXACT_CORE_PRODUCT || EXACT_SHARE_HTML
    share_push_chars(parts, 83, request.html);
#endif
    if (request.url.some)
        share_push_chars(parts, 13, request.url.value);
    EACH (node, request.pictures) {
        PUSH(parts, {14, *node});
    }
    PUSH(parts, {15, 1});
    return start;
}
