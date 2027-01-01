// cli/src/ops/windows.rs: preparation of an app.exact verified by an installed runner.
#ifndef EXACT_SELECTION_DEV_DESKTOP_BUILD_WINDOWS_H
#define EXACT_SELECTION_DEV_DESKTOP_BUILD_WINDOWS_H
#include "cli-session.h"

struct dev_desktop_windows_product {
    struct slice directory;
    struct slice executable;
    struct slice package;
};

// The installed Windows runner chooses the provider by accepting or refusing the package.
bool dev_desktop_windows_build(const struct cli_session_params *params,
                               struct dev_desktop_windows_product *out, struct slice *error);
#endif
