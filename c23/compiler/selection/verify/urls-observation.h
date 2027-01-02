// Independent session observation consumed by the URL counterexample replay.
#ifndef EXACT_SELECTION_VERIFY_URLS_OBSERVATION_H
#define EXACT_SELECTION_VERIFY_URLS_OBSERVATION_H
#include "urls.h"

struct session_client;
struct verify_app;

struct verify_url_session_observation {
    struct slice url;
    uint64_t key;
};

// Implemented by replay.c from replies to this independent session. The key must be computed
// from the session observation, not by driving a verifier engine locally. Match replay.rs:
// URL, shown-scene snapshot, committed writes, outstanding work, and the app's router.
// The provider must refuse if it cannot read a complete observation.
bool verify_url_session_observe(struct session_client *client, struct verify_app *app,
                                struct verify_url_session_observation *out,
                                struct slice *error);

#endif
