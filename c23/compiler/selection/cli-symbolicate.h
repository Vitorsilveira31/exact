// cli/src/ops/release.rs: offline release fault symbolication.
#ifndef EXACT_SELECTION_CLI_SYMBOLICATE_H
#define EXACT_SELECTION_CLI_SYMBOLICATE_H
#include "cli-session.h"

struct cli_outcome cli_symbolicate(const struct cli_session_params *params);
#endif
