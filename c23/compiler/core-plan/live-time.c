// engine/core-plan/src/live_time.rs
#include "core-plan.h"

// Rust's `as` from f64 to u64: NaN and negatives give 0, and large values saturate.
static uint64_t live_time_u64_of(double x) {
    if (!(x > 0.0))
        return 0;
    if (x >= 18446744073709551616.0)
        return UINT64_MAX;
    return (uint64_t)x;
}

// Rust's `as` from f64 to i64: NaN gives 0, and large values saturate.
static int64_t live_time_i64_of(double x) {
    if (isnan(x))
        return 0;
    if (x >= 9223372036854775808.0)
        return INT64_MAX;
    if (x < -9223372036854775808.0)
        return INT64_MIN;
    return (int64_t)x;
}

// live_time.rs:11-13
double live_time_f64_rem_euclid(double a, double b) {
    double r = fmod(a, b);
    return r < 0.0 ? r + fabs(b) : r;
}

// live_time.rs:33-35
bool live_time_instant(double n) {
    return isfinite(n) && n >= -62135596800000.0 && n <= 253402300799999.0;
}

// live_time.rs:37-44
uint64_t live_time_seconds(const struct time_request *r) {
    double delta = r->datetime - r->now;
    if (slice_is(r->format, "countdown"))
        return live_time_u64_of(ceil(fmax(delta, 0.0) / 1000.0));
    return live_time_u64_of(floor(fabs(delta) / 1000.0));
}

// live_time.rs:46-60
struct i64_slice_pair live_time_relative(double delta) {
    double minutes = ceil(delta / 60000.0);
    double divisor;
    struct slice unit;
    if (fabs(minutes) < 60.0) {
        divisor = 1.0;
        unit = TEXT("minute");
    } else if (fabs(minutes) < 1440.0) {
        divisor = 60.0;
        unit = TEXT("hour");
    } else if (fabs(minutes) < 43200.0) {
        divisor = 1440.0;
        unit = TEXT("day");
    } else if (fabs(minutes) < 525600.0) {
        divisor = 43200.0;
        unit = TEXT("month");
    } else {
        divisor = 525600.0;
        unit = TEXT("year");
    }
    return (struct i64_slice_pair){live_time_i64_of(round(minutes / divisor)), unit};
}

// live_time.rs:62-69
uint32_t live_time_duration_shape(const struct time_request *r) {
    // The number of digits of the whole hours; 0 for less than an hour.
    uint32_t shape = 0;
    for (uint64_t hours = live_time_seconds(r) / 3600; hours; hours /= 10)
        shape++;
    return shape;
}

// live_time.rs:71-85
double live_time_relative_delay(double datetime, double now) {
    double minutes = ceil((datetime - now) / 60000.0);
    struct i64_slice_pair current = live_time_relative(datetime - now);
    int32_t lo = 1;
    int32_t hi = 525600;
    while (lo < hi) {
        int32_t mid = (lo + hi) / 2;
        struct i64_slice_pair probe = live_time_relative((minutes - (double)mid) * 60000.0);
        if (probe.first == current.first && slice_equal(probe.second, current.second))
            lo = mid + 1;
        else
            hi = mid;
    }
    return 60000.0 - live_time_f64_rem_euclid(now - datetime, 60000.0) + (double)(lo - 1) * 60000.0;
}

