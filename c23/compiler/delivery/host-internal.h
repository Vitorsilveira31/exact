#ifndef COMPILER_DELIVERY_HOST_INTERNAL_H
#define COMPILER_DELIVERY_HOST_INTERNAL_H
#include "host.h"
#include "store.h"
struct delivery_host {
    struct delivery_store store;
    struct delivery_launch launch;
    struct delivery_generation *generation;
    struct delivery_suspended_launch *suspended;
    struct delivery_marker_slot *marker;
    uint32_t schema_version;
    struct u64_option first_pixel_ms;
    bool healthy;
    uint64_t live_attempt;
};
#endif
