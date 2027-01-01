// cli/src/ops/dev.rs and dev/{server,watch,terminal}.rs: the `exact dev` command.
#ifndef EXACT_SELECTION_CLI_DEV_H
#define EXACT_SELECTION_CLI_DEV_H
#include "cli-op.h"
#include "cli-session.h"

struct cli_outcome cli_dev_run(const struct cli_session_params *params);
#endif
