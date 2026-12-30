// The `format` functions in en-US, the empty locale tag. A wrong kind of argument, or a style that
// the function does not have, refuses with TRAP_TYPE_MISMATCH. An invalid time or day key is "" and
// not a refusal.
#include "format.h"
#include "../compiler/stdlib/stdlib.h"

enum date_style : uint8_t { DATE_MEDIUM, DATE_MONTH_YEAR, DATE_MONTH_DAY, DATE_ISO };

static const char *const MONTH_NAMES[12] = {
    "January", "February", "March",     "April",   "May",      "June",
    "July",    "August",   "September", "October", "November", "December",
};
static const char *const WEEKDAY_NAMES[7] = {
    "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday",
};

// The wall time of an instant at an offset in minutes, if it is in range.
bool wall_of(double epoch, double offset, double *wall) {
    struct f64_option shown = time_wall_ms(epoch, offset);
    *wall = shown.value;
    return shown.some;
}

int64_t day_index(double wall) {
    return (int64_t)__builtin_floor(wall / 86400000.0);
}

// 0 for Sunday. The day 0 of the epoch was a Thursday.
static uint32_t weekday_of(int64_t days) {
    return (uint32_t)(((days + 4) % 7 + 7) % 7);
}

// The days since 1970-01-01 of an ISO date in years 1 to 9999, in the proleptic Gregorian calendar.
static bool iso_day(struct slice text, int64_t *days) {
    struct i64_i64_i64_triple_option date = time_iso_date(text);
    if (!date.some || date.value.first == 0) return false;
    int64_t year = date.value.first - (date.value.second <= 2);
    int64_t era = year / 400;
    int64_t year_of_era = year - era * 400;
    int64_t month = date.value.second > 2 ? date.value.second - 3 : date.value.second + 9;
    int64_t day_of_year = (153 * month + 2) / 5 + date.value.third - 1;
    int64_t day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    *days = era * 146097 + day_of_era - 719468;
    return true;
}

// The wall time of a timestamp at an offset, or of a day key's midnight. False when there is none.
bool date_wall(const struct value *input, double offset, double *wall) {
    if (input->kind == NUMBER) return wall_of(input->number, offset, wall);
    double origin;
    if (!wall_of(0.0, offset, &origin)) return false;
    int64_t days;
    if (input->kind != STRING || !iso_day(text_of(input), &days)) return false;
    *wall = (double)days * 86400000.0;
    return true;
}

static void put_padded(struct builder *b, uint64_t n, uint32_t width) {
    uint32_t length = 1;
    for (uint64_t rest = n; rest >= 10; rest /= 10)
        ++length;
    if (length < width) put_bytes(b, '0', width - length);
    put_unsigned(b, n);
}

// A month or weekday name, cut to `width` letters unless `width` is zero.
static void put_name(struct builder *b, bool month, double wall, uint32_t width) {
    int64_t days = day_index(wall);
    struct slice name =
        slice_of(month ? MONTH_NAMES[date_civil(days).second - 1] : WEEKDAY_NAMES[weekday_of(days)]);
    if (width != 0 && width < name.length) name.length = width;
    put(b, name);
}

// `Sep 26, 2026`, `September 2026`, `Sep 26` or `2026-09-26`.
static void put_date(struct builder *b, double wall, enum date_style style) {
    struct i64_u32_u32_triple parts = date_civil(day_index(wall));
    if (style == DATE_ISO) {
        put_padded(b, (uint64_t)parts.first, 4);
        put_byte(b, '-');
        put_padded(b, parts.second, 2);
        put_byte(b, '-');
        put_padded(b, parts.third, 2);
        return;
    }
    struct slice month = slice_of(MONTH_NAMES[parts.second - 1]);
    if (style == DATE_MONTH_YEAR) {
        put(b, month);
    } else {
        put(b, (struct slice){month.at, 3});
        put_byte(b, ' ');
        put_unsigned(b, parts.third);
        if (style == DATE_MONTH_DAY) return;
        put_byte(b, ',');
    }
    put_byte(b, ' ');
    put_integer(b, parts.first);
}

