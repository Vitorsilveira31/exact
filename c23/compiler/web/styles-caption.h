#ifndef COMPILER_WEB_STYLES_CAPTION_H
#define COMPILER_WEB_STYLES_CAPTION_H
#include "projection.h"

enum web_caption_kind {
    WEB_CAPTION_NONE, WEB_CAPTION_TEXT, WEB_CAPTION_NATIVE, WEB_CAPTION_ROW, WEB_CAPTION_COLUMN,
    WEB_CAPTION_TURNING
};

struct web_caption {
    enum web_caption_kind kind;
    bool aligned;
};

struct web_caption web_button_caption(const struct web_projection *context, const struct nodes_row *node);
struct slice web_caption_side(struct web_caption caption);
struct slice web_caption_place(struct web_caption caption, enum generated_style_id id, struct slice text,
                               struct builder *extra);
#endif
