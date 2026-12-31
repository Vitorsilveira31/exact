// cli/src/parse.rs and cli/src/ops: the command line parser and the built-in verbs
#ifndef EXACT_SELECTION_CLI_BUILTIN_H
#define EXACT_SELECTION_CLI_BUILTIN_H
#include "cli-op.h"
#include "cli-table.h"

// Whether the command line names one of the built-in verbs this module answers
// (or no verb at all), so main does not take it for the compiler's own surface.
bool cli_builtin_wants(int argc, char **argv);
int cli_builtin_run(int argc, char **argv);
#endif
