// session/src/startup.rs and session/src/lib.rs engine creation
#ifndef EXACT_SELECTION_SESSION_STARTUP_H
#define EXACT_SELECTION_SESSION_STARTUP_H
#include "session-state.h"

// Compile the app's app.contract into a hostless development engine.
bool session_startup_create(void *context, struct core_engine_core_engine **out,
                            struct slice *error);
bool session_replay_create(void *context, struct core_engine_core_engine **out,
                           struct slice *error);
bool session_admit_hostless_calls(const struct source_map *map, struct slice *error);
struct session_model_options {
    bool verify, offline_images, accounts;
};
bool session_model_links(const struct plan *plan, const struct source_map *map,
                         struct session_model_options options, struct core_plan_links *links,
                         bool *unsupported, struct slice *error);
// Factory over the canonical app directory `app`.
struct session_engine_factory session_startup_factory(struct slice app);
// The session identity derived from the app path.
uint64_t session_startup_identity(struct slice app);
// The session directory `<app>/.exact/<digest>`.
bool session_startup_default_dir(struct slice app, struct slice *out, struct slice *error);
#endif
