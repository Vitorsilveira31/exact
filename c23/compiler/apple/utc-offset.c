// apple/src/utc_offset.rs
#include "apple.h"
#include <time.h>

#if EXACT_WALL_CLOCK && EXACT_UNIX
// utc_offset.rs:2-13
bool local_utc_offset(uint64_t epoch, double *out, struct slice *error) {
    struct slice unavailable = TEXT("the local UTC offset is unavailable; check the device time zone");
    if (epoch > (uint64_t)INT64_MAX) {
        *error = unavailable;
        return false;
    }
    time_t seconds = (time_t)epoch;
    struct tm local = {};
    if (!localtime_r(&seconds, &local)) {
        *error = unavailable;
        return false;
    }
    *out = (double)local.tm_gmtoff / 60.;
    return true;
}
#endif
