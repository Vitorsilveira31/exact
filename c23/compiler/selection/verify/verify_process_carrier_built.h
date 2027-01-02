// engine/carrier/src/build.rs::built without process ownership.
#ifndef EXACT_SELECTION_VERIFY_PROCESS_CARRIER_BUILT_H
#define EXACT_SELECTION_VERIFY_PROCESS_CARRIER_BUILT_H

#include "../../base/common.h"

enum verify_carrier_build_kind {
    VERIFY_CARRIER_NO_MODULE,
    VERIFY_CARRIER_BUILT,
    VERIFY_CARRIER_NO_APP,
};

struct verify_carrier_build_result {
    enum verify_carrier_build_kind kind;
    struct slice executable;
    struct slice refusal;
};

// NO_MODULE means app/data/Cargo.toml is absent. A selected module that cannot be
// read, resolved, locked or built is NO_APP. Success returns an executable path;
// the caller starts it through the independent POSIX process adapter.
// Calling this function may invoke Cargo and compile trusted app Rust sources.
struct verify_carrier_build_result verify_carrier_built_for_app(struct slice app,
                                                                struct slice checkout);
struct verify_carrier_build_result verify_carrier_built_for_app_cancellable(
    struct slice app, struct slice checkout, void *token, bool (*cancelled)(void *));

#endif
