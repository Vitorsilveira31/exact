#ifndef COMPILER_WEB_COMMANDS_H
#define COMPILER_WEB_COMMANDS_H
#include "output.h"

struct web_projection;
struct web_commands {
    bool root_font, haptic, locale, sound, loops, all_sounds;
    bool still, motion_result, selection_result, result_frames, retain_focus;
    struct slice scheme_cookie, scheme_path;
    struct slice_set played;
};

bool web_page_command(struct slice name);
bool web_emit_page_command(struct web_projection *context, struct plan_code code, uint32_t start,
                           uint32_t locals, struct bytecode_instruction_list ops, uint32_t at,
                           struct builder *out, struct slice *error);
bool web_commands_runtime(struct web_projection *context, struct builder *out, struct slice *error);
void web_scheme_head(const struct web_commands *commands, struct builder *out);
#endif
