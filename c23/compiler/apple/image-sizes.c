// apple/src/image_sizes.rs
#include "apple.h"

#if EXACT_CANVAS_IMAGES
// image_sizes.rs:9-44
bool image_sizes_decode_image_sizes(const struct natural_image_size *records, size_t n, const uint8_t *arena,
                                    size_t len, struct image_size_list *out, struct slice *error) {
    if (!records || (!arena && len != 0)) {
        *error = TEXT("image size records and source arena must be present; report the shown source");
        return false;
    }
    const char *bytes = len ? (const char *)arena : "";
    struct image_size_list decoded = {};
    for (size_t i = 0; i < n; i++) {
        const struct natural_image_size *r = &records[i];
        // The source is the arena's bytes from `source_offset`, `source_count` long, and must be UTF-8.
        if (r->source_offset > len || r->source_count > len - r->source_offset
            || !text_is_utf8((struct slice){bytes + r->source_offset, r->source_count})) {
            *error = TEXT("image size source is outside its UTF-8 arena; report the shown source");
            return false;
        }
        struct image_size item = {
            .session = r->session,
            .revision = r->revision,
            .node = r->node,
            .generation = r->generation,
            .source = slice_copy((struct slice){bytes + r->source_offset, r->source_count}),
            .width = r->width,
            .height = r->height,
        };
        PUSH(&decoded, item);
    }
    *out = decoded;
    return true;
}
#endif
