#ifndef COMPILER_WEB_READER_LAYOUT_H
#define COMPILER_WEB_READER_LAYOUT_H
#include "../markdown/markdown.h"

struct reader_markers {
    bool inside, outside;
};

struct reader_layout {
    struct builder *out;
    struct reader_markers markers;
    void *context;
    bool atom_press, structured;
    bool (*link)(void *context, struct slice raw, struct slice *href, bool *external, struct slice *error);
};

void web_escape(struct builder *out, struct slice value);
void web_attribute(struct builder *out, struct slice name, struct slice value);
bool web_reader_layout(struct reader_layout *layout, struct markdown_pieces_piece_list runs,
                       struct style_paragraph_list blocks, bool align, struct slice *error);

// web/src/live_reader.rs. A negative press offset disables pressable atom labels.
struct reader_wire {
    struct builder out;
    int32_t press;
    bool mapped, links, field;
};

void web_reader_run(struct reader_wire *wire, const struct markdown_pieces_piece *piece);
struct slice web_reader_stream(struct reader_wire *wire, struct markdown_pieces_piece_list pieces,
                               struct style_paragraph_list blocks, bool nested);
#endif
