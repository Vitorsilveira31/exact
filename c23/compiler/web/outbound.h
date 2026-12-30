#ifndef COMPILER_WEB_OUTBOUND_H
#define COMPILER_WEB_OUTBOUND_H
#include "projection.h"

bool web_outbound_command(struct web_projection *context, struct bytecode_instruction command);
bool web_emit_outbound(struct web_projection *context, struct plan_code code, uint32_t start,
                       uint32_t end, uint32_t locals, struct bytecode_instruction command,
                       struct builder *out, struct slice *error);
void web_outbound_finish(struct web_projection *context, struct builder *out);
bool web_outbound_runtime(struct web_projection *context, struct builder *out, struct slice *error);
bool web_outbound_skipped(const struct plan *plan, struct plan_code code, size_t pc);
#endif
