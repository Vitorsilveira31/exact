// engine/origin-state/src/time.rs
#include "origin-state.h"

static const struct slice FIELDS_1[] = {
    TEXT("epochAtZero"), TEXT("utcOffset"), TEXT("locale"), TEXT("formatLocale"),   TEXT("resolvedLocale"),
    TEXT("direction"),   TEXT("timeZone"),  TEXT("seed"),   TEXT("firstDayOfWeek"),
};
const struct slice_list FIELDS = {(void *)FIELDS_1, 9, 0};
const struct launch LAUNCH_NONE = {.time = {}, .place = {}, .clock = {}, .window_name = {}, .rooted = false};

// time.rs:449-455
bool time_reads_wall_clock(const struct plan *plan) {
    if (plan->locale.some)
        return true;
    EACH (row, plan->resources)
        if (slice_equal(plan_str(plan, row->source), TIME_SOURCE))
            return true;
    return false;
}
