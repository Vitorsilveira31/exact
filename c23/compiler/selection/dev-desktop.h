// cli/src/ops/linux.rs and cli/src/ops/windows.rs: the desktop development boundary.
#ifndef EXACT_SELECTION_DEV_DESKTOP_H
#define EXACT_SELECTION_DEV_DESKTOP_H
#include "cli-session.h"

// Runs the desktop development workflow for `linux` or `windows`.
// `error` is an arena-owned diagnostic message when the operation is refused.
bool dev_desktop_run(const struct cli_session_params *params, struct slice platform,
                     struct slice *error);

// Interactive front ends should map these keys to reload, once and stop.
// The adapter does not consume stdin; its caller owns terminal mode and hotkeys.
enum dev_desktop_action {
    DEV_DESKTOP_RELOAD,
    DEV_DESKTOP_ONCE,
    DEV_DESKTOP_STOP,
};
#endif