// `Thursday, September 26, 2026`.
static void put_full_date(struct builder *b, double wall) {
    int64_t days = day_index(wall);
    struct i64_u32_u32_triple parts = date_civil(days);
    put_text(b, WEEKDAY_NAMES[weekday_of(days)]);
    put_text(b, ", ");
    put_text(b, MONTH_NAMES[parts.second - 1]);
    put_byte(b, ' ');
    put_unsigned(b, parts.third);
    put_text(b, ", ");
    put_integer(b, parts.first);
}

// The width of a name style, which is zero for the whole name, and whether it names a month.
// -1 for a style that names neither.
static int name_style(struct slice style, bool *month) {
    *month = slice_is(style, "month") || slice_is(style, "month-short");
    if (slice_is(style, "weekday") || slice_is(style, "month")) return 0;
    if (slice_is(style, "weekday-narrow")) return 1;
    if (slice_is(style, "weekday-short") || slice_is(style, "month-short")) return 3;
    return -1;
}

// formatDate's text for a style. False for a style it does not have.
bool put_date_style(struct builder *b, struct slice style, bool has_wall, double wall) {
    bool month;
    int width = name_style(style, &month);
    if (width >= 0) {
        if (has_wall) put_name(b, month, wall, (uint32_t)width);
        return true;
    }
    if (slice_is(style, "full")) {
        if (has_wall) put_full_date(b, wall);
        return true;
    }
    enum date_style kind;
    if (slice_is(style, "medium"))
        kind = DATE_MEDIUM;
    else if (slice_is(style, "month-year"))
        kind = DATE_MONTH_YEAR;
    else if (slice_is(style, "month-day"))
        kind = DATE_MONTH_DAY;
    else if (slice_is(style, "iso"))
        kind = DATE_ISO;
    else
        return false;
    if (has_wall) put_date(b, wall, kind);
    return true;
}

// The largest field in which two days differ.
enum apart_kind apart_of(double from, double to) {
    struct i64_u32_u32_triple a = date_civil(day_index(from));
    struct i64_u32_u32_triple b = date_civil(day_index(to));
    if (a.first != b.first) return APART_YEARS;
    if (a.second != b.second) return APART_MONTHS;
    if (a.third != b.third) return APART_DAYS;
    return APART_SAME;
}

static void put_time(struct builder *b, double epoch, double offset) {
    put(b, time_format_time(epoch, offset, false));
}

// A short numeric day for `formatDay`'s list mode: `M/D/YY`.
static void put_short_numeric(struct builder *b, int64_t days) {
    struct i64_u32_u32_triple parts = date_civil(days);
    put_unsigned(b, parts.second);
    put_byte(b, '/');
    put_unsigned(b, parts.third);
    put_byte(b, '/');
    uint32_t two_digits = (uint32_t)(((parts.first % 100) + 100) % 100);
    put_byte(b, (char)('0' + two_digits / 10));
    put_byte(b, (char)('0' + two_digits % 10));
}

// `Thu, Oct 15`, with the year when it is not the year of `today`.
static void put_section_date(struct builder *b, int64_t days, int64_t today) {
    struct i64_u32_u32_triple parts = date_civil(days);
    struct slice weekday = slice_of(WEEKDAY_NAMES[weekday_of(days)]);
    struct slice month = slice_of(MONTH_NAMES[parts.second - 1]);
    put(b, (struct slice){weekday.at, 3});
    put_text(b, ", ");
    put(b, (struct slice){month.at, 3});
    put_byte(b, ' ');
    put_unsigned(b, parts.third);
    if (parts.first != date_civil(today).first) {
        put_text(b, ", ");
        put_integer(b, parts.first);
    }
}

// formatDay(then, now, offset, mode): `then`'s day counted from `now`'s in calendar days.
static void put_day_label(struct builder *b, double then, double now, double offset, enum day_mode mode) {
    double wall, today;
    bool has_wall = wall_of(then, offset, &wall);
    bool has_today = wall_of(now, offset, &today);
    if (!has_wall || !has_today) return;
    int64_t days = day_index(wall);
    int64_t today_days = day_index(today);
    int64_t apart = days - today_days;
    if (mode == DAY_LIST) {
        if (apart == 0)
            put_time(b, then, offset);
        else if (apart == -1)
            put_text(b, "Yesterday");
        else if (apart >= -6 && apart <= -2)
            put_text(b, WEEKDAY_NAMES[weekday_of(days)]);
        else
            put_short_numeric(b, days);
        return;
    }
    if (apart == 0) {
        put_text(b, "Today");
    } else if (apart == -1) {
        put_text(b, "Yesterday");
    } else if (apart == 1) {
        put_text(b, "Tomorrow");
    } else if (mode == DAY_SECTION && apart >= -6 && apart <= 6) {
        put_text(b, WEEKDAY_NAMES[weekday_of(days)]);
        return;
    } else if (mode == DAY_SECTION) {
        put_section_date(b, days, today_days);
    } else {
        put_date(b, wall, DATE_MEDIUM);
    }
    if (mode == DAY_DAY_TIME) {
        put_text(b, " at ");
        put_time(b, then, offset);
    }
}

