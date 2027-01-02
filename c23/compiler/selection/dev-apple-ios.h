// cli/src/ops/dev/ios.rs and apple/stamp/src/stamp.rs: offline iOS development staging.
#ifndef EXACT_SELECTION_DEV_APPLE_IOS_H
#define EXACT_SELECTION_DEV_APPLE_IOS_H
#include "cli-session.h"

struct dev_apple_ios_product {
    struct slice bundle, executable, identifier;
};

bool dev_apple_build_ios(const struct cli_session_params *params, uint64_t generation,
                         struct dev_apple_ios_product *product, struct slice *error);

#endif
