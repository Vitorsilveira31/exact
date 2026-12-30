// The zones of a plan: TZif data read in place, with no allocation. Times after the
// last transition take the POSIX rule of the data's footer (RFC 8536).
#include "core-eval.h"

bool zone_offset(const struct plan *p, struct slice zone, double epoch_ms, int32_t *seconds);

enum : int64_t { ZONE_DAY = 86400, ZONE_WEEK = 7 * 86400, ZONE_MIN_LEAP_GAP = 28 * 86400 - 1 };
// A POSIX number of hours, minutes or days above this is refused whatever its use.
enum : int64_t { ZONE_NUMBER_LIMIT = 1000000 };

static const int64_t zone_normal_cumul[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
static const int64_t zone_leap_cumul[12] = {0, 31, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335};
static const int64_t zone_month_length[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

static bool zone_is_leap(int64_t year) {
    return year % 400 == 0 || (year % 4 == 0 && year % 100 != 0);
}

static int64_t zone_floor_div(int64_t n, int64_t d) {
    int64_t q = n / d;
    return n % d < 0 ? q - 1 : q;
}

static int64_t zone_mod7(int64_t n) {
    int64_t r = n % 7;
    return r < 0 ? r + 7 : r;
}

// Days since 1970-01-01 of a date whose day of month may run past the month's end.
static int64_t zone_epoch_days(int64_t year, int64_t month, int64_t month_day) {
    int64_t days = (year - 1970) * 365;
    if (year >= 1970) {
        days += (year - 1968) / 4 - (year - 1900) / 100 + (year - 1600) / 400;
        if (zone_is_leap(year) && month < 3)
            days -= 1;
    } else {
        days += (year - 1972) / 4 - (year - 2000) / 100 + (year - 2000) / 400;
        if (zone_is_leap(year) && month >= 3)
            days += 1;
    }
    return days + zone_normal_cumul[month - 1] + month_day - 1;
}

// How many months start at or before `day` of the year, counted from zero.
static int64_t zone_month_of(const int64_t *cumul, int64_t day) {
    int64_t month = 0;
    while (month < 12 && cumul[month] <= day)
        ++month;
    return month;
}

// The clock's day of the POSIX rule: a Julian day that skips February 29, one that counts it
// from zero, or a month, a week of it and a weekday.
enum : uint8_t { ZONE_JULIAN1, ZONE_JULIAN0, ZONE_MONTH_WEEK_DAY };
struct zone_rule_day {
    uint8_t kind;
    int64_t day; // the Julian day
    int64_t month, week, weekday;
};

// The Unix second of the rule's day in `year` at `day_time` seconds of that day.
static int64_t zone_rule_day_time(const struct zone_rule_day *d, int64_t year, int64_t day_time) {
    int64_t month = 0, month_day = 0;
    switch (d->kind) {
    case ZONE_JULIAN1:
        month = zone_month_of(zone_normal_cumul, d->day - 1);
        month_day = d->day - zone_normal_cumul[month - 1];
        break;
    case ZONE_JULIAN0: {
        const int64_t *cumul = zone_is_leap(year) ? zone_leap_cumul : zone_normal_cumul;
        month = zone_month_of(cumul, d->day);
        month_day = 1 + d->day - cumul[month - 1];
        break;
    }
    case ZONE_MONTH_WEEK_DAY: {
        int64_t days_in_month = zone_month_length[d->month - 1] + (d->month == 2 && zone_is_leap(year));
        int64_t first_weekday = zone_mod7(4 + zone_epoch_days(year, d->month, 1));
        int64_t first_occurrence = 1 + zone_mod7(d->weekday - first_weekday);
        month_day = first_occurrence + (d->week - 1) * 7;
        if (month_day > days_in_month)
            month_day -= 7;
        month = d->month;
        break;
    }
    }
    return zone_epoch_days(year, month, month_day) * ZONE_DAY + day_time;
}

// A footer rule. Offsets are seconds east of UTC; the start and end times are the POSIX
// local times of the switches, in seconds of the day.
struct zone_rule {
    bool alternate;
    int64_t std_offset, dst_offset;
    struct zone_rule_day start, end;
    int64_t start_time, end_time;
};

// The footer rule's offset at `unix_time`, with the switches of the year that the instant is in.
static int64_t zone_rule_offset(const struct zone_rule *r, int64_t unix_time) {
    if (!r->alternate)
        return r->std_offset;
    int64_t start_utc = r->start_time - r->std_offset;
    int64_t end_utc = r->end_time - r->dst_offset;
    int64_t year = date_civil(zone_floor_div(unix_time, ZONE_DAY)).first;
    int64_t start_now = zone_rule_day_time(&r->start, year, start_utc);
    int64_t end_now = zone_rule_day_time(&r->end, year, end_utc);
    bool dst;
    if (start_now <= end_now) {
        if (unix_time < start_now) {
            int64_t end_before = zone_rule_day_time(&r->end, year - 1, end_utc);
            dst = unix_time < end_before && zone_rule_day_time(&r->start, year - 1, start_utc) <= unix_time;
        } else if (unix_time < end_now) {
            dst = true;
        } else {
            int64_t start_after = zone_rule_day_time(&r->start, year + 1, start_utc);
            dst = start_after <= unix_time && unix_time < zone_rule_day_time(&r->end, year + 1, end_utc);
        }
    } else {
        if (unix_time < end_now) {
            int64_t start_before = zone_rule_day_time(&r->start, year - 1, start_utc);
            dst =
                unix_time < start_before ? unix_time < zone_rule_day_time(&r->end, year - 1, end_utc) : true;
        } else if (unix_time < start_now) {
            dst = false;
        } else {
            int64_t end_after = zone_rule_day_time(&r->end, year + 1, end_utc);
            dst = end_after <= unix_time ? zone_rule_day_time(&r->start, year + 1, start_utc) <= unix_time
                                         : true;
        }
    }
    return dst ? r->dst_offset : r->std_offset;
}

// The position in a POSIX TZ string that a rule is read from.
struct zone_cursor {
    const char *at;
    uint32_t left;
};

static bool zone_next_is(const struct zone_cursor *c, char ch) {
    return c->left && c->at[0] == ch;
}

static bool zone_skip(struct zone_cursor *c, char ch) {
    if (!zone_next_is(c, ch))
        return false;
    ++c->at;
    --c->left;
    return true;
}

// The run of bytes at the cursor that `keep` accepts.
static struct slice zone_take(struct zone_cursor *c, bool (*keep)(char)) {
    struct slice run = {c->at, 0};
    while (c->left && keep(c->at[0])) {
        ++c->at;
        --c->left;
        ++run.length;
    }
    return run;
}

static bool zone_is_digit_char(char ch) {
    return ch >= '0' && ch <= '9';
}

static bool zone_is_letter(char ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

// The value of a non-empty run of digits, refused above a limit no POSIX field reaches.
static bool zone_number(struct slice digits, int64_t *out) {
    if (!digits.length)
        return false;
    int64_t n = 0;
    for (uint32_t i = 0; i < digits.length; ++i) {
        n = n * 10 + (digits.at[i] - '0');
        if (n > ZONE_NUMBER_LIMIT)
            return false;
    }
    *out = n;
    return true;
}

static bool zone_number_at(struct zone_cursor *c, int64_t *out) {
    return zone_number(zone_take(c, zone_is_digit_char), out);
}

// A designation, which is not needed for offsets but has to be read past.
static bool zone_designation(struct zone_cursor *c) {
    if (!zone_skip(c, '<')) {
        zone_take(c, zone_is_letter);
        return true;
    }
    while (c->left && c->at[0] != '>') {
        ++c->at;
        --c->left;
    }
    return zone_skip(c, '>');
}

// `hh[:mm[:ss]]`, with empty minutes and seconds when they are not written.
static bool zone_hms(struct zone_cursor *c, int64_t *hour, int64_t *minute, int64_t *second) {
    *minute = *second = 0;
    if (!zone_number_at(c, hour))
        return false;
    if (zone_skip(c, ':')) {
        if (!zone_number_at(c, minute))
            return false;
        if (zone_skip(c, ':') && !zone_number_at(c, second))
            return false;
    }
    return true;
}

// `hh[:mm[:ss]]` with an optional sign, which becomes the sign of the seconds.
static bool zone_signed_hms(struct zone_cursor *c, int64_t *sign, int64_t *hour, int64_t *minute,
                            int64_t *second) {
    *sign = 1;
    if (zone_next_is(c, '+') || zone_next_is(c, '-')) {
        *sign = c->at[0] == '-' ? -1 : 1;
        zone_skip(c, c->at[0]);
    }
    return zone_hms(c, hour, minute, second);
}

// A zone's offset: west of Greenwich is positive in POSIX, so the sign is kept as written.
static bool zone_offset_field(struct zone_cursor *c, int64_t *seconds) {
    int64_t sign, hour, minute, second;
    if (!zone_signed_hms(c, &sign, &hour, &minute, &second))
        return false;
    if (hour > 24 || minute > 59 || second > 59)
        return false;
    *seconds = sign * (hour * 3600 + minute * 60 + second);
    return true;
}

static bool zone_rule_time(struct zone_cursor *c, int64_t *seconds) {
    int64_t hour, minute, second;
    if (!zone_hms(c, &hour, &minute, &second))
        return false;
    if (hour > 24 || minute > 59 || second > 59)
        return false;
    *seconds = hour * 3600 + minute * 60 + second;
    return true;
}

// The extended form of a switch time, which TZif version 3 allows to go past a day.
static bool zone_rule_time_extended(struct zone_cursor *c, int64_t *seconds) {
    int64_t sign, hour, minute, second;
    if (!zone_signed_hms(c, &sign, &hour, &minute, &second))
        return false;
    if (hour > 167 || minute > 59 || second > 59)
        return false;
    *seconds = sign * (hour * 3600 + minute * 60 + second);
    return true;
}

static bool zone_rule_day(struct zone_cursor *c, struct zone_rule_day *d) {
    int64_t day, month, week, weekday;
    if (zone_skip(c, 'J')) {
        if (!zone_number_at(c, &day) || day < 1 || day > 365)
            return false;
        *d = (struct zone_rule_day){.kind = ZONE_JULIAN1, .day = day};
        return true;
    }
    if (zone_skip(c, 'M')) {
        if (!zone_number_at(c, &month) || !zone_skip(c, '.') || !zone_number_at(c, &week)
            || !zone_skip(c, '.') || !zone_number_at(c, &weekday))
            return false;
        if (month < 1 || month > 12 || week < 1 || week > 5 || weekday > 6)
            return false;
        *d = (struct zone_rule_day){
            .kind = ZONE_MONTH_WEEK_DAY, .month = month, .week = week, .weekday = weekday};
        return true;
    }
    if (!zone_number_at(c, &day) || day > 365)
        return false;
    *d = (struct zone_rule_day){.kind = ZONE_JULIAN0, .day = day};
    return true;
}

// A date and an optional `/time`, which is two in the afternoon when it is not written.
static bool zone_rule_block(struct zone_cursor *c, bool extended, struct zone_rule_day *d, int64_t *time) {
    if (!zone_rule_day(c, d))
        return false;
    *time = 2 * 3600;
    if (!zone_skip(c, '/'))
        return true;
    return extended ? zone_rule_time_extended(c, time) : zone_rule_time(c, time);
}

static bool zone_within_week(int64_t seconds) {
    return seconds > -ZONE_WEEK && seconds < ZONE_WEEK;
}

// A POSIX TZ string with the rules that TZif version 3 extends, when `extended`.
static bool zone_parse_rule(struct slice text, bool extended, struct zone_rule *r) {
    struct zone_cursor c = {text.at, text.length};
    int64_t std_posix, dst_posix;
    if (!zone_designation(&c) || !zone_offset_field(&c, &std_posix))
        return false;
    if (!c.left) {
        *r = (struct zone_rule){.std_offset = -std_posix};
        return true;
    }
    if (!zone_designation(&c) || !c.left)
        return false;
    if (zone_next_is(&c, ',')) {
        dst_posix = std_posix - 3600;
    } else if (!zone_offset_field(&c, &dst_posix)) {
        return false;
    }
    if (!zone_skip(&c, ',') || !zone_rule_block(&c, extended, &r->start, &r->start_time))
        return false;
    if (!zone_skip(&c, ',') || !zone_rule_block(&c, extended, &r->end, &r->end_time) || c.left)
        return false;
    r->alternate = true;
    r->std_offset = -std_posix;
    r->dst_offset = -dst_posix;
    if (r->std_offset <= -25 * 3600 || r->std_offset >= 26 * 3600)
        return false;
    if (r->dst_offset <= -25 * 3600 || r->dst_offset >= 26 * 3600)
        return false;
    return zone_within_week(r->start_time) && zone_within_week(r->end_time);
}

// The parts of a TZif file that a lookup reads. Each block is borrowed from the bytes.
struct zone_tzif {
    uint8_t width; // of a transition time and of a leap time: 4 or 8 bytes
    uint32_t transitions, types, leaps, chars, std_walls, ut_locals;
    const uint8_t *times, *indices, *local_types, *designations, *leap_records, *std_wall_flags,
        *ut_local_flags;
    bool has_rule;
    struct zone_rule rule;
};

static uint32_t zone_be32(const uint8_t *at) {
    return (uint32_t)at[0] << 24 | (uint32_t)at[1] << 16 | (uint32_t)at[2] << 8 | at[3];
}

static int64_t zone_read_time(const uint8_t *at, uint8_t width) {
    if (width == 4)
        return (int32_t)zone_be32(at);
    uint64_t n = 0;
    for (int i = 0; i < 8; ++i)
        n = n << 8 | at[i];
    return (int64_t)n;
}

static int64_t zone_transition_time(const struct zone_tzif *z, uint32_t i) {
    return zone_read_time(z->times + (size_t)i * z->width, z->width);
}

static int64_t zone_leap_time(const struct zone_tzif *z, uint32_t i) {
    return zone_read_time(z->leap_records + (size_t)i * (z->width + 4), z->width);
}

static int64_t zone_leap_correction(const struct zone_tzif *z, uint32_t i) {
    return (int32_t)zone_be32(z->leap_records + (size_t)i * (z->width + 4) + z->width);
}

// The UTC offset of local time type `type`: four bytes, then the dst flag and the designation.
static int64_t zone_type_offset(const struct zone_tzif *z, uint32_t type) {
    return (int32_t)zone_be32(z->local_types + (size_t)type * 6);
}

// The time with the leap seconds that precede it added (RFC 8536).
static bool zone_leap_adjusted(const struct zone_tzif *z, int64_t unix_time, int64_t *leap_time) {
    int64_t t = unix_time;
    for (uint32_t i = 0; i < z->leaps; ++i) {
        if (t < zone_leap_time(z, i))
            break;
        if (__builtin_add_overflow(unix_time, zone_leap_correction(z, i), &t))
            return false;
    }
    *leap_time = t;
    return true;
}

// The offset at `unix_time` seconds, false when the data has none there.
static bool zone_offset_of(const struct zone_tzif *z, int64_t unix_time, int32_t *seconds) {
    if (!z->transitions) {
        *seconds = z->has_rule ? zone_rule_offset(&z->rule, unix_time) : zone_type_offset(z, 0);
        return true;
    }
    int64_t leap_time;
    if (!zone_leap_adjusted(z, unix_time, &leap_time))
        return false;
    if (leap_time >= zone_transition_time(z, z->transitions - 1)) {
        if (!z->has_rule)
            return false;
        *seconds = zone_rule_offset(&z->rule, unix_time);
        return true;
    }
    // The transitions at or before `leap_time`.
    uint32_t lo = 0, hi = z->transitions;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (zone_transition_time(z, mid) <= leap_time)
            lo = mid + 1;
        else
            hi = mid;
    }
    *seconds = zone_type_offset(z, lo ? z->indices[lo - 1] : 0);
    return true;
}

// Orders a plan name against a query, which is compared in lowercase as the plan keeps names.
static int zone_compare_lowered(struct slice name, struct slice query) {
    uint32_t n = name.length < query.length ? name.length : query.length;
    for (uint32_t i = 0; i < n; ++i) {
        unsigned char a = (unsigned char)name.at[i];
        unsigned char b = (unsigned char)query.at[i];
        if (b >= 'A' && b <= 'Z')
            b += 'a' - 'A';
        if (a != b)
            return a < b ? -1 : 1;
    }
    return name.length < query.length ? -1 : name.length > query.length;
}

// The TZif bytes of the zone named `zone`, which the plan keeps in lowercase order.
static bool zone_bytes(const struct plan *p, struct slice zone, struct slice *bytes) {
    uint32_t lo = 0, hi = p->time_zones.count;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2;
        const struct time_zones_row *row = &p->time_zones.at[mid];
        const int order = zone_compare_lowered(plan_str(p, row->name), zone);
        if (order == 0) {
            const struct u8_list rules = plan_bytes(p, row->rules);
            *bytes = (struct slice){(const char *)rules.at, rules.count};
            return true;
        }
        if (order < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    return false;
}

static bool zone_is_space(char ch) {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f';
}

// The footer is the POSIX rule between two newlines, with ASCII white space allowed around
// it. An empty rule is no rule.
static bool zone_parse_footer(const uint8_t *at, size_t size, bool extended, struct zone_tzif *z) {
    if (!size || at[0] != '\n' || at[size - 1] != '\n' || !valid_utf8((const char *)at, size))
        return false;
    struct slice text = {(const char *)at, (uint32_t)size};
    while (text.length && zone_is_space(text.at[0])) {
        ++text.at;
        --text.length;
    }
    while (text.length && zone_is_space(text.at[text.length - 1]))
        --text.length;
    if (!text.length)
        return true;
    for (uint32_t i = 0; i < text.length; ++i)
        if (!text.at[i])
            return false;
    if (text.at[0] == ':' || !zone_parse_rule(text, extended, &z->rule))
        return false;
    z->has_rule = true;
    return true;
}

// The header of a data block: the version byte, then six counts.
struct zone_header {
    uint8_t version; // 0 for version 1, else '2' or '3'
    uint32_t ut_locals, std_walls, leaps, transitions, types, chars;
};

static bool zone_read_header(const uint8_t **at, const uint8_t *end, struct zone_header *h) {
    if (end - *at < 44 || memcmp(*at, "TZif", 4) != 0)
        return false;
    const uint8_t *p = *at;
    uint8_t version = p[4];
    if (version != 0 && version != '2' && version != '3')
        return false;
    h->version = version;
    h->ut_locals = zone_be32(p + 20);
    h->std_walls = zone_be32(p + 24);
    h->leaps = zone_be32(p + 28);
    h->transitions = zone_be32(p + 32);
    h->types = zone_be32(p + 36);
    h->chars = zone_be32(p + 40);
    if (!h->types || !h->chars)
        return false;
    if ((h->ut_locals && h->ut_locals != h->types) || (h->std_walls && h->std_walls != h->types))
        return false;
    *at = p + 44;
    return true;
}

// Points `z` at the data block of `h`, whose times are `width` bytes, and moves past it.
static bool zone_read_block(const uint8_t **at, const uint8_t *end, const struct zone_header *h,
                            uint8_t width, struct zone_tzif *z) {
    uint64_t size = (uint64_t)h->transitions * (width + 1) + (uint64_t)h->types * 6 + h->chars
                    + (uint64_t)h->leaps * (width + 4) + h->std_walls + h->ut_locals;
    if (size > (uint64_t)(end - *at))
        return false;
    const uint8_t *p = *at;
    z->width = width;
    z->transitions = h->transitions;
    z->types = h->types;
    z->leaps = h->leaps;
    z->chars = h->chars;
    z->std_walls = h->std_walls;
    z->ut_locals = h->ut_locals;
    z->times = p, p += (size_t)h->transitions * width;
    z->indices = p, p += h->transitions;
    z->local_types = p, p += (size_t)h->types * 6;
    z->designations = p, p += h->chars;
    z->leap_records = p, p += (size_t)h->leaps * (width + 4);
    z->std_wall_flags = p, p += h->std_walls;
    z->ut_local_flags = p, p += h->ut_locals;
    *at = p;
    return true;
}

// Whether the designation at `index` is a name, which ends at a NUL inside the block.
static bool zone_has_designation(const struct zone_tzif *z, uint8_t index) {
    if (index >= z->chars)
        return false;
    for (uint32_t i = index; i < z->chars; ++i)
        if (!z->designations[i])
            return true;
    return false;
}

// The checks that make data valid before a lookup answers from it.
static bool zone_check(const struct zone_tzif *z) {
    for (uint32_t i = 0; i < z->transitions; ++i) {
        if (z->indices[i] >= z->types)
            return false;
        if (i && zone_transition_time(z, i) <= zone_transition_time(z, i - 1))
            return false;
    }
    for (uint32_t t = 0; t < z->types; ++t) {
        const uint8_t *type = z->local_types + (size_t)t * 6;
        if (type[4] > 1 || zone_be32(type) == 0x80000000u || !zone_has_designation(z, type[5]))
            return false;
        // The standard and wall flags, zero when the block omits them, may only be these pairs.
        int std = t < z->std_walls ? z->std_wall_flags[t] : 0;
        int ut = t < z->ut_locals ? z->ut_local_flags[t] : 0;
        if (!((std == 0 && ut == 0) || (std == 1 && ut == 0) || (std == 1 && ut == 1)))
            return false;
    }
    if (z->leaps) {
        int64_t first_correction = zone_leap_correction(z, 0);
        if (zone_leap_time(z, 0) < 0 || (first_correction != 1 && first_correction != -1))
            return false;
        for (uint32_t i = 0; i + 1 < z->leaps; ++i) {
            int64_t later = zone_leap_time(z, i + 1), earlier = zone_leap_time(z, i), gap;
            if (__builtin_sub_overflow(later, earlier, &gap))
                gap = later > earlier ? INT64_MAX : INT64_MIN;
            int64_t step = zone_leap_correction(z, i + 1) - zone_leap_correction(z, i);
            if (gap < ZONE_MIN_LEAP_GAP || (step != 1 && step != -1))
                return false;
        }
    }
    return true;
}

// Reads TZif version 1, or the version 2 or 3 data, which follows a version 1 block.
static bool zone_parse(struct slice bytes, struct zone_tzif *z) {
    const uint8_t *at = (const uint8_t *)bytes.at, *end = at + bytes.length;
    struct zone_header h;
    if (!zone_read_header(&at, end, &h))
        return false;
    if (!h.version)
        return zone_read_block(&at, end, &h, 4, z) && at == end && zone_check(z);
    struct zone_tzif skipped = {};
    if (!zone_read_block(&at, end, &h, 4, &skipped) || !zone_read_header(&at, end, &h))
        return false;
    if (!zone_read_block(&at, end, &h, 8, z))
        return false;
    return zone_parse_footer(at, (size_t)(end - at), h.version == '3', z) && zone_check(z);
}

bool zone_offset(const struct plan *p, struct slice zone, double epoch_ms, int32_t *seconds) {
    struct f64_option wall = time_wall_ms(epoch_ms, 0.0);
    struct slice bytes;
    if (!wall.some || !zone_bytes(p, zone, &bytes))
        return false;
    struct zone_tzif z = {};
    if (!zone_parse(bytes, &z))
        return false;
    return zone_offset_of(&z, zone_floor_div((int64_t)wall.value, 1000), seconds);
}