// live_time.rs:87-149
struct slice_option live_time_english(const struct time_request *r) {
    if (!live_time_instant(r->datetime) || !slice_list_has(TIME_FORMATS, r->format))
        return (struct slice_option){};
    if (slice_in(r->format, "timer", "countdown")) {
        uint64_t s = live_time_seconds(r);
        if (s >= 3600)
            return (struct slice_option){true, format("{}:{:02}:{:02}", s / 3600, s / 60 % 60, s % 60)};
        return (struct slice_option){true, format("{:02}:{:02}", s / 60, s % 60)};
    }
    if (slice_is(r->format, "relative")) {
        struct i64_slice_pair relative = live_time_relative(r->datetime - r->now);
        int64_t n = relative.first;
        if (n == 0)
            return (struct slice_option){true, TEXT("now")};
        struct slice unit;
        if (slice_is(relative.second, "minute"))
            unit = TEXT("min.");
        else if (slice_is(relative.second, "hour"))
            unit = TEXT("hr.");
        else if (slice_is(relative.second, "month"))
            unit = TEXT("mo.");
        else if (slice_is(relative.second, "year"))
            unit = TEXT("yr.");
        else
            unit = n == 1 || n == -1 ? TEXT("day") : TEXT("days");
        if (n < 0)
            return (struct slice_option){true, format("{} {} ago", -n, unit)};
        return (struct slice_option){true, format("in {} {}", n, unit)};
    }
    double wall = r->datetime + r->utc_offset * 60000.0;
    int64_t days = live_time_i64_of(floor(wall / 86400000.0));
    struct i64_u32_u32_triple date = date_civil(days);
    int64_t year = date.first;
    uint32_t month = date.second;
    uint32_t day = date.third;
    struct slice name = MONTHS.at[month - 1];
    if (slice_is(r->format, "date-short"))
        return (struct slice_option){true, format("{}/{}/{:02}", month, day, year % 100)};
    if (slice_is(r->format, "date-medium"))
        return (struct slice_option){true, format("{} {}, {}", slice_to(name, 3), day, year)};
    if (slice_is(r->format, "date-long"))
        return (struct slice_option){true, format("{} {}, {}", name, day, year)};
    if (slice_is(r->format, "date-full")) {
        int64_t weekday = (days + 4) % 7;
        if (weekday < 0)
            weekday += 7;
        return (struct slice_option){true, format("{}, {} {}, {}", WEEKDAYS.at[weekday], name, day, year)};
    }
    double rem = live_time_f64_rem_euclid(wall, 86400000.0);
    if (rem >= 86400000.0)
        rem = 0.0;
    uint64_t s = live_time_u64_of(rem / 1000.0);
    uint64_t h = s / 3600;
    struct slice period = h < 12 ? TEXT("AM") : TEXT("PM");
    uint64_t hour12 = h % 12 == 0 ? 12 : h % 12;
    if (slice_is(r->format, "time-short"))
        return (struct slice_option){true, format("{}:{:02} {}", hour12, s / 60 % 60, period)};
    return (struct slice_option){true, format("{}:{:02}:{:02} {}", hour12, s / 60 % 60, s % 60, period)};
}

// live_time.rs:151-164
const struct slice RELATIVE_RESERVATION = TEXT("in 59 min, 59 sec\n"
                                               "59 min, 59 sec ago\n"
                                               "in 59 min.\n"
                                               "59 min. ago\n"
                                               "in 23 hr.\n"
                                               "23 hr. ago\n"
                                               "in 29 days\n"
                                               "29 days ago\n"
                                               "in 11 mo.\n"
                                               "11 mo. ago\n"
                                               "in 9998 yr.\n"
                                               "9998 yr. ago");

// live_time.rs:166-191
struct slice live_time_reservation(const struct time_request *r, struct slice text) {
    if (slice_is(r->format, "relative"))
        return RELATIVE_RESERVATION;
    if (!slice_in(r->format, "timer", "countdown"))
        return text;
    // The English formatter uses ASCII digits. Reserve one more hour digit
    // for elapsed time, and the initial fields for a countdown.
    struct slice model = text;
    if (slice_is(r->format, "timer")) {
        uint64_t limit = 1;
        for (uint32_t i = 0; i < live_time_duration_shape(r); i++)
            limit *= 10;
        model = format("{}:00:00", limit);
    }
    struct builder candidates = {};
    for (uint32_t digit = '0'; digit <= '9'; digit++) {
        for (uint32_t i = 0; i < model.length;) {
            uint32_t code = next_code_point(model, &i);
            put_code_point(&candidates, is_ascii_digit(code) ? digit : code);
        }
        put_byte(&candidates, '\n');
    }
    put(&candidates, model);
    return built(&candidates);
}

// live_time.rs:203-210
struct time_context time_context_default(void) {
    return (struct time_context){
        .epoch_at_zero = 0.0,
        .utc_offset = 0.0,
        .locale = TEXT("en-US"),
        .time_zone = TEXT("UTC"),
    };
}

