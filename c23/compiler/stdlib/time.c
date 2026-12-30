// engine/stdlib/src/time.rs
#include "stdlib.h"

#define FIRST_WALL_MS (-62135596800000.0)
#define LAST_WALL_MS 253402300799999.0

static struct i64_option time_month_days(int64_t y, int64_t m);
static int64_t time_day_number(struct i64_i64_i64_triple arg0);

// The value of the two digits at `at` and `at + 1`; false when one of them is not a digit.
static bool time_two_digits(struct slice s, uint32_t at, int64_t *out) {
    uint8_t tens = (uint8_t)(s.at[at] - '0');
    uint8_t ones = (uint8_t)(s.at[at + 1] - '0');
    *out = tens * 10 + ones;
    return tens <= 9 && ones <= 9;
}

// Whether the date `a` comes before `b`: by year, then month, then day.
static bool time_date_before(struct i64_i64_i64_triple a, struct i64_i64_i64_triple b) {
    if (a.first != b.first)
        return a.first < b.first;
    if (a.second != b.second)
        return a.second < b.second;
    return a.third < b.third;
}

// time.rs:5-18
struct i64_i64_i64_triple_option time_iso_date(struct slice s) {
    if (s.length != 10 || s.at[4] != '-' || s.at[7] != '-')
        return (struct i64_i64_i64_triple_option){};
    int64_t high, low, month, day;
    if (!time_two_digits(s, 0, &high) || !time_two_digits(s, 2, &low))
        return (struct i64_i64_i64_triple_option){};
    int64_t year = high * 100 + low;
    if (!time_two_digits(s, 5, &month) || !time_two_digits(s, 8, &day))
        return (struct i64_i64_i64_triple_option){};
    struct i64_option days = time_month_days(year, month);
    if (!days.some || day < 1 || day > days.value)
        return (struct i64_i64_i64_triple_option){};
    return (struct i64_i64_i64_triple_option){true, {year, month, day}};
}

// time.rs:20-28
static struct i64_option time_month_days(int64_t y, int64_t m) {
    bool leap = y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
    switch (m) {
    case 1:
    case 3:
    case 5:
    case 7:
    case 8:
    case 10:
    case 12:
        return (struct i64_option){true, 31};
    case 4:
    case 6:
    case 9:
    case 11:
        return (struct i64_option){true, 30};
    case 2:
        return (struct i64_option){true, 28 + leap};
    default:
        return (struct i64_option){};
    }
}

// time.rs:31-34
// Whole days since 1970-01-01 for a calendar date in years 1 through 9999.
struct i64_option time_iso_day(struct slice input) {
    struct i64_i64_i64_triple_option date = time_iso_date(input);
    if (!date.some || date.value.first == 0)
        return (struct i64_option){};
    return (struct i64_option){true, time_day_number(date.value)};
}