// The decimal text of a rounded number is held in a buffer whose point is recorded as it is written.
static void decimal_empty(struct decimal_text *d) {
    memset(d->bytes, '0', sizeof d->bytes);
    d->end = 1;
    d->point = NONE;
}

// Appends text without its point, and records where the point is.
static void decimal_write(struct decimal_text *d, struct slice text) {
    for (uint32_t i = 0; i < text.length; ++i) {
        if (text.at[i] == '.')
            d->point = d->end;
        else
            d->bytes[d->end++] = text.at[i];
    }
}

// The exponent of ECMA-262 text, such as "+21" or "-7".
static int32_t exponent_of(struct slice text) {
    uint32_t at = text.length && (text.at[0] == '-' || text.at[0] == '+') ? 1 : 0;
    int32_t value = 0;
    for (; at < text.length; ++at)
        value = value * 10 + (text.at[at] - '0');
    return text.length && text.at[0] == '-' ? -value : value;
}

struct slice trim_fraction(struct slice fraction, uint32_t min) {
    uint32_t kept = 0;
    for (uint32_t i = fraction.length; i > 0; --i) {
        if (fraction.at[i - 1] != '0') {
            kept = i;
            break;
        }
    }
    return (struct slice){fraction.at, max_u32(kept, min)};
}

struct number_digits decimal_round(struct decimal_text *d, double n, uint32_t shift, uint32_t min,
                                   uint32_t max) {
    double x = __builtin_fabs(n);
    int32_t exponent = 0;
    decimal_empty(d);
    if ((x >= 1e-6 && x < 1e21) || x == 0.0) {
        struct builder text = {};
        put_f64(&text, x);
        decimal_write(d, built(&text));
    }
    // Fewer than 16 digits cannot tie. With more, the ECMA-262 text gives the digits to round.
    if (d->end == 1 || d->end - 1 >= 16) {
        decimal_empty(d);
        struct slice text = js(x);
        uint32_t e = 0;
        while (e < text.length && text.at[e] != 'e')
            ++e;
        if (e < text.length) {
            exponent = exponent_of(slice_from(text, e + 1));
            // Negative exponents keep their leading fractional zeros in place.
            if (exponent < 0) d->end += (uint32_t)-exponent;
            decimal_write(d, (struct slice){text.at, e});
        } else {
            decimal_write(d, text);
        }
    }
    uint32_t point = (uint32_t)((int32_t)(d->point == NONE ? d->end : d->point) + exponent) + shift;
    uint32_t cut = point + max;
    char *digits = d->bytes;
    if (digits[cut] >= '5') {
        // Slot zero is never a nine, so this stops.
        uint32_t i = cut;
        while (digits[--i] == '9') {
        }
        digits[i] += 1;
        memset(digits + i + 1, '0', cut - i - 1);
    }
    uint32_t first = point - 1;
    for (uint32_t i = 0; i < point; ++i) {
        if (digits[i] != '0') {
            first = i;
            break;
        }
    }
    struct number_digits out;
    out.whole = (struct slice){digits + first, point - first};
    out.fraction = trim_fraction((struct slice){digits + point, cut - point}, min);
    return out;
}

void put_grouped(struct builder *b, struct slice whole, struct slice fraction, uint32_t minimum) {
    for (uint32_t i = 0; i < whole.length; ++i) {
        if (whole.length >= minimum && i > 0 && (whole.length - i) % 3 == 0) put_byte(b, ',');
        put_byte(b, whole.at[i]);
    }
    if (fraction.length) {
        put_byte(b, '.');
        put(b, fraction);
    }
}

