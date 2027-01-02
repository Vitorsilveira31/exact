// session/verify/src/replay.rs; restart and stale-capability replay contracts.
#ifndef EXACT_SELECTION_VERIFY_RESTART_REPLAY_H
#define EXACT_SELECTION_VERIFY_RESTART_REPLAY_H

#include "../session-wire.h"

struct verify_restart_outcome {
    struct slice error;
    struct slice violation;
};

// Starts a distinct session, restores its initial checkpoint between opens, then answers
// through the session protocol with the capability captured before restoration.
bool verify_restart_replay(struct slice app, struct slice older_url, struct slice newer_url,
                           struct slice target, uint64_t ticket, struct api_reply reply,
                           struct verify_restart_outcome *out);

#endif
