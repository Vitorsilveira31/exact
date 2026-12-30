#ifndef COMPILER_WEB_MODULES_H
#define COMPILER_WEB_MODULES_H
#include "projection.h"

bool web_modules_prepare(struct web_projection *context, struct slice *error);
bool web_modules_enabled(const struct web_projection *context);
bool web_module_command_answers(const struct web_projection *context);
bool web_app_sources(const struct web_projection *context);
void web_modules_runtime(const struct web_projection *context, struct builder *out);
const struct json *web_module_view(const struct web_projection *context, struct slice tag);
const struct modules_row *web_module_operation(const struct plan *plan, struct slice name);
bool web_module_command(const struct plan *plan, uint32_t id);
bool web_module_call(struct web_projection *context, const struct modules_row *row, struct slice arguments,
                     struct slice signal, struct slice sample, struct builder *out, struct slice *error);
bool web_emit_module_command(struct web_projection *context, struct plan_code code, uint32_t start,
                             uint32_t end, uint32_t locals, struct bytecode_instruction op,
                             struct builder *out, struct slice *error);
void web_module_commands_finish(const struct web_projection *context, struct builder *out);
bool web_module_events(struct web_projection *context,
                       bool (*action)(struct web_projection *, uint32_t, uint32_t, struct slice *,
                                      struct slice *),
                       struct slice *error);
#endif
