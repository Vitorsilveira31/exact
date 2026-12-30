// sdui/host/src/leaf_scene.rs
#ifndef COMPILER_SDUI_LEAF_H
#define COMPILER_SDUI_LEAF_H
#include "codec.h"

enum { SDUI_LEAF_BOLD = 1, SDUI_LEAF_CENTERED = 2 };
struct sdui_text_run {
    float x, y, width, height, font;
    uint8_t flags;
    struct slice text;
};
LIST(sdui_text_runs, struct sdui_text_run);

struct sdui_leaf {
    float width, height;
    struct slice vector;
    struct sdui_text_runs runs;
};

int32_t sdui_encode_sdv1(const struct sdui_leaf *scene, struct u8_list *out);
int32_t sdui_decode_sdv1(struct slice bytes, struct sdui_leaf *out);
int32_t sdui_lower_leaf(const struct sdui_node *node, float font, struct u8_list *out);
#endif