// live_time.rs:214-221
struct time_context time_context_from_host_facts(const struct host_facts *facts) {
    return (struct time_context){
        .epoch_at_zero = facts->epoch_at_zero,
        .utc_offset = facts->utc_offset,
        .locale = facts->locale,
        .time_zone = facts->time_zone,
    };
}

// live_time.rs:236-242
uint8_t live_time_format_index(struct slice format) {
    // The Rust program asserts at compile time that the list fits a u8; the list is a runtime value here.
    if (TIME_FORMATS.count > UINT8_MAX)
        UNREACHABLE("TIME_FORMATS holds more than u8::MAX names");
    for (uint32_t i = 0; i < TIME_FORMATS.count; i++) {
        if (slice_equal(TIME_FORMATS.at[i], format))
            return (uint8_t)i;
    }
    return UINT8_MAX;
}

// Sets one number column of an interval, failing like the Rust `?` chain does.
static bool live_time_publish_number(const struct column_link *columns, struct core_turn *turn,
                                     struct slot_id id, uint16_t prop, struct f64_option number,
                                     struct core_fault *error) {
    struct columns_kind_option kind = columns->kind(prop);
    if (!kind.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    struct plan_value value = {};
    const struct plan_value *value_ptr = nullptr;
    if (number.some) {
        value = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = number.value};
        value_ptr = &value;
    }
    bool published;
    if (!columns->publish(columns->store, turn, id, prop, kind.value, value_ptr, &published, error))
        return false;
    if (!published) {
        *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    return true;
}

// live_time.rs:253-308
bool live_time_interval_refresh(struct live_time_interval *self, struct core_turn *turn,
                                const struct column_link *columns, struct slot_id id, double now_ms,
                                double epoch, bool *out, struct core_fault *error) {
    double now = epoch + now_ms;
    bool ranged = self->start.some && self->end.some && live_time_instant(self->start.value)
                  && live_time_instant(self->end.value) && self->end.value > self->start.value;
    double range_start = self->start.value;
    double range_end = self->end.value;
    struct f64_option value = {};
    if (ranged) {
        // A fraction, clamped; NaN stays NaN as in Rust's clamp.
        double fraction = (now - range_start) / (range_end - range_start);
        if (fraction < 0.0)
            fraction = 0.0;
        else if (fraction > 1.0)
            fraction = 1.0;
        value = (struct f64_option){true, fraction};
    }
    struct f64_option due = {};
    if (ranged) {
        if (now < range_start)
            due = (struct f64_option){true, range_start - epoch};
        else if (now < range_end)
            due = (struct f64_option){
                true, fmin(now_ms + 1000.0 - live_time_f64_rem_euclid(now - range_start, 1000.0),
                           range_end - epoch)};
    }
    self->due = due;
    // Retain both inputs even when neither can be published. An edit to
    // just one endpoint can restore the entire range in the next turn.
    if (!ranged || !self->value.some) {
        struct f64_option max_value = ranged ? (struct f64_option){true, 1.0} : (struct f64_option){};
        if (!live_time_publish_number(columns, turn, id, GENERATED_PROP_ID_START,
                                      ranged ? (struct f64_option){true, range_start} : (struct f64_option){},
                                      error))
            return false;
        if (!live_time_publish_number(columns, turn, id, GENERATED_PROP_ID_END,
                                      ranged ? (struct f64_option){true, range_end} : (struct f64_option){},
                                      error))
            return false;
        if (!live_time_publish_number(columns, turn, id, GENERATED_PROP_ID_MAX, max_value, error))
            return false;
        if (!core_turn_progress_present(turn, id, ranged, error))
            return false;
    }
    if (self->value.some == value.some && (!value.some || self->value.value == value.value)) {
        *out = false;
        return true;
    }
    if (value.some) {
        if (!core_turn_set_string_property(turn, id, STRING_PROPERTY_VALUE, js(value.value), error))
            return false;
    } else if (!core_turn_clear_string_property(turn, id, STRING_PROPERTY_VALUE, error)) {
        return false;
    }
    self->value = value;
    *out = true;
    return true;
}
