// Constants of files that have no other C of their own.
#include "schema.h"

// kernel/schema/src/bars.rs
static const struct slice TIME_FORMATS_1[] = {
    TEXT("relative"), TEXT("timer"), TEXT("countdown"), TEXT("date-short"), TEXT("date-medium"),
    TEXT("date-long"), TEXT("date-full"), TEXT("time-short"), TEXT("time-medium"),
};
const struct slice_list TIME_FORMATS = {(void *)TIME_FORMATS_1, 9, 0};

// kernel/schema/src/spacing.rs
const struct spacing_face MACOS = {.ascent = 0.9667969f, .descent = 0.2109375f, .capital = 0.70458984f, .whole_points = true};
