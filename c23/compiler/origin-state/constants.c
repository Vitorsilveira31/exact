// Constants of files that have no other C of their own.
#include "origin-state.h"

// engine/origin-state/src/time.rs
static const struct slice FIELDS_1[] = {
    TEXT("epochAtZero"), TEXT("utcOffset"), TEXT("locale"), TEXT("formatLocale"), TEXT("resolvedLocale"),
    TEXT("direction"), TEXT("timeZone"), TEXT("seed"), TEXT("firstDayOfWeek"),
};
const struct slice_list FIELDS = {(void *)FIELDS_1, 9, 0};

// engine/origin-state/src/time.rs
const struct launch LAUNCH_NONE = {.time = {}, .place = {}, .clock = {}, .window_name = {}, .rooted = false};