// time.rs:36-44
static int64_t time_day_number(struct i64_i64_i64_triple arg0) {
    // March starts the year, so January and February of year zero fall in era -1.
    int64_t year = arg0.first - (arg0.second <= 2);
    int64_t era = year / 400 - (year % 400 < 0);
    int64_t yoe = year - era * 400;
    int64_t month = arg0.second > 2 ? arg0.second - 3 : arg0.second + 9;
    int64_t doy = (153 * month + 2) / 5 + arg0.third - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

// time.rs:53-63
struct i64_option time_calendar_diff(struct slice from, struct slice to, enum calendar_unit unit) {
    struct i64_i64_i64_triple_option a = time_iso_date(from);
    struct i64_i64_i64_triple_option b = time_iso_date(to);
    if (!a.some || !b.some)
        return (struct i64_option){};
    bool reversed = time_date_before(b.value, a.value);
    struct i64_i64_i64_triple early = reversed ? b.value : a.value;
    struct i64_i64_i64_triple late = reversed ? a.value : b.value;
    int64_t years = late.first - early.first;
    int64_t n = 0;
    switch (unit) {
    case CALENDAR_UNIT_YEARS:
        n = years - (late.second < early.second || (late.second == early.second && late.third < early.third));
        break;
    case CALENDAR_UNIT_MONTHS:
        n = years * 12 + late.second - early.second - (late.third < early.third);
        break;
    case CALENDAR_UNIT_DAYS:
        n = time_day_number(late) - time_day_number(early);
        break;
    }
    return (struct i64_option){true, reversed ? -n : n};
}

// time.rs:66-94
struct slice_option time_calendar_add(struct slice key, double n, enum calendar_unit unit) {
    // Every in-range shift fits in int32_t. Round-trip before doing integer arithmetic.
    if (!(n >= INT32_MIN && n <= INT32_MAX))
        return (struct slice_option){};
    int32_t count = (int32_t)n;
    if ((double)count != n)
        return (struct slice_option){};
    int64_t steps = count;
    struct i64_i64_i64_triple_option date = time_iso_date(key);
    if (!date.some)
        return (struct slice_option){};
    int64_t year = date.value.first, month = date.value.second, day = date.value.third;
    int64_t y = 0, m = 0, d = 0;
    switch (unit) {
    case CALENDAR_UNIT_DAYS: {
        struct i64_u32_u32_triple civil = date_civil(time_day_number(date.value) + steps);
        y = civil.first;
        m = civil.second;
        d = civil.third;
        break;
    }
    case CALENDAR_UNIT_YEARS:
    case CALENDAR_UNIT_MONTHS: {
        int64_t shift = unit == CALENDAR_UNIT_YEARS ? 12 * steps : steps;
        int64_t index = year * 12 + month - 1 + shift;
        y = index / 12 - (index % 12 < 0);
        m = index - y * 12 + 1;
        struct i64_option days = time_month_days(y, m);
        if (!days.some)
            return (struct slice_option){};
        d = day < days.value ? day : days.value;
        break;
    }
    }
    if (y < 0 || y > 9999)
        return (struct slice_option){};
    return (struct slice_option){true, format("{:04}-{:02}-{:02}", y, m, d)};
}

// The instant at which the clocks show `wall` when the offset at `near` puts it there, if the
// offset at that instant agrees.
static bool time_shown_at(int64_t wall, struct i64_option (*offset)(void *context, int64_t), void *context,
                          int64_t near, int64_t *at) {
    struct i64_option guess = offset(context, near);
    if (!guess.some)
        return false;
    int64_t instant = wall - guess.value;
    struct i64_option actual = offset(context, instant);
    if (!actual.some || actual.value != wall - instant)
        return false;
    *at = instant;
    return true;
}

// time.rs:98-117
// The Unix second at which the clocks of a zone show `day` at `time`, an `HH:MM` text. `None` for
// a local time that they skip or show twice. `offset` gives the seconds east of UTC at an
// instant.
struct i64_option time_timestamp_at(
    struct slice day, struct slice time, struct i64_option (*offset)(void *context, int64_t), void *context) {
    struct i64_option day_number = time_iso_day(day);
    if (!day_number.some)
        return (struct i64_option){};
    int64_t hour = 0, minute = 0;
    if (time.length != 5 || time.at[2] != ':' || !time_two_digits(time, 0, &hour) || hour >= 24
        || !time_two_digits(time, 3, &minute) || minute >= 60)
        return (struct i64_option){};
    int64_t wall = day_number.value * 86400 + hour * 3600 + minute * 60;
    // The clocks have the offset of the day before or that of the day after.
    int64_t early_at = 0, late_at = 0;
    bool early = time_shown_at(wall, offset, context, wall - 86400, &early_at);
    bool late = time_shown_at(wall, offset, context, wall + 86400, &late_at);
    if (early && late)
        return early_at == late_at ? (struct i64_option){true, early_at} : (struct i64_option){};
    if (early)
        return (struct i64_option){true, early_at};
    if (late)
        return (struct i64_option){true, late_at};
    return (struct i64_option){};
}

// time.rs:135-146
struct f64_option time_wall_ms(double epoch_ms, double utc_offset) {
    if (!isfinite(epoch_ms) || !isfinite(utc_offset) || fabs(utc_offset) > 1080.0)
        return (struct f64_option){};
    double wall = trunc(epoch_ms) + utc_offset * 60000.0;
    if (!(wall >= FIRST_WALL_MS && wall <= LAST_WALL_MS))
        return (struct f64_option){};
    return (struct f64_option){true, wall};
}

// time.rs:153-189
struct slice time_format_time(double epoch_ms, double utc_offset, bool two_digit) {
    struct f64_option wall = time_wall_ms(epoch_ms, utc_offset);
    if (!wall.some)
        return (struct slice){};
    double rem = fmod(wall.value, 86400000.0);
    if (rem < 0.0)
        rem += 86400000.0;
    if (rem >= 86400000.0)
        rem = 0.0;
    uint32_t minutes = (uint32_t)floor(rem / 60000.0);
    uint32_t hours = minutes / 60;
    minutes %= 60;
    uint32_t h12 = hours % 12 ? hours % 12 : 12;
    struct slice suffix = hours >= 12 ? TEXT(" PM") : TEXT(" AM");
    struct slice zero = two_digit && h12 < 10 ? TEXT("0") : (struct slice){};
    return format("{}{}:{}{}{}", zero, h12, minutes / 10, minutes % 10, suffix);
}
