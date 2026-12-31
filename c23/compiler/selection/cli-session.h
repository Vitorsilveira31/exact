// session/src/cli.rs and session/src/client.rs: the resident-session verbs over its socket
#ifndef EXACT_SELECTION_CLI_SESSION_H
#define EXACT_SELECTION_CLI_SESSION_H
#include "cli-op.h"
#include "cli-table.h"

struct cli_session_params {
    struct slice cwd;
    const struct cli_op_spec *op;
    bool has_host;
    struct slice host;
    bool has_target;
    struct slice target;
    struct json args; // the parsed named arguments
    struct slice_list argv;
};

// Dispatches checkpoint, handles, close, requests, answer, wait, press, type, back,
// show, scroll and clock to the resident session of the app in `cwd`.
struct cli_outcome cli_session_run(const struct cli_session_params *params);
#endif
