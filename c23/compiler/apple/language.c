// apple/src/language.rs
#include "apple.h"
#include "../base/host.h"

#if EXACT_TEXT_LANGUAGE || (EXACT_MACOS && !(EXACT_CORE_PRODUCT || EXACT_NO_SCENE_COLOURS))
// The generated header's `ExactTextLanguage` has this layout.
static_assert(sizeof(struct scene_text_language) == 12 && offsetof(struct scene_text_language, node) == 0);

// The side of the text language rows: one table of the scene, keyed by node.
static const struct side *text_language_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_TEXT_LANGUAGE)
            return side;
    }
    UNREACHABLE("scene table without a side");
}

// language.rs:11-26
const uint8_t *exact_snapshot_text_language(const void *snapshot, uint32_t node, size_t *count) {
    HOST_CALL;
    const struct snapshot_snapshot *scene = &((const struct snapshot_held *)snapshot)->scene;
    const struct side *side = text_language_side();
    const struct side_map *rows = snapshot_snapshot_rows(side, scene);
    uint32_t i = side_find(side, rows, node);
    struct slice tag = i == NONE ? (struct slice){} : *side_entry_text(side, rows, i);
    *count = tag.length;
    return tag.length ? (const uint8_t *)tag.at : nullptr;
}

// language.rs:35-42
const struct scene_text_language *exact_revision_text_languages(const void *revision, size_t *count) {
    HOST_CALL;
    const struct scene_revision *rows = revision;
    *count = rows->text_languages.count;
    return rows->text_languages.at;
}
#endif
