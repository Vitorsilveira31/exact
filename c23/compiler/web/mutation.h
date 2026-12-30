#ifndef COMPILER_WEB_MUTATION_H
#define COMPILER_WEB_MUTATION_H
#include "projection.h"

bool web_mutation_prepare(struct web_projection *context, struct u32_set *writable,
                          bool (*action)(struct web_projection *, uint32_t, uint32_t, struct slice *,
                                         struct slice *),
                          struct builder *helpers, struct slice *error);
bool web_mutation_send(struct web_projection *context, struct plan_code code, uint32_t start, uint32_t end,
                       uint32_t locals, struct bytecode_instruction op, struct builder *out,
                       struct slice *error);
bool web_mutation_store(struct web_projection *context, uint32_t slot, struct builder *out,
                        struct slice *error);
bool web_mutation_mount(struct web_projection *context,
                        bool (*action)(struct web_projection *, uint32_t, uint32_t, struct slice *,
                                       struct slice *),
                        struct builder *out, struct slice *error);
void web_mutation_release(const struct plan *plan, struct builder *out);
#endif
