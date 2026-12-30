// scene/src/revision.rs
#include "scene.h"

// revision.rs:17-22
// The position of `name` among the space-separated spellings `all`, ASCII case-insensitively.
struct u32_option scene_spelled(struct slice all, struct slice name) {
    struct slice_list parts = slice_split(all, TEXT(" "));
    for (uint32_t i = 0; i < parts.count; i++) {
        if (slice_equal_ignore_case(parts.at[i], name))
            return (struct u32_option){true, i};
    }
    return (struct u32_option){};
}
