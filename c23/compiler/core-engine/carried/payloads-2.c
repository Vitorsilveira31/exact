// engine/core-engine/src/carried/payloads.rs
#include "../core-engine.h"

#if EXACT_NATIVE && EXACT_CANVAS_IMAGES && EXACT_VIDEO_POSTER
// The side of the image source table, as `publication_insert` takes it with the row.
static const struct side *image_source_table_side(void) {
    EACH_SIDE(side)
    if (side->table == SCENE_TABLE_IMAGE_SOURCE)
        return side;
    UNREACHABLE("scene table without a side");
}

// The side of the image style table, as `publication_side` takes it with the row.
static const struct side *image_style_table_side(void) {
    EACH_SIDE(side)
    if (side->table == SCENE_TABLE_IMAGE_STYLE)
        return side;
    UNREACHABLE("scene table without a side");
}

// A poster is an image of its video's node, so the host loads and keeps it as any other.
// payloads.rs:184-210
bool payloads_publish_poster(struct scene_sides *sides, uint32_t node,
                             const struct properties_properties *properties, uint32_t fit,
                             struct core_fault *error) {
    struct set *set = properties_properties_carried(properties);
    if (!set)
        return true;
    const struct scene_delta_text *text = carried_column_text(set, GENERATED_PROP_ID_POSTER);
    if (!text)
        return true;
    struct slice source = {};
    TRY(scene_delta_text_try_string(text, &source, error));
    if (source.length == 0)
        return true;
    bool remote = slice_starts(source, TEXT("https://")) || slice_starts(source, TEXT("http://"));
    struct image_source row = image_source_new(node, (uint32_t)!remote);
    publication_insert(image_source_table_side(), sides, &row, source);
    struct image_style_option style =
        image_style_for_image(node, fit, 0, (struct u32_x2_option){}, 0, 0, (struct u32_x3_list){});
    if (style.some)
        publication_side(image_style_table_side(), sides, &style.value);
    return true;
}
#endif
