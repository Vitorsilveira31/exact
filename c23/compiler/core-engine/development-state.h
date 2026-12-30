// engine/core-engine/src/development/mod.rs
#pragma once
#include "core-engine.h"

#if EXACT_ENGINE_DEVELOPMENT
struct dev_state dev_state_new(struct locations *locations, struct api_viewport viewport);
struct api_viewport dev_current_viewport(const struct core_engine_core_engine *self);
void dev_state_opened(struct dev_state *dev);
bool dev_install_state(struct core_engine_core_engine *self, const struct dev_state *app, bool authored,
                       struct unlaid_list unlaid, struct slice *error);
#endif