// The digits of |n| as `{}` writes them, which are those of the shortest form, and the number of
// integer digits among them, not counting the leading zeros of a number below one.
struct decimal_span decimal_shortest(struct decimal_text *d, double n) {
    struct builder text = {};
    put_f64(&text, __builtin_fabs(n));
    decimal_empty(d);
    decimal_write(d, built(&text));
    uint32_t start = d->bytes[1] == '0' ? 2 : 1;
    uint32_t point = d->point == NONE ? d->end : d->point;
    return (struct decimal_span){point - start, {d->bytes + start, d->end - start}};
}

// Compact notation: `1.2K`, `999K`, `0.29`, `10,000T`, from the shortest digits, truncated.
static void put_compact(struct builder *b, double n) {
    if (!is_finite(n)) return;
    if (n == 0.0) {
        put_byte(b, '0');
        return;
    }
    struct decimal_text d;
    struct decimal_span span = decimal_shortest(&d, n);
    uint32_t scale = min_u32(span.length == 0 ? 0 : (span.length - 1) / 3, 4);
    uint32_t cut = span.length - 3 * scale;
    struct slice whole = {span.digits.at, cut};
    struct slice fraction = {span.digits.at + cut, span.digits.length - cut};
    uint32_t places = 0;
    if (whole.length == 0) {
        uint32_t zeros = 0;
        while (zeros < fraction.length && fraction.at[zeros] == '0')
            ++zeros;
        places = zeros + 2;
    } else if (whole.length == 1) {
        places = 1;
    }
    struct slice kept = trim_fraction((struct slice){fraction.at, min_u32(places, fraction.length)}, 0);
    if (n < 0.0) put_byte(b, '-');
    put_grouped(b, whole.length ? whole : TEXT("0"), kept, 5);
    if (scale > 0) put_byte(b, "KMBT"[scale - 1]);
}

struct currency {
    const char *code;
    const char *symbol;
    uint32_t digits;
};
// The ISO 4217 codes that formatNumber's currency style takes, with the en-US symbol and digits.
static const struct currency CURRENCIES[24] = {
    {"USD", "$", 2},
    {"EUR", "\xe2\x82\xac", 2},
    {"GBP", "\xc2\xa3", 2},
    {"JPY", "\xc2\xa5", 0},
    {"CNY", "CN\xc2\xa5", 2},
    {"INR", "\xe2\x82\xb9", 2},
    {"CAD", "CA$", 2},
    {"AUD", "A$", 2},
    {"NZD", "NZ$", 2},
    {"HKD", "HK$", 2},
    {"SGD", "SGD", 2},
    {"CHF", "CHF", 2},
    {"SEK", "SEK", 2},
    {"NOK", "NOK", 2},
    {"DKK", "DKK", 2},
    {"PLN", "PLN", 2},
    {"MXN", "MX$", 2},
    {"BRL", "R$", 2},
    {"KRW", "\xe2\x82\xa9", 0},
    {"ZAR", "ZAR", 2},
    {"TWD", "NT$", 2},
    {"ILS", "\xe2\x82\xaa", 2},
    {"PHP", "\xe2\x82\xb1", 2},
    {"VND", "\xe2\x82\xab", 0},
};

bool currency_position(struct slice code, uint32_t *index, uint32_t *digits) {
    for (uint32_t i = 0; i < 24; ++i) {
        if (!slice_is(code, CURRENCIES[i].code)) continue;
        *index = i;
        *digits = CURRENCIES[i].digits;
        return true;
    }
    return false;
}

// formatNumber's decimal, percent and currency texts. False for a style or code it does not have.
static bool put_styled(struct builder *b, double n, struct slice style, struct slice code, bool has_digits,
                       uint32_t digits) {
    struct slice symbol = TEXT("");
    uint32_t min, max, shift = 0;
    if (slice_is(style, "decimal")) {
        min = has_digits ? digits : 0;
        max = has_digits ? digits : 3;
    } else if (slice_is(style, "percent")) {
        min = has_digits ? digits : 0;
        max = min;
        shift = 2;
    } else if (slice_is(style, "currency")) {
        uint32_t index, places;
        if (!currency_position(code, &index, &places)) return false;
        symbol = slice_of(CURRENCIES[index].symbol);
        min = places;
        max = places;
    } else {
        return false;
    }
    if (!is_finite(n)) return true;
    struct decimal_text d;
    struct number_digits r = decimal_round(&d, n, shift, min, max);
    if (is_negative(n)) put_byte(b, '-');
    put(b, symbol);
    char last = symbol.length ? symbol.at[symbol.length - 1] : 0;
    if ((last >= 'a' && last <= 'z') || (last >= 'A' && last <= 'Z')) put_text(b, "\xc2\xa0");
    put_grouped(b, r.whole, r.fraction, 4);
    if (slice_is(style, "percent")) put_byte(b, '%');
    return true;
}

