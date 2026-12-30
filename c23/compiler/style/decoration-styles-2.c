// kernel/style/src/decoration_styles.rs
#include "style.h"

#if STYLE_DECORATION_TABLES
// decoration_styles.rs:44-46
struct slice_list style_table_names(const struct style_table *self) {
    struct slice_list out = {};
    EACH (entry, self->value)
        PUSH(&out, entry->key);
    return out;
}
#endif
