// session/src/startup.rs and session/src/lib.rs engine creation
#ifndef EXACT_SELECTION_SESSION_STARTUP_H
#define EXACT_SELECTION_SESSION_STARTUP_H
#include "session-state.h"

// Compile the app's app.contract into a hostless development engine.
bool session_startup_create(void *context, struct core_engine_core_engine **out,
                            struct slice *error);
// Factory over the canonical app directory `app`.
struct session_engine_factory session_startup_factory(struct slice app);
// The session identity derived from the app path.
uint64_t session_startup_identity(struct slice app);
// The session directory `<app>/.exact/<digest>`.
bool session_startup_default_dir(struct slice app, struct slice *out, struct slice *error);
#endif