// The units of relativeTime with their lengths, and the count at which the next unit takes over.
const struct relative_unit RELATIVE_UNITS[6] = {
    {"seconds", 1e3, 60.0}, {"minutes", 6e4, 60.0},      {"hours", 36e5, 24.0},
    {"days", 864e5, 30.0},  {"months", 2629746e3, 12.0}, {"years", 31556952e3, __builtin_inf()},
};

// The count of a unit in `ms`, rounded half up.
double relative_count(double ms, uint32_t at) {
    double count = __builtin_fabs(ms) / RELATIVE_UNITS[at].length;
    double whole = __builtin_floor(count);
    return whole + (count - whole >= 0.5 ? 1.0 : 0.0);
}

// en-US units in the record form that format-units.c reads: the forms of each unit, then `{#}` for the
// number. Short durations have spaces between parts, and long ones commas.
static const char ENGLISH_FILE_SIZES[] =
    "xo\x1f{#} bytes\x1do{#} byte\x1f{#} KB\x1f{#} MB\x1f{#} GB\x1f{#} TB\x1f{#} PB";
static const char ENGLISH_DURATIONS[] =
    "xo\x1f{#} hr\x1f{#} min\x1f{#} sec\x1f \x1f \x1f \x1f{#} hours\x1do{#} hour"
    "\x1f{#} minutes\x1do{#} minute\x1f{#} seconds\x1do{#} second\x1f, \x1f, \x1f, ";
static const char ENGLISH_RELATIVE[] =
    "xo\x1fnow"
    "\x1fin {#} seconds\x1doin {#} second\x1fin {#} minutes\x1doin {#} minute"
    "\x1fin {#} hours\x1doin {#} hour\x1fin {#} days\x1doin {#} day"
    "\x1fin {#} months\x1doin {#} month\x1fin {#} years\x1doin {#} year"
    "\x1f{#} seconds ago\x1do{#} second ago\x1f{#} minutes ago\x1do{#} minute ago"
    "\x1f{#} hours ago\x1do{#} hour ago\x1f{#} days ago\x1do{#} day ago"
    "\x1f{#} months ago\x1do{#} month ago\x1f{#} years ago\x1do{#} year ago";

// The unit words of en-US with its number symbols: ASCII digits, `.` and `,`, grouped from four
// integer digits. The symbols live in `number`, which the caller keeps for the words' use.
static struct unit_words english_units(const char *forms, struct locale_number *number) {
    *number = (struct locale_number){};
    number->decimal = slice_of(".");
    number->group = slice_of(",");
    number->grouping = slice_of("331");
    return (struct unit_words){slice_of(forms), slice_of("-{#}"), number};
}

// toFixed: ECMA-262 Number.prototype.toFixed on the exact value, ties away from zero.
static void put_to_fixed(struct builder *b, double x, uint32_t digits) {
    if (!is_finite(x)) return;
    if (__builtin_fabs(x) >= 1e21) {
        put_number(b, x);
        return;
    }
    put_fixed(b, x == 0.0 ? 0.0 : x, digits, HALF_AWAY);
}

// The digits of an integer read as `digits / 10^places`, with a point before the last `places`.
static void put_places(struct builder *b, struct slice digits, uint32_t places) {
    struct builder padded = {};
    uint32_t pad = places + 1 > digits.length ? places + 1 - digits.length : 0;
    put_bytes(&padded, '0', pad);
    put(&padded, digits);
    struct slice text = built(&padded);
    uint32_t whole = text.length - places;
    put(b, (struct slice){text.at, whole});
    if (places) {
        put_byte(b, '.');
        put(b, slice_from(text, whole));
    }
}

// formatDecimal: an integer count of smallest units as a decimal with `digits` places.
static void put_format_decimal(struct builder *b, double units, uint32_t digits) {
    if (!is_finite(units) || __builtin_trunc(units) != units) return;
    struct builder magnitude = {};
    put_fixed(&magnitude, __builtin_fabs(units), 0, HALF_TO_EVEN);
    if (units < 0.0) put_byte(b, '-');
    put_places(b, built(&magnitude), digits);
}

