// session/src/serve.rs and the `--session` entry of session/src/lib.rs
#ifndef EXACT_SELECTION_SESSION_SERVE_H
#define EXACT_SELECTION_SESSION_SERVE_H
#include "session-state.h"

// Run the resident session for `app` keeping its state under `dir`. Prints ready, attached or
// refused and runs until a client closes it.
int session_serve_main(struct slice app, struct slice dir, bool deferred);
int session_serve_replay(struct slice app, struct slice dir);
#endif
