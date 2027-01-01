// engine/core-engine/src/development/mod.rs failure_read and pending_more
#ifndef EXACT_CORE_ENGINE_DEVELOPMENT_VERIFY_H
#define EXACT_CORE_ENGINE_DEVELOPMENT_VERIFY_H
#include "core-engine.h"

bool core_engine_core_engine_pending_more(struct core_engine_core_engine *self, struct slice name);
bool core_engine_core_engine_failure_read(struct core_engine_core_engine *self,
                                          const struct u32_list *visible,
                                          struct u32_option resource, struct u32_option mutation,
                                          bool *out, struct slice *error);
#endif
