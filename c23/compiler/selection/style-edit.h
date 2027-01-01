// session/src/edit.rs: checked style source edits
#ifndef EXACT_SELECTION_STYLE_EDIT_H
#define EXACT_SELECTION_STYLE_EDIT_H
#include "../lower/lower.h"

struct advanced_style_edit_location {
    bool found;
    bool remove;
    uint32_t start;
    uint32_t end;
    struct slice was;
    struct slice written;
    struct slice after_text;
    struct slice message;
};

struct advanced_style_edit_location style_edit_locate(struct slice source, struct slice test_id,
                                                      struct slice property, struct slice value,
                                                      bool remove);
struct advanced_style_edit_location style_edit_selected(struct slice source, struct slice test_id,
                                                        struct slice property, struct slice value,
                                                        bool remove, uint32_t start, uint32_t end);

#endif
