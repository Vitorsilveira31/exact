#ifndef COMPILER_WEB_EMIT_EXPR_H
#define COMPILER_WEB_EMIT_EXPR_H
#include "projection.h"

struct web_expr_helpers;
bool web_emit_helpers(struct web_projection *context, struct builder *out, struct slice *error);
void web_emit_languages(const struct web_projection *context, struct u32_set slots, struct builder *out);
bool web_emit_value(struct plan_value value, struct builder *out, struct slice *error);
bool web_emit_expr(struct web_projection *context, struct plan_code code, struct builder *out, struct slice *error);
bool web_emit_native_props(struct web_projection *context, struct plan_code code, struct builder *out,
                           struct slice *error);
bool web_emit_live_dataset(struct web_projection *context, struct plan_code code, uint32_t node, uint32_t value,
                           struct builder *values, struct builder *updates, struct slice guard,
                           struct slice *error);
// Byte offsets are relative to code. The instruction at end belongs to the caller.
bool web_emit_range(struct web_projection *context, struct plan_code code, uint32_t start, uint32_t end,
                    struct builder *out, struct slice *error);
bool web_emit_range_locals(struct web_projection *context, struct plan_code code, uint32_t start,
                           uint32_t end, uint32_t locals, struct builder *out, struct slice *error);
bool web_emit_action_tail(struct web_projection *context, struct plan_code code, uint32_t start,
                          uint32_t end, uint32_t locals, struct builder *out, struct slice *error);
bool web_emit_arguments(struct web_projection *context, struct plan_code code, uint32_t start,
                        uint32_t end, uint32_t locals, uint32_t argc, struct builder *out, struct slice *error);
bool web_emit_format_arguments(struct web_projection *context, struct plan_code code, uint32_t start,
                               uint32_t end, uint32_t locals, uint32_t argc, struct builder *out,
                               struct slice *command, struct slice *error);
bool web_emit_share_arguments(struct web_projection *context, struct plan_code code, uint32_t start,
                              uint32_t end, uint32_t locals, uint32_t argc, struct builder *out,
                              struct slice *error);
#endif
