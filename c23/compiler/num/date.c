// num/src/date.rs
#include "num.h"

// date.rs:30-40
struct i64_u32_u32_triple date_civil(int64_t days) {
    int64_t z = days + 719468;
    int64_t era = z / 146097;
    int64_t doe = z % 146097;
    if (doe < 0) {
        doe += 146097;
        era -= 1;
    }
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    uint32_t day = (uint32_t)(doy - (153 * mp + 2) / 5 + 1);
    uint32_t month = (uint32_t)(mp < 10 ? mp + 3 : mp - 9);
    return (struct i64_u32_u32_triple){yoe + era * 400 + (month <= 2), month, day};
}
