// The library functions `calendarDiff`, `calendarAdd`, `utcOffsetAt` and `timestampAt`.
#include "calls.h"
#include "zones.h"
#include "../compiler/stdlib/stdlib.h"

static bool calendar_unit_argument(struct call *c, uint32_t i, enum calendar_unit *unit) {
    struct slice text;
    if (!text_argument(c, i, &text)) return false;
    if (slice_is(text, "years"))
        *unit = CALENDAR_UNIT_YEARS;
    else if (slice_is(text, "months"))
        *unit = CALENDAR_UNIT_MONTHS;
    else if (slice_is(text, "days"))
        *unit = CALENDAR_UNIT_DAYS;
    else
        return refuse_call(c, TRAP_TYPE_MISMATCH);
    return true;
}

bool call_calendar_diff(struct call *c, struct value *out) {
    struct slice from, to;
    enum calendar_unit unit;
    if (!text_argument(c, 0, &from) || !text_argument(c, 1, &to) || !calendar_unit_argument(c, 2, &unit))
        return false;
    struct i64_option n = time_calendar_diff(from, to, unit);
    *out = n.some ? some_value(number_value((double)n.value)) : absent_value();
    return true;
}

bool call_calendar_add(struct call *c, struct value *out) {
    struct slice key;
    double n;
    enum calendar_unit unit;
    if (!text_argument(c, 0, &key) || !number_argument(c, 1, &n) || !calendar_unit_argument(c, 2, &unit))
        return false;
    struct slice_option added = time_calendar_add(key, n, unit);
    *out = added.some ? some_value(text_value(added.value)) : absent_value();
    return true;
}

bool call_utc_offset_at(struct call *c, struct value *out) {
    double epoch_ms;
    struct slice zone;
    if (!number_argument(c, 0, &epoch_ms) || !text_argument(c, 1, &zone)) return false;
    int32_t seconds;
    if (!zone_offset(c->plan, zone, epoch_ms, &seconds)) {
        *out = absent_value();
        return true;
    }
    *out = some_value(number_value((double)seconds / 60.0));
    return true;
}

// The offset of one zone, which the wall-clock search asks about instants.
struct zone_search {
    const struct plan *plan;
    struct slice zone;
};

static bool zone_search_offset(const struct zone_search *s, int64_t at, int64_t *seconds) {
    int32_t offset;
    if (!zone_offset(s->plan, s->zone, (double)at * 1000.0, &offset)) return false;
    *seconds = offset;
    return true;
}

// The instant at which the clocks show `wall` when the offset at `near` puts them there, if the
// offset at that instant agrees.
static bool zone_shown_at(const struct zone_search *s, int64_t wall, int64_t near, int64_t *instant) {
    int64_t guess, actual;
    if (!zone_search_offset(s, near, &guess)) return false;
    int64_t at = wall - guess;
    if (!zone_search_offset(s, at, &actual) || actual != wall - at) return false;
    *instant = at;
    return true;
}

// Two digits of an `HH:MM` text, false when one is not a digit.
static bool zone_two_digits(const char *at, int64_t *n) {
    unsigned char tens = (unsigned char)at[0] - '0', ones = (unsigned char)at[1] - '0';
    *n = tens * 10 + ones;
    return tens <= 9 && ones <= 9;
}

// The clock time of an `HH:MM` text as seconds of the day, false for one that is not valid.
static bool zone_clock_seconds(struct slice time, int64_t *seconds) {
    int64_t hour, minute;
    if (time.length != 5 || time.at[2] != ':' || !zone_two_digits(time.at, &hour) || hour >= 24
        || !zone_two_digits(time.at + 3, &minute) || minute >= 60)
        return false;
    *seconds = hour * 3600 + minute * 60;
    return true;
}

// The Unix second at which the clocks of the zone show `day` at `time`. Times that the clocks skip
// or show twice have none.
static bool zone_timestamp_at(struct slice day, struct slice time, const struct zone_search *s, int64_t *at) {
    struct i64_i64_i64_triple_option date = time_iso_date(day);
    if (!date.some || date.value.first == 0) return false;
    int64_t clock;
    if (!zone_clock_seconds(time, &clock)) return false;
    // The days from 1970-01-01, which the difference from that date gives in either order.
    int64_t days = time_calendar_diff(TEXT("1970-01-01"), day, CALENDAR_UNIT_DAYS).value;
    int64_t wall = days * 86400 + clock;
    // The clocks have the offset of the day before or that of the day after.
    int64_t early, late;
    bool has_early = zone_shown_at(s, wall, wall - 86400, &early);
    bool has_late = zone_shown_at(s, wall, wall + 86400, &late);
    if (has_early && has_late) {
        *at = early;
        return early == late;
    }
    if (has_early)
        *at = early;
    else if (has_late)
        *at = late;
    return has_early || has_late;
}

bool call_timestamp_at(struct call *c, struct value *out) {
    struct slice day, time, zone;
    if (!text_argument(c, 0, &day) || !text_argument(c, 1, &time) || !text_argument(c, 2, &zone))
        return false;
    struct zone_search search = {c->plan, zone};
    int64_t at;
    *out = zone_timestamp_at(day, time, &search, &at) ? some_value(number_value((double)at * 1000.0))
                                                      : absent_value();
    return true;
}
