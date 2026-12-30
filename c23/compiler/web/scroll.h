#ifndef COMPILER_WEB_SCROLL_H
#define COMPILER_WEB_SCROLL_H
#include "output.h"

struct web_projection;
struct web_scroll {
    struct u32_set contained_lists;
    bool pending, seek, reveal, by, checked, list_keys;
    bool focus, blur, select_text, picker, selection, fields, moves;
    bool geometry, metrics, range, lang, offsets;
    bool popover, context_popover, context_selection;
    bool fullscreen, page_fullscreen, exit_fullscreen;
};

bool web_scroll_offset(enum generated_prop_id prop);
void web_context_popovers(struct web_projection *context);
bool web_scroll_offsets(const struct plan *plan);
bool web_scroll_seeks(struct web_projection *context);
bool web_scroll_node(struct web_projection *context, uint32_t site, struct slice *error);
bool web_scroll_command(struct web_projection *context, struct bytecode_instruction command);
bool web_emit_scroll_command(struct web_projection *context, struct plan_code code, uint32_t start,
                             uint32_t end, uint32_t locals, struct bytecode_instruction command,
                             struct builder *out, struct slice *error);
bool web_motion_target(struct web_projection *context, struct slice args, struct slice *error);
bool web_scroll_visits(const struct web_projection *context);
bool web_scroll_runtime(struct web_projection *context, struct builder *out, struct slice *error);
#endif
