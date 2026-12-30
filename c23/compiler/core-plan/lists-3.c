// engine/core-plan/src/lists.rs
#include "core-plan.h"

static const double RAMP_LIMIT = 1.5;
static const double FAST_LEAD = 1.35;

// Limit the next step so a coast can shed its fling lead. For a large
// buffer, wait until the usual refill can reach its far edge again.
// A fast step d covers d + max(RAMP_LIMIT, FAST_LEAD * d) viewports.
// lists.rs:80-83
double lists_quiet_fling_travel(double lead) {
    double to_edge = fmin(lead - RAMP_LIMIT, lead / (1. + FAST_LEAD));
    return fmax(lead * (1. - QUIET_MARGIN), to_edge);
}