// A digits argument: a whole number from 0 to `max`. Any other refuses.
bool whole_within(double d, uint32_t max, uint32_t *out) {
    if (!(d >= 0.0 && d <= (double)max && (double)(uint32_t)d == d)) return false;
    *out = (uint32_t)d;
    return true;
}
static bool digits_argument(struct call *c, uint32_t i, uint32_t max, uint32_t *out) {
    double d;
    if (!number_argument(c, i, &d)) return false;
    return whole_within(d, max, out) || refuse_call(c, TRAP_TYPE_MISMATCH);
}

// A localized call's locale is its argument at `index`. The empty tag is en-US, which the caller answers,
// with `*english` set. Any other tag goes to locale_format, which answers it or sets the trap.
static bool select_locale(struct call *c, uint32_t index, enum format_call which, struct value *out,
                          bool *english) {
    struct slice tag;
    if (!text_argument(c, index, &tag)) return false;
    *english = tag.length == 0;
    if (*english) return true;
    return locale_format(c, which, tag, out);
}

bool call_to_fixed(struct call *c, struct value *out) {
    double x;
    uint32_t digits;
    if (!number_argument(c, 0, &x) || !digits_argument(c, 1, 100, &digits)) return false;
    struct builder b = {};
    put_to_fixed(&b, x, digits);
    return give_text(c, built(&b), out);
}

bool call_format_decimal(struct call *c, struct value *out) {
    double units;
    uint32_t digits;
    if (!number_argument(c, 0, &units) || !digits_argument(c, 1, 20, &digits)) return false;
    struct builder b = {};
    put_format_decimal(&b, units, digits);
    return give_text(c, built(&b), out);
}

bool call_format_time(struct call *c, struct value *out) {
    bool english;
    if (!select_locale(c, 3, FORMAT_CALL_TIME, out, &english)) return false;
    if (!english) return true;
    struct slice style;
    if (!text_argument(c, 2, &style)) return false;
    bool two_digit;
    if (slice_is(style, "short"))
        two_digit = false;
    else if (slice_is(style, "2-digit"))
        two_digit = true;
    else
        return refuse_call(c, TRAP_TYPE_MISMATCH);
    double epoch, offset;
    if (!number_argument(c, 0, &epoch) || !number_argument(c, 1, &offset)) return false;
    return give_text(c, time_format_time(epoch, offset, two_digit), out);
}

bool call_format_date(struct call *c, struct value *out) {
    bool english;
    if (!select_locale(c, 3, FORMAT_CALL_DATE, out, &english)) return false;
    if (!english) return true;
    struct slice style;
    double offset;
    if (!text_argument(c, 2, &style) || !number_argument(c, 1, &offset)) return false;
    double wall = 0.0;
    bool has_wall = date_wall(&c->arguments[0], offset, &wall);
    struct builder b = {};
    if (!put_date_style(&b, style, has_wall, wall)) return refuse_call(c, TRAP_TYPE_MISMATCH);
    return give_text(c, built(&b), out);
}

bool call_format_date_range(struct call *c, struct value *out) {
    bool english;
    if (!select_locale(c, 3, FORMAT_CALL_DATE_RANGE, out, &english)) return false;
    if (!english) return true;
    struct slice style;
    if (!text_argument(c, 2, &style)) return false;
    enum date_style part, years;
    if (slice_is(style, "medium")) {
        part = DATE_MEDIUM;
        years = DATE_MEDIUM;
    } else if (slice_is(style, "month-year")) {
        part = DATE_MONTH_YEAR;
        years = DATE_MONTH_YEAR;
    } else if (slice_is(style, "month-day")) {
        part = DATE_MONTH_DAY;
        years = DATE_MEDIUM;
    } else {
        return refuse_call(c, TRAP_TYPE_MISMATCH);
    }
    double from, to;
    bool has_from = date_wall(&c->arguments[0], 0.0, &from);
    bool has_to = date_wall(&c->arguments[1], 0.0, &to);
    if (!has_from || !has_to) return give_text(c, TEXT(""), out);
    struct builder b = {};
    enum apart_kind apart = apart_of(from, to);
    if (apart == APART_SAME || (apart == APART_DAYS && part == DATE_MONTH_YEAR)) {
        put_date(&b, to, part);
        return give_text(c, built(&b), out);
    }
    if (apart == APART_MONTHS && part == DATE_MONTH_YEAR) {
        put_name(&b, true, from, 0);
    } else if (apart == APART_DAYS || apart == APART_MONTHS) {
        put_date(&b, from, DATE_MONTH_DAY);
    } else {
        put_date(&b, from, years);
    }
    put(&b, TEXT(" \xe2\x80\x93 "));
    if (apart == APART_DAYS) {
        // The day alone: the month's three letters and their space are left out.
        struct builder tail = {};
        put_date(&tail, to, part);
        put(&b, slice_from(built(&tail), 4));
    } else if (apart == APART_YEARS) {
        put_date(&b, to, years);
    } else {
        put_date(&b, to, part);
    }
    return give_text(c, built(&b), out);
}

