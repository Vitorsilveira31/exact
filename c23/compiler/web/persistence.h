#ifndef COMPILER_WEB_PERSISTENCE_H
#define COMPILER_WEB_PERSISTENCE_H
#include "output.h"

struct web_projection;
bool web_settings_validate(const struct manifest *manifest, const struct plan *plan, struct slice *error);
bool web_persisted_field(const struct plan *plan, uint32_t site);
struct u32_set web_persistence_slots(const struct plan *plan);
bool web_persistence_runtime(struct web_projection *context, struct u32_set slots, struct u32_set *checks,
                             struct builder *out, struct slice *error);
#endif
