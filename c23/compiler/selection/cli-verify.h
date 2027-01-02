// cli/src/ops/verify.rs and session/verify: hostless `exact verify`.
#ifndef EXACT_SELECTION_CLI_VERIFY_H
#define EXACT_SELECTION_CLI_VERIFY_H
#include "cli-op.h"
#include "cli-session.h"

struct cli_outcome cli_verify_run(const struct cli_session_params *params);
void cli_verify_replay_next(struct cli_outcome *out);
#endif
