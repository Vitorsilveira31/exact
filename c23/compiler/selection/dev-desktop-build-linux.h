// cli/src/ops/linux.rs: preparation of a plain Linux development app.
#ifndef EXACT_SELECTION_DEV_DESKTOP_BUILD_LINUX_H
#define EXACT_SELECTION_DEV_DESKTOP_BUILD_LINUX_H
#include "cli-session.h"

struct dev_desktop_linux_product {
    struct slice directory;
    struct slice executable;
    struct slice package;
};

// Builds a Rust-runner-compatible app.exact for the admitted plain-v2 subset.
// The returned files live under target/exact-linux/dev and belong to the caller's arena.
bool dev_desktop_linux_build(const struct cli_session_params *params,
                             struct dev_desktop_linux_product *out, struct slice *error);
#endif
