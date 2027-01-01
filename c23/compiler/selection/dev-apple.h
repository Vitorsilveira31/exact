// cli/src/ops/dev.rs and dev/ios.rs: Apple development builds and launches.
#ifndef EXACT_SELECTION_DEV_APPLE_H
#define EXACT_SELECTION_DEV_APPLE_H
#include "cli-session.h"

enum dev_apple_key {
    DEV_APPLE_RELOAD,
    DEV_APPLE_ONCE,
    DEV_APPLE_QUIT,
};

struct dev_apple_session;

bool dev_apple_run(const struct cli_session_params *params, struct slice platform,
                  struct slice *error);
bool dev_apple_key_run(const struct cli_session_params *params, struct slice platform,
                       enum dev_apple_key key, struct slice *error);
bool dev_apple_select_simulator(const struct cli_session_params *params, struct slice *udid,
                                struct slice *error);
struct dev_apple_session *dev_apple_session_open(const struct cli_session_params *params,
                                                 struct slice platform, struct slice *error);
bool dev_apple_session_select_simulator(struct dev_apple_session *session, struct slice *udid,
                                        struct slice *error);
bool dev_apple_session_start(struct dev_apple_session *session, struct slice *error);
bool dev_apple_session_reload(struct dev_apple_session *session, struct slice *error);
bool dev_apple_session_logs(struct dev_apple_session *session, struct slice *logs,
                            struct slice *error);
bool dev_apple_session_end(struct dev_apple_session *session, struct slice *error);
bool dev_apple_session_key_run(struct dev_apple_session *session, enum dev_apple_key key,
                               struct slice *error);
#endif
