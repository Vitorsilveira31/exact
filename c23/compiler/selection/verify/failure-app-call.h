// session/verify/src/failure_replay.rs; Contract test generation for app-call evidence.
#ifndef EXACT_SELECTION_VERIFY_FAILURE_APP_CALL_H
#define EXACT_SELECTION_VERIFY_FAILURE_APP_CALL_H

#include "failure-candidate.h"

struct verify_app;

// Runs the authored `fail call` fixture. The caller must first verify the
// candidate's base, release identity, and post-failure key in a fresh engine.
static struct verify_failure_replay_result
verify_failure_app_call_fixture(struct verify_app *app,
                                const struct verify_candidate *candidate,
                                struct core_engine_core_engine *engine,
                                struct slice witness);

#endif
