// engine/core-plan/src/native_tables/rows.rs
#include "../core-plan.h"

#if EXACT_NATIVE && EXACT_SCENE_ADMISSION
// rows.rs:423-429
bool rows_title(const struct properties_properties *props, uint32_t node, struct scene_sides *sides,
                struct slice *error) {
    struct slice_option title = {};
    if (!rows_word(props, GENERATED_PROP_ID_HEAD_TITLE, &title, error))
        return false;
    if (title.some) {
        struct document_title row = document_title_new(node);
        struct document_title_slice_pair value = {row, title.value};
        u64_document_title_slice_pair_map_put(document_title_of_mut(sides), document_title_key(row), value);
    }
    return true;
}
#endif
