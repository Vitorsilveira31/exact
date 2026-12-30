// kernel/style/src/style/sides.rs
#include "../style.h"

static bool sides_is_padding(enum generated_style_id id);

// sides.rs:21-23
// Physical and logical edges that contribute to the content inset, excluding scroll padding.
static bool sides_is_padding(enum generated_style_id id) {
    return id == GENERATED_STYLE_ID_PADDING_TOP || id == GENERATED_STYLE_ID_PADDING_RIGHT
           || id == GENERATED_STYLE_ID_PADDING_BOTTOM || id == GENERATED_STYLE_ID_PADDING_LEFT
           || id == GENERATED_STYLE_ID_PADDING_INLINE_START || id == GENERATED_STYLE_ID_PADDING_INLINE_END;
}
