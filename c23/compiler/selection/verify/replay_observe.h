// session/verify/src/replay.rs::observe over the independent session client.
#ifndef EXACT_C23_VERIFY_REPLAY_OBSERVE_H
#define EXACT_C23_VERIFY_REPLAY_OBSERVE_H
#include "../cli-session-internal.h"
#include "urls-observation.h"

struct plan;
struct scene_revision;
struct verify_observed;

// Decode the full serde representation of exact_scene::Revision returned in
// Answer::Revision(Ok(Some(revision))). A header-only answer is not sufficient.
typedef bool (*verify_replay_revision_decode_fn)(const struct json *revision,
                                                 struct scene_revision *out,
                                                 struct slice *error);

// The client must already have replayed and settled the path. A missing/failed scene read is
// represented by out->unread and still gets the key.rs unread projection.
bool verify_replay_client_observe(struct session_client *client, const struct plan *plan,
                                  verify_replay_revision_decode_fn decode_revision,
                                  struct verify_observed *out, struct slice *error);

// URL replay's stable provider API. `client` is already at the state reached by its
// independently replayed path. Refuse, rather than invent a key, if any required read is absent.
bool verify_url_session_observe(struct session_client *client, struct verify_app *app,
                                struct verify_url_session_observation *out,
                                struct slice *error);
#endif
