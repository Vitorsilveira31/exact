// engine/core-engine/src/tab_bar.rs
#include "core-engine.h"

#if EXACT_NATIVE && EXACT_TAB_IMAGES
static const struct side *tab_bar_item_table_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_TAB_BAR_ITEM)
            return side;
    }
    UNREACHABLE("TabBarItem side");
}

static const struct side *tab_bar_covered_table_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_COVERED)
            return side;
    }
    UNREACHABLE("Covered side");
}

// tab_bar.rs:382-390
bool tab_bar_owns_image(const struct snapshot_snapshot *scene, uint32_t node, enum native_event kind) {
    if (kind != NATIVE_EVENT_LOAD && kind != NATIVE_EVENT_IMAGE_ERROR)
        return false;
    if (!snapshot_snapshot_row(tab_bar_covered_table_side(), scene, node))
        return false;
    struct u32_option parent = snapshot_snapshot_parent(scene, node);
    return parent.some && snapshot_snapshot_row(tab_bar_item_table_side(), scene, parent.value) != nullptr;
}
#endif
