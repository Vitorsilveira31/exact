// engine/core-engine/src/development/mod.rs
#pragma once
#include "core-engine.h"

#if EXACT_ENGINE_DEVELOPMENT
struct api_site_option dev_site(struct core_engine_core_engine *self, uint32_t node);
bool dev_locations_read(const struct source_map *map, struct u8_list bytes, struct locations *out,
                        struct slice *error);
bool dev_replace_design_plan(struct core_engine_core_engine *self, struct u8_list bytes, struct slice *error);
bool dev_replay_design_token(struct core_engine_core_engine *self, struct compile_session *session,
                             struct slice name, struct slice value, struct slice_list *out, enum verdict *error);
bool dev_edit_design_token(struct core_engine_core_engine *self, struct slice name, struct slice value,
                           struct answered *out, enum verdict *error);
#endif