bool call_format_day(struct call *c, struct value *out) {
    bool english;
    if (!select_locale(c, 4, FORMAT_CALL_DAY, out, &english)) return false;
    if (!english) return true;
    struct slice style;
    if (!text_argument(c, 3, &style)) return false;
    enum day_mode mode;
    if (slice_is(style, "day"))
        mode = DAY_DAY;
    else if (slice_is(style, "day-time"))
        mode = DAY_DAY_TIME;
    else if (slice_is(style, "list"))
        mode = DAY_LIST;
    else if (slice_is(style, "section"))
        mode = DAY_SECTION;
    else
        return refuse_call(c, TRAP_TYPE_MISMATCH);
    double then, now, offset;
    if (!number_argument(c, 0, &then) || !number_argument(c, 1, &now) || !number_argument(c, 2, &offset))
        return false;
    struct builder b = {};
    put_day_label(&b, then, now, offset, mode);
    return give_text(c, built(&b), out);
}

bool call_format_number(struct call *c, struct value *out) {
    bool english;
    if (!select_locale(c, 3, FORMAT_CALL_NUMBER, out, &english)) return false;
    if (!english) return true;
    double n;
    struct slice style;
    if (!number_argument(c, 0, &n) || !text_argument(c, 1, &style)) return false;
    const struct value *third = &c->arguments[2];
    struct builder b = {};
    struct slice empty = TEXT("");
    if (slice_is(style, "compact")) {
        put_compact(&b, n);
    } else if (slice_is(style, "file")) {
        struct locale_number number;
        struct unit_words words = english_units(ENGLISH_FILE_SIZES, &number);
        units_file_size(n, &words, &b);
    } else if ((slice_is(style, "decimal") || slice_is(style, "percent")) && third->kind == NUMBER) {
        uint32_t digits;
        if (!digits_argument(c, 2, 100, &digits)) return false;
        put_styled(&b, n, style, empty, true, digits);
    } else {
        struct slice code = third->kind == STRING ? text_of(third) : empty;
        if (!put_styled(&b, n, style, code, false, 0)) return refuse_call(c, TRAP_TYPE_MISMATCH);
    }
    return give_text(c, built(&b), out);
}

bool call_format_duration(struct call *c, struct value *out) {
    bool english;
    if (!select_locale(c, 3, FORMAT_CALL_DURATION, out, &english)) return false;
    if (!english) return true;
    double ms;
    struct slice style, units;
    if (!number_argument(c, 0, &ms) || !text_argument(c, 1, &style) || !text_argument(c, 2, &units))
        return false;
    struct builder b = {};
    struct locale_number number;
    struct unit_words words = english_units(ENGLISH_DURATIONS, &number);
    if (!units_duration(ms, style, units, &words, &b)) return refuse_call(c, TRAP_TYPE_MISMATCH);
    return give_text(c, built(&b), out);
}

bool call_relative_time(struct call *c, struct value *out) {
    bool english;
    if (!select_locale(c, 2, FORMAT_CALL_RELATIVE, out, &english)) return false;
    if (!english) return true;
    double ms;
    struct slice unit;
    if (!number_argument(c, 0, &ms) || !text_argument(c, 1, &unit)) return false;
    struct builder b = {};
    struct locale_number number;
    struct unit_words words = english_units(ENGLISH_RELATIVE, &number);
    if (!units_relative(ms, unit, &words, &b)) return refuse_call(c, TRAP_TYPE_MISMATCH);
    return give_text(c, built(&b), out);
}
