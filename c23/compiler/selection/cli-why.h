// cli/src/build_why.rs and web/src/build_record.rs (the build-record branch of `exact why`)
#ifndef EXACT_SELECTION_CLI_WHY_H
#define EXACT_SELECTION_CLI_WHY_H
#include "cli-op.h"

// The build-record and macOS publication branches of `exact why`. The caller only
// dispatches path-like subjects and `macos/publication` here; every other subject
// belongs to the session, which is not ported yet.
struct cli_outcome cli_why_run(bool has_target, struct slice target);
#endif
