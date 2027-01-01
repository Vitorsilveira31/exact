// engine/core-engine/src/development/mod.rs
#ifndef COMPILER_ENGINE_DEVELOPMENT_SCENE_H
#define COMPILER_ENGINE_DEVELOPMENT_SCENE_H
#include "core-engine.h"

#if EXACT_ENGINE_DEVELOPMENT
bool dev_walked(struct state_session *session, struct publication_state *view, const struct dev_state *dev,
                struct scene_tables *out, struct slice *error);
bool dev_walk(struct core_engine_core_engine *self, struct scene_tables_option *out, struct slice *error);
void dev_hide_names(struct core_engine_core_engine *self, struct scene_tables *tables);
bool dev_read_scene(struct core_engine_core_engine *self, struct snapshot_snapshot *out, struct slice *error);
bool dev_read_scene_raw(struct core_engine_core_engine *self, struct snapshot_snapshot *out, struct slice *error);
#endif
#endif
