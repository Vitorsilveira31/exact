#ifndef COMPILER_SELECTION_CARRIER_H
#define COMPILER_SELECTION_CARRIER_H
#include "../base/base.h"

enum apple_carrier_owner {
    APPLE_CARRIER_SESSION,
    APPLE_CARRIER_SHOWN,
    APPLE_CARRIER_WORKER,
};

bool apple_carrier(enum apple_carrier_owner owner, struct slice directory, struct slice *error);
#endif
