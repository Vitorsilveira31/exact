// host/macos/src/build.rs and publish.rs: stamp an app from the dynamic dev host.
#ifndef EXACT_SELECTION_DEV_APPLE_BUILD_H
#define EXACT_SELECTION_DEV_APPLE_BUILD_H
#include "cli-session.h"

struct dev_apple_macos_product {
    struct slice bundle, executable, identifier;
};

bool dev_apple_build_macos(const struct cli_session_params *params, uint64_t generation,
                           struct dev_apple_macos_product *product, struct slice *error);
bool dev_apple_macos_template(struct slice app, struct slice *bundle, struct slice *error);
#endif
