#ifndef COMPILER_WEB_DIALOGS_H
#define COMPILER_WEB_DIALOGS_H
#include "output.h"

struct web_projection;
struct web_dialogs {
    bool alert, hidden, bound, commands, closing, mounted, ordered;
    bool pending, pending_prevent, pending_stop;
    uint32_t handler, view;
    struct u32_u32_map *cold_ids;
};

bool web_dialog_check(struct web_projection *context, uint32_t site, struct slice *error);
bool web_dialog_attribute(struct web_projection *context, uint32_t site, enum generated_prop_id prop,
                          struct slice name);
bool web_dialog_binding(struct web_projection *context, uint32_t site, uint32_t node,
                        const struct bindings_row *binding, struct slice guard, struct builder *values,
                        struct builder *updates, bool *handled, struct slice *error);
void web_dialog_node(struct web_projection *context, uint32_t site, struct slice tag, struct slice role);
bool web_dialog_listener(struct web_projection *context, const struct handlers_row *handler, uint32_t node,
                         struct builder *out, bool *handled, struct slice *error);
bool web_dialog_command(struct web_projection *context, struct bytecode_instruction command);
bool web_emit_dialog_command(struct web_projection *context, struct plan_code code, uint32_t start,
                             uint32_t end, uint32_t locals, struct bytecode_instruction command,
                             struct builder *out, struct slice *error);
void web_dialog_commit(struct web_projection *context, struct builder *out);
void web_dialog_finish(struct web_projection *context, struct builder *out);
void web_dialog_runtime(struct web_projection *context, struct builder *out);
void web_dialog_enter(struct web_projection *context, struct builder *out);
#endif
